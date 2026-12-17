#include "PluginEditor.h"
#include "MBStudioAccess.h"

namespace ui = mbstudio::ui;
namespace C = mbstudio::ui::colours;
using namespace np5;

namespace
{
constexpr int W = 1500, H = 600;
constexpr int knobPitch = 62, knobW = 58, knobH = 66, btnH = 24, gap = 14;
const char* amber = "ffffb020";
const char* blue = "ff3d8bff";
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
const juce::String VELOCITA = u8 ("VELOCIT\xc3\x80"), QUANTITA = u8 ("QUANTIT\xc3\x80");
// formanti come nel motore (solo per il disegno)
const float formantsDraw[4][3] = { { 730, 1090, .5f }, { 530, 1840, .4f }, { 270, 2290, .3f }, { 570, 840, .6f } };
}

// =========================================================================== schermo OSC 1
void WaveDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    ui::paintRecess (g, r);
    const int w = juce::jlimit (0, numOsc1Waves - 1, wave);
    auto txt = r.reduced (6, 3);
    auto top = txt.removeFromTop (16);
    ui::paintPrinted (g, top, osc1WaveName (w), 14.f, juce::Justification::centredLeft, C::ledGreen);
    ui::paintPrinted (g, txt.removeFromBottom (15), osc1FamilyName (osc1Family (w)), 13.f, juce::Justification::centredLeft, C::printDim);
    auto wr = txt.reduced (0, 4);
    const auto& t = proc.tables();
    if (! t.built()) return;
    juce::Path p;
    const int n = 96;
    for (int i = 0; i <= n; ++i)
    {
        const double ph = (double) i / n;
        float y;
        if (w < 6) y = t.read (w == 3 ? Wavetables::tSquare : (w == 4 ? Wavetables::tPulse25 : (w == 5 ? Wavetables::tPulse10 : w)), 4, ph);
        else if (w == 6) y = (t.read (Wavetables::tSaw, 4, ph) - t.read (Wavetables::tSaw, 4, ph + .3)) * .6f;
        else if (w >= 27 && w <= 30)
        {
            const float* f = formantsDraw[w - 27];
            y = (.5f - .5f * std::cos ((float) (6.2832 * ph))) * (std::sin ((float) (6.2832 * ph * f[0] / 220.f)) + f[2] * std::sin ((float) (6.2832 * ph * f[1] / 220.f))) * .7f;
        }
        else y = t.read (Wavetables::firstHarmonic + (w > 30 ? w - 11 : w - 7), 2, ph);
        const float x = wr.getX() + wr.getWidth() * (float) i / n, yy = wr.getCentreY() - juce::jlimit (-1.f, 1.f, y) * wr.getHeight() * .45f;
        if (i == 0) p.startNewSubPath (x, yy); else p.lineTo (x, yy);
    }
    g.setColour (C::ledGreen.withAlpha (.25f)); g.strokePath (p, juce::PathStrokeType (3.f));
    g.setColour (C::ledGreen); g.strokePath (p, juce::PathStrokeType (1.2f));
}

// =========================================================================== pannello
NorthPiedmontEditor::Knob* NorthPiedmontEditor::knob (const char* id, const juce::String& label)
{
    auto* k = knobs.add (new Knob());
    k->id = id; k->label = label;
    k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 16);
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (id)))
        if (p->getNormalisableRange().start < 0 && p->getNormalisableRange().end > 0 && juce::String (id) != "osc2semi") k->s.getProperties().set ("bipolar", true);
    addAndMakeVisible (k->s);
    k->a = ui::attach<APVTS::SliderAttachment> (proc.params, id, k->s);
    mbstudio::midi::tag (k->s, id);
    return k;
}

juce::Component* NorthPiedmontEditor::toggle (const char* id, const juce::String& text, const char* led)
{
    auto* t = toggles.add (new Toggle());
    t->b.setButtonText (text);
    t->b.setClickingTogglesState (true);
    t->b.getProperties().set ("ledColour", led);
    addAndMakeVisible (t->b);
    t->a = ui::attach<APVTS::ButtonAttachment> (proc.params, id, t->b);
    mbstudio::midi::tag (t->b, id);
    return &t->b;
}

