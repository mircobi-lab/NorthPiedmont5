// NorthPiedmont5 - immagine del pannello senza DAW, con un accordo che suona.
// Uso: NorthPiedmont5Snapshot <pannello.png> [preset]
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    NorthPiedmontProcessor proc;
    const double sr = 48000.0; const int block = 512;
    proc.setPlayConfigDetails (0, 2, sr, block);
    proc.prepareToPlay (sr, block);
    // terzo argomento: file da caricare (.nl4s .nl4p .np5 ...) o archivio da importare
    if (argc > 3)
    {
        juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (argv[3]));
        const auto ext = f.getFileExtension().toLowerCase();
        if (f.isDirectory())
        {
            // prova in blocco: ogni suono della cartella con un accordo, livelli e valori non validi
            int bad = 0, n = 0;
            for (const auto& e : juce::RangedDirectoryIterator (f, true, "*.np5;*.np5p", juce::File::findFiles))
            {
                proc.requestPanic();
                if (! proc.loadFile (e.getFile())) { std::printf ("NON CARICATO %s\n", e.getFile().getFileName().toRawUTF8()); ++bad; continue; }
                juce::AudioBuffer<float> b2 (2, 512); juce::MidiBuffer m2;
                for (int nn : { 48, 60, 64, 67 }) m2.addEvent (juce::MidiMessage::noteOn (1, nn, (juce::uint8) 100), 0);
                float pk = 0; double rms = 0; bool nan = false;
                for (int i = 0; i < 140; ++i)
                {
                    if (i == 100) for (int nn : { 48, 60, 64, 67 }) m2.addEvent (juce::MidiMessage::noteOff (1, nn), 0);
                    proc.processBlock (b2, m2); m2.clear();
                    for (int c = 0; c < 2; ++c) for (int k = 0; k < 512; ++k) { const float x = b2.getSample (c, k); if (! std::isfinite (x)) nan = true; pk = std::max (pk, std::abs (x)); rms += x * x; }
                }
                const double db = 10 * std::log10 (rms / (140 * 1024) + 1e-12);
                ++n;
                if (nan || pk > 1.25f || db < -60) { ++bad; std::printf ("%-40s picco %.2f rms %.1f %s\n", e.getFile().getFileName().toRawUTF8(), pk, db, nan ? "NAN" : ""); }
                else if (argc > 4) std::printf ("%-40s picco %.2f rms %.1f\n", e.getFile().getFileName().toRawUTF8(), pk, db);
            }
            std::printf ("provati %d, problemi %d\n", n, bad);
            return 0;
        }
        if (ext == ".zip" || ext.endsWith ("bundle")) { auto r = proc.importArchive (f); std::printf ("importati %d programmi, %d performance %s\n", r.programs, r.performances, r.error.toRawUTF8()); }
        else std::printf ("caricato %s: %s\n", f.getFileName().toRawUTF8(), proc.loadFile (f) ? "ok" : "ERRORE");
    }
    else proc.setCurrentProgram (argc > 2 ? std::atoi (argv[2]) : 1);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    for (int n : { 57, 60, 64, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    float pk = 0;
    for (int i = 0; i < 80; ++i) { proc.processBlock (buf, midi); midi.clear(); pk = juce::jmax (pk, buf.getMagnitude (0, block)); }
    std::printf ("picco %.3f\n", pk);
    {
        // prova del morph: modifica il punto d'arrivo di IMPULSE 2 sulla frequenza del filtro
        auto* cut = proc.params.getParameter ("cutoff");
        const float base = cut->getValue();
        const int before = proc.morphCount (np5::msImp2);
        proc.beginMorphEdit (np5::msImp2);
        cut->setValueNotifyingHost (.1f);
        proc.endMorphEdit();
        const bool ok = std::abs (cut->getValue() - base) < 1e-4f && proc.hasMorph ("cutoff") && proc.morphCount (np5::msImp2) == before + 1;
        // con IMPULSE 2 premuto il suono deve cambiare (filtro chiuso = meno energia)
        auto energy = [&] (bool press)
        {
            proc.params.getParameter ("imp2")->setValueNotifyingHost (press ? 1.f : 0.f);
            double e = 0; juce::MidiBuffer none;
            for (int i = 0; i < 20; ++i) { proc.processBlock (buf, none); e += buf.getRMSLevel (0, 0, block); }
            return e;
        };
        const double off = energy (false), on = energy (true);
        energy (false);
        juce::MemoryBlock st; proc.getStateInformation (st);
        proc.clearMorph (np5::msImp2);
        proc.setStateInformation (st.getData(), (int) st.getSize());
        const bool restored = proc.morphCount (np5::msImp2) == before + 1;
        std::printf ("morph: base %s, energia %.3f -> %.3f %s, stato %s\n", ok ? "ok" : "ERRORE", off, on, on < off * .8 ? "ok" : "ERRORE", restored ? "ok" : "ERRORE");
    }
    if (std::getenv ("NP5_TEST_LAUNCHKEY"))
    {
        // Launchkey MK2 senza tastiera: pad 2 (slot B), pad 9 (ON di A), tasto fader 3 (slot C), tondo giu'
        proc.midiMap.applyProfile (0);
        for (int i = 0; i < (int) mbstudio::midi::profiles().size(); ++i)
            if (mbstudio::midi::profiles()[(size_t) i].name.contains ("MK2")) proc.midiMap.applyProfile (i);
        proc.launchkey.pretendConnectedForTest();
        juce::MidiBuffer m;
        m.addEvent (juce::MidiMessage::noteOn (10, 41, (juce::uint8) 100), 0);
        m.addEvent (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 100), 1);
        m.addEvent (juce::MidiMessage::controllerEvent (1, 21, 0), 2);
        proc.processBlock (buf, m);
        const int midiLeft = m.getNumEvents();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const bool bFocus = proc.focusSlot() == 1;
        const bool aOff = proc.params.getRawParameterValue ("on")->load() < .5f;
        // la manopola 1 (CC 21) ora comanda il filtro dello slot B
        const auto* bind = proc.midiMap.bindingFor ("b_cutoff");
        m.clear(); m.addEvent (juce::MidiMessage::controllerEvent (1, 53, 127), 0);
        proc.processBlock (buf, m);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        std::printf ("launchkey: midi rimasto %d (atteso 0: pad tolti, CC 21 preso dalla mappa), focus B %s, A spento %s, manopola su b_cutoff %s, tasto fader 3 -> slot C %s\n",
                     midiLeft, bFocus ? "ok" : "ERRORE", aOff ? "ok" : "ERRORE", bind != nullptr ? "ok" : "ERRORE", proc.focusSlot() == 2 ? "ok" : "ERRORE");
        proc.params.getParameter ("on")->setValueNotifyingHost (1.f);
        proc.setFocusSlot (0);
    }
    if (std::getenv ("NP5_TEST_BANK"))
    {
        for (int b = 0; b < (int) proc.soundBanks().size(); ++b) std::printf ("banco %d: %s (%d)\n", b, proc.soundBanks()[(size_t) b].name.toRawUTF8(), proc.bankSize (b));
        const int b = (int) proc.soundBanks().size() - 1;
        proc.selectBank (b); proc.loadBankItem (b, 0);
        proc.stepSound (1); proc.stepSound (1); proc.stepSound (-1);
        std::printf ("banco scelto %d, suono %d: %s\n", proc.currentBank(), proc.currentItem(), proc.slotSoundName (proc.focusSlot()).toRawUTF8());
        proc.stepSound (-1); proc.stepSound (-1);
        std::printf ("dopo due indietro (in giro): suono %d di %d\n", proc.currentItem(), proc.bankSize (b));
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "northpiedmont5.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), os);
    return 0;
}