juce::Component* NorthPiedmontEditor::choice (const char* id)
{
    auto* c = choices.add (new Choice());
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id)))
    {
        if (juce::String (id) == "osc1wave")
            for (int i = 0; i < p->choices.size(); ++i)
            {
                if (i == 0 || osc1Family (i) != osc1Family (i - 1)) c->c.addSectionHeading (osc1FamilyName (osc1Family (i)));
                c->c.addItem (p->choices[i], i + 1);
            }
        else c->c.addItemList (p->choices, 1);
    }
    addAndMakeVisible (c->c);
    c->a = ui::attach<APVTS::ComboBoxAttachment> (proc.params, id, c->c);
    mbstudio::midi::tag (c->c, id);
    return &c->c;
}

NorthPiedmontEditor::NorthPiedmontEditor (NorthPiedmontProcessor& p)
    : AudioProcessorEditor (p), proc (p), keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);

    // ---- intestazione
    addAndMakeVisible (presetBox);
    presetBox.setTitle ("Suoni");
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0 && id - 1 != proc.getCurrentProgram()) { proc.setCurrentProgram (id - 1); repaint(); } };
    for (auto* b : { &prevButton, &nextButton, &loadButton, &saveButton, &panicButton }) addAndMakeVisible (*b);
    prevButton.setTitle ("Suono precedente"); nextButton.setTitle ("Suono successivo");
    prevButton.onClick = [this] { proc.setCurrentProgram (juce::jmax (0, proc.getCurrentProgram() - 1)); refreshPresets(); repaint(); };
    nextButton.onClick = [this] { proc.setCurrentProgram (juce::jmin (proc.getNumPrograms() - 1, proc.getCurrentProgram() + 1)); refreshPresets(); repaint(); };
    panicButton.getProperties().set ("led", true);
    panicButton.getProperties().set ("ledColour", "ffff3b30");
    panicButton.onClick = [this] { proc.requestPanic(); proc.keyboardState.allNotesOff (0); panicFlash = 13; };
    saveButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Salva suono NorthPiedmont5", presetFolder().getChildFile (proc.currentName.toLowerCase().removeCharacters ("*").trim() + ".np5"), "*.np5");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
        { if (fc.getResult() != juce::File()) proc.savePreset (fc.getResult().withFileExtension ("np5")); repaint(); });
    };
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Carica suono NorthPiedmont5", presetFolder(), "*.np5");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        { if (fc.getResult().existsAsFile()) proc.loadPreset (fc.getResult()); repaint(); });
    };
    addAndMakeVisible (midiButtons);

    // ---- prima fila, nell'ordine del pannello originale
    chordSetButton.setTooltip ("Tieni un accordo e premi SET: ogni tasto suonera' quell'accordo con ACCORDO acceso");
    chordSetButton.onClick = [this] { proc.requestChordSet(); };
    addAndMakeVisible (chordSetButton);
    sections.push_back ({ "VOCE", 190, 0, { knob ("glide", "GLIDE"), knob ("unidet", "DETUNE"), knob ("bend", "BEND") },
                          { choice ("vmode"), toggle ("chordmem", "ACCORDO", amber), &chordSetButton }, 2 });
    sections.push_back ({ "LFO 1", 170, 0, { knob ("l1rate", VELOCITA), knob ("l1amt", QUANTITA) },
                          { choice ("l1wave"), choice ("l1dest"), toggle ("l1sync", "CLOCK", blue), toggle ("l1key", "KBD SYNC", blue) }, 2 });
    sections.push_back ({ "ARPEGGIATORE", 190, 0, { knob ("arprate", VELOCITA), knob ("arpgate", "DURATA"), knob ("bpm", "BPM") },
                          { toggle ("arpon", "ARP"), choice ("arpmode"), toggle ("arpsync", "CLOCK", blue), choice ("arprange") }, 2 });
    sections.push_back ({ "OSC 1", 250, 0, { knob ("modamt", "OSC MOD"), knob ("pw", "PW") }, { choice ("osc1wave"), choice ("modtype") }, 2 });
    addAndMakeVisible (waveDisplay);
    sections.push_back ({ "OSC 2", 190, 0, { knob ("osc2semi", "SEMITONI"), knob ("osc2fine", "FINE"), knob ("oscmix", "OSC MIX") },
                          { choice ("osc2wave"), toggle ("osc2kbd", "KBD OFF", amber) }, 2 });
    sections.push_back ({ "AMPLIFICATORE", 372, 0, { knob ("aa", "ATTACCO"), knob ("ad", "DECADIM."), knob ("as", "SOSTEGNO"), knob ("ar", "RILASCIO"),
                                                     knob ("ampvel", VELOCITA), knob ("gain", "LIVELLO") }, {} });
    // ---- seconda fila
    sections.push_back ({ "LFO 2", 170, 1, { knob ("l2rate", VELOCITA), knob ("l2amt", QUANTITA) },
                          { choice ("l2wave"), choice ("l2dest"), toggle ("l2sync", "CLOCK", blue) }, 2 });
    sections.push_back ({ "MOD ENV", 190, 1, { knob ("mea", "ATTACCO"), knob ("med", "DECAD./RIL."), knob ("meamt", QUANTITA) },
                          { choice ("medest"), toggle ("meimp", "DA IMPULSE", amber) }, 2 });
    sections.push_back ({ "FILTRO", 310, 1, { knob ("cutoff", "FREQUENZA"), knob ("res", "RISONANZA"), knob ("envamt", "INVILUPPO"), knob ("drive", "DRIVE"),
                                              knob ("velenv", "VEL. INV.") }, { choice ("ftype"), choice ("kbd") }, 2 });
    sections.push_back ({ "INVILUPPO FILTRO", 250, 1, { knob ("fa", "ATTACCO"), knob ("fd", "DECADIM."), knob ("fs", "SOSTEGNO"), knob ("fr", "RILASCIO") }, {} });
    sections.push_back ({ "FX", 130, 1, { knob ("fxamt", QUANTITA), knob ("volume", "VOLUME") }, { choice ("fxtype") }, 1 });
    sections.push_back ({ "DELAY / RIVERBERO", 250, 1, { knob ("dlytime", "TEMPO"), knob ("dlyfb", "CODA"), knob ("dlybright", "BRILLANZA"), knob ("dlymix", "DRY/WET") },
                          { toggle ("dlyon", "ON"), choice ("dlytype"), toggle ("dlysync", "CLOCK", blue), toggle ("pingpong", "PING PONG", amber) }, 2 });

    // ---- pannello in basso a sinistra: ruota, Impulse Morph, modifica del morph, mutatore
    wheel.setRange (0, 1); wheel.setValue (0, juce::dontSendNotification);
    wheel.setTitle ("Ruota di modulazione");
    wheel.onValueChange = [this] { proc.wheelUi = (float) wheel.getValue(); };
    addAndMakeVisible (wheel);
    for (int k = 0; k < 3; ++k)
    {
        auto& b = impulse[k];
        b.setButtonText (juce::String (k + 1));
        b.setTitle ("Impulse morph " + juce::String (k + 1));
        b.getProperties().set ("led", true);
        b.getProperties().set ("ledColour", amber);
        const juce::String id = "imp" + juce::String (k + 1);
        mbstudio::midi::tag (b, id);
        b.onStateChange = [this, k, id]
        {
            const bool down = impulse[k].isDown();
            if (auto* par = proc.params.getParameter (id))
                if ((par->getValue() > .5f) != down) { par->beginChangeGesture(); par->setValueNotifyingHost (down ? 1.f : 0.f); par->endChangeGesture(); }
        };
        addAndMakeVisible (b);
    }
    morphEditBox.addItem ("MORPH: SUONA", 1);
    for (int s = 0; s < numMorphSources; ++s) morphEditBox.addItem ("MODIFICA " + morphSourceName (s), s + 2);
    morphEditBox.setSelectedId (1, juce::dontSendNotification);
    morphEditBox.setTitle ("Modifica morph");
    morphEditBox.onChange = [this]
    {
        const int s = morphEditBox.getSelectedId() - 2;
        if (s < 0) proc.endMorphEdit(); else proc.beginMorphEdit (s);
        repaint();
    };
    morphClearButton.onClick = [this]
    {
        const int s = proc.morphEditSource();
        if (s >= 0) { proc.endMorphEdit(); proc.clearMorph (s); proc.beginMorphEdit (s); }
        else for (int k = 0; k < numMorphSources; ++k) proc.clearMorph (k);
        repaint();
    };
    morphClearButton.setTooltip ("Cancella i punti d'arrivo della sorgente in modifica (o di tutte, se nessuna e' in modifica)");
    mutateStyle.addItemList ({ "VARIA", "MUTA", "CASUALE" }, 1);
    mutateStyle.setSelectedId (1, juce::dontSendNotification);
    mutateStyle.setTitle ("Stile del mutatore");
    mutateButton.onClick = [this] { proc.mutate (mutateStyle.getSelectedId() - 1); repaint(); };
    for (juce::Component* c : { (juce::Component*) &morphEditBox, (juce::Component*) &morphClearButton, (juce::Component*) &mutateStyle, (juce::Component*) &mutateButton })
        addAndMakeVisible (c);

    keyboard.setAvailableRange (36, 84);       // 49 tasti come lo strumento originale
    keyboard.setOctaveForMiddleC (4);
    keyboard.setScrollButtonWidth (22);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, C::ledGreen.withAlpha (.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, C::ledBlue.withAlpha (.25f));
    addAndMakeVisible (keyboard);

    addAndMakeVisible (midiOverlay);
    refreshPresets();
    setSize (W, H);
    ui::makeAccessible (*this);
    ui::installStandaloneMenu ("https://github.com/mircobi-lab/NorthPiedmont5#readme");
    startTimerHz (25);
}

NorthPiedmontEditor::~NorthPiedmontEditor()
{
    proc.endMorphEdit();
    proc.wheelUi = 0.f;
    setLookAndFeel (nullptr);
}

void NorthPiedmontEditor::refreshPresets()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("MBSTUDIO91");
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void NorthPiedmontEditor::timerCallback()
{
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) refreshPresets();
    if (panicFlash > 0) { --panicFlash; panicButton.setToggleState (panicFlash > 0, juce::dontSendNotification); }
    for (int k = 0; k < 3; ++k)
    {
        const bool on = proc.params.getRawParameterValue ("imp" + juce::String (k + 1))->load() > .5f;
        if (impulse[k].getToggleState() != on) impulse[k].setToggleState (on, juce::dontSendNotification);
    }
    const int m = proc.voiceMask.load();
    if (m != lastMask) { lastMask = m; repaint (ledArea); }
    bool morphChanged = false;
    for (auto* k : knobs) { const bool h = proc.hasMorph (k->id); if (h != k->morphLed) { k->morphLed = h; morphChanged = true; } }
    const int e = proc.morphEditSource();
    if (e != lastEdit) { lastEdit = e; morphEditBox.setSelectedId (e + 2, juce::dontSendNotification); morphChanged = true; }
    if (morphChanged) repaint();
    if (std::abs (proc.tempoShown.load() - lastTempo) > .05f) { lastTempo = proc.tempoShown.load(); repaint (sections[2].area.withHeight (20)); }
    waveDisplay.setWave (juce::roundToInt (proc.params.getRawParameterValue ("osc1wave")->load()));
    repaint (sections[1].area.withHeight (20)); repaint (sections[6].area.withHeight (20));   // LED degli LFO
}

void NorthPiedmontEditor::layoutSection (Section& s)
{
    auto a = s.area.withTrimmedTop (22);
    auto kr = a.removeFromTop (knobH + 16);
    for (auto* k : s.knobs) k->s.setBounds (kr.removeFromLeft (knobPitch).withTrimmedTop (16).withSizeKeepingCentre (knobW, knobH));
    if (s.title == "OSC 1") waveDisplay.setBounds (kr.reduced (4, 2).withTrimmedTop (4));
    a.removeFromTop (6);
    const int per = juce::jmax (1, s.perRow);
    const int w = (s.width - (per - 1) * 6) / per;
    for (size_t i = 0; i < s.controls.size(); ++i)
    {
        const int col = (int) i % per, line = (int) i / per;
        s.controls[i]->setBounds (a.getX() + col * (w + 6), a.getY() + line * (btnH + 6), w, btnH);
    }
}

void NorthPiedmontEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 10);
    header = r.removeFromTop (54);
    {
        auto h = header;
        panicButton.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 28)); h.removeFromRight (10);
        midiButtons.setBounds (h.removeFromRight (210).withSizeKeepingCentre (210, 28)); h.removeFromRight (14);
        saveButton.setBounds (h.removeFromRight (74).withSizeKeepingCentre (74, 28)); h.removeFromRight (6);
        loadButton.setBounds (h.removeFromRight (84).withSizeKeepingCentre (84, 28)); h.removeFromRight (12);
        nextButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        presetBox.setBounds (h.removeFromRight (250).withSizeKeepingCentre (250, 28));
        prevButton.setBounds (h.removeFromRight (30).withSizeKeepingCentre (30, 28));
        h.removeFromRight (14);
    }
    r.removeFromTop (10);
    r.removeFromBottom (18);
    bottomPanel = r.removeFromBottom (118);
    {
        auto b = bottomPanel;
        auto left = b.removeFromLeft (440);
        wheelArea = left.removeFromLeft (44);
        wheel.setBounds (wheelArea.withTrimmedTop (22).reduced (6, 0));
        left.removeFromLeft (10);
        impulseArea = left.removeFromLeft (190);
        {
            auto ia = impulseArea.withTrimmedTop (24);
            for (int k = 0; k < 3; ++k) impulse[k].setBounds (ia.getX() + k * 64, ia.getY(), 58, 34);
        }
        left.removeFromLeft (12);
        morphArea = left;
        {
            auto ma = morphArea.withTrimmedTop (24);
            morphEditBox.setBounds (ma.removeFromTop (btnH));
            ma.removeFromTop (6);
            morphClearButton.setBounds (ma.removeFromTop (btnH));
        }
        b.removeFromLeft (14);
        mutateArea = b.removeFromLeft (120);
        {
            auto ma = mutateArea.withTrimmedTop (24);
            mutateStyle.setBounds (ma.removeFromTop (btnH));
            ma.removeFromTop (6);
            mutateButton.setBounds (ma.removeFromTop (btnH));
        }
        b.removeFromLeft (16);
        keyboard.setBounds (b);
        keyboard.setKeyWidth ((float) (b.getWidth() - 44) / 29.f);
    }
    r.removeFromBottom (12);
    const int rowH = (r.getHeight() - 12) / 2;
    for (int row = 0; row < 2; ++row)
    {
        int x = r.getX();
        for (auto& s : sections)
        {
            if (s.row != row) continue;
            s.area = { x, r.getY() + row * (rowH + 12), s.width, rowH };
            x += s.width + gap;
            layoutSection (s);
        }
    }
    // LED delle voci sulla riga del titolo dell'amplificatore
    ledArea = juce::Rectangle<int> (sections[5].area.getRight() - 236, sections[5].area.getY(), 236, 16);
    midiOverlay.setBounds (getLocalBounds());
}

void NorthPiedmontEditor::paint (juce::Graphics& g)
{
    ui::paintChassis (g, getLocalBounds());
    ui::paintBrand (g, header.withWidth (juce::jmin (520, prevButton.getX() - 40)).reduced (0, 8).toFloat(), "NORTHPIEDMONT5");
    // LED delle 20 voci
    {
        auto a = ledArea.toFloat();
        ui::paintPrinted (g, a.removeFromLeft (44), "VOCI", 13.f, juce::Justification::centredLeft, C::printDim);
        for (int i = 0; i < Synth::maxVoices; ++i)
            ui::paintLed (g, { a.getX() + 5.f + i * 9.2f, a.getCentreY() }, 3.2f, C::ledGreen, (lastMask >> i) & 1 ? 1.f : 0.f);
    }
    ui::paintEngravedLine (g, { 20.f, (float) header.getBottom() + 4.f }, { (float) W - 20.f, (float) header.getBottom() + 4.f });
    for (size_t si = 0; si < sections.size(); ++si)
    {
        auto& s = sections[si];
        ui::paintChip (g, { (float) s.area.getX(), (float) s.area.getY(), ui::chipWidth (s.title, 16.f) + 14.f, 16.f }, s.title, 16.f);
        auto led = [&] (float level, juce::Colour c) { ui::paintLed (g, { (float) s.area.getRight() - 8.f, (float) s.area.getY() + 8.f }, 4.f, c, level); };
        if (s.title == "LFO 1") led (.5f + .5f * proc.lfo1Shown.load(), C::ledBlue);
        if (s.title == "LFO 2") led (.5f + .5f * proc.lfo2Shown.load(), C::ledBlue);
        if (s.title == "ARPEGGIATORE")
            ui::paintPrinted (g, { (float) s.area.getRight() - 96.f, (float) s.area.getY(), 96.f, 16.f },
                              juce::String (juce::roundToInt (lastTempo)) + (proc.hostTempo.load() ? " BPM HOST" : " BPM INT"), 13.f,
                              juce::Justification::centredRight, proc.hostTempo.load() ? C::ledGreen : C::printDim);
        for (auto* k : s.knobs)
        {
            auto lr = k->s.getBounds().toFloat().withY ((float) s.area.getY() + 22.f).withHeight (16.f).expanded (4.f, 0);
            ui::paintPrinted (g, lr, k->label, 13.f, juce::Justification::centred, C::printDim);
            if (k->morphLed) ui::paintLed (g, { (float) k->s.getRight() - 4.f, (float) k->s.getY() + 6.f }, 3.f, C::ledAmber, 1.f);
        }
        if (si + 1 < sections.size() && sections[si + 1].row == s.row)
            ui::paintEngravedLine (g, { (float) s.area.getRight() + gap / 2.f, (float) s.area.getY() + 4.f },
                                      { (float) s.area.getRight() + gap / 2.f, (float) s.area.getBottom() - 4.f });
    }
    // pannello in basso
    ui::paintEngravedLine (g, { 20.f, (float) bottomPanel.getY() - 6.f }, { (float) W - 20.f, (float) bottomPanel.getY() - 6.f });
    ui::paintChip (g, { (float) wheelArea.getX(), (float) wheelArea.getY(), ui::chipWidth ("MOD", 16.f) + 14.f, 16.f }, "MOD", 16.f);
    ui::paintChip (g, { (float) impulseArea.getX(), (float) impulseArea.getY(), ui::chipWidth ("IMPULSE MORPH", 16.f) + 14.f, 16.f }, "IMPULSE MORPH", 16.f);
    ui::paintPrinted (g, { (float) impulseArea.getX(), (float) impulseArea.getY() + 64.f, 190.f, 32.f },
                      "TIENI PREMUTO: I VALORI SALTANO", 13.f, juce::Justification::topLeft, C::printDim);
    ui::paintChip (g, { (float) morphArea.getX(), (float) morphArea.getY(), ui::chipWidth ("MORPH", 16.f) + 14.f, 16.f }, "MORPH", 16.f);
    ui::paintChip (g, { (float) mutateArea.getX(), (float) mutateArea.getY(), ui::chipWidth ("MUTATORE", 16.f) + 14.f, 16.f }, "MUTATORE", 16.f);
    {
        const int e = proc.morphEditSource();
        int total = 0;
        for (int k = 0; k < numMorphSources; ++k) total += proc.morphCount (k);
        const juce::String info = e >= 0 ? "GIRA I CONTROLLI FINO AL PUNTO D'ARRIVO"
                                         : (total == 0 ? "NESSUN PUNTO D'ARRIVO" : total == 1 ? "1 PUNTO D'ARRIVO" : juce::String (total) + " PUNTI D'ARRIVO");
        ui::paintPrinted (g, { (float) morphArea.getX(), (float) morphArea.getY() + 84.f, (float) morphArea.getWidth(), 18.f }, info, 13.f,
                          juce::Justification::centredLeft, e >= 0 ? C::ledAmber : C::printDim);
    }
    ui::paintPrinted (g, { (float) mutateArea.getX(), (float) mutateArea.getY() + 84.f, (float) mutateArea.getWidth(), 18.f }, proc.currentName, 13.f,
                      juce::Justification::centredLeft, C::printDim);
    ui::paintLogo (g, { (float) W - 200.f, (float) H - 19.f, 180.f, 12.f }, false, ui::Imprint::debossed, juce::Justification::right);
}

void NorthPiedmontEditor::paintOverChildren (juce::Graphics& g)
{
    // modifica del morph: cornice ambra intorno al pannello, come un tasto tenuto premuto
    if (proc.morphEditSource() >= 0)
    {
        g.setColour (C::ledAmber.withAlpha (.8f));
        g.drawRect (getLocalBounds().reduced (3), 2);
        ui::paintPrinted (g, { (float) W / 2.f - 200.f, 2.f, 400.f, 14.f }, "MODIFICA " + morphSourceName (proc.morphEditSource()), 13.f,
                          juce::Justification::centred, C::ledAmber);
    }
}
