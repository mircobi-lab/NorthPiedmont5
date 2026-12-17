#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "MBStudioLookAndFeel.h"
#include "MBStudioMidi.h"

// Schermo incassato dell'OSC 1: forma d'onda, nome e famiglia.
class WaveDisplay : public juce::Component
{
public:
    explicit WaveDisplay (NorthPiedmontProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void setWave (int w) { if (w != wave) { wave = w; repaint(); } }
private:
    NorthPiedmontProcessor& proc;
    int wave = -1;
};

class NorthPiedmontEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NorthPiedmontEditor (NorthPiedmontProcessor&);
    ~NorthPiedmontEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;
    struct Knob
    {
        juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::String base, label;
        bool morphLed = false;
        std::unique_ptr<APVTS::SliderAttachment> a;
    };
    struct Toggle { juce::TextButton b; juce::String base; std::unique_ptr<APVTS::ButtonAttachment> a; };
    struct Choice { juce::ComboBox c; juce::String base; std::unique_ptr<APVTS::ComboBoxAttachment> a; };
    struct Section
    {
        juce::String title; int width = 200; int row = 0;
        std::vector<Knob*> knobs; std::vector<juce::Component*> controls; int perRow = 2;
        juce::Rectangle<int> area;
    };

    void timerCallback() override;
    Knob* knob (const char* id, const juce::String& label);
    juce::Component* toggle (const char* id, const juce::String& text, const char* led = "ff3ee05c");
    juce::Component* choice (const char* id);
    void attachAll();                          // collega i controlli allo slot in modifica
    void refreshPresets();
    void scanLibrary();
    void layoutSection (Section&);
    void loadChosen (const juce::File&);
    void showMessage (const juce::String&);

    NorthPiedmontProcessor& proc;
    mbstudio::ui::HardwareLookAndFeel lnf;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Toggle> toggles;
    juce::OwnedArray<Choice> choices;
    std::vector<Section> sections;
    WaveDisplay waveDisplay { proc };

    juce::ComboBox presetBox, perfBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, loadButton { "CARICA" }, saveButton { "SALVA" }, panicButton { "PANIC" };
    juce::TextButton savePerfButton { "SALVA PERF." };
    juce::TextButton chordSetButton { "SET" };
    juce::TextButton slotButton[4], slotOn[4];
    std::unique_ptr<APVTS::ButtonAttachment> slotOnAtt[4];
    juce::TextButton impulse[3];
    juce::ComboBox morphEditBox, mutateStyle;
    juce::TextButton morphClearButton { "CANCELLA" }, mutateButton { "MUTA" };
    juce::Slider wheel { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    mbstudio::midi::MidiControls midiButtons { proc.midiMap };
    juce::MidiKeyboardComponent keyboard;
    mbstudio::midi::MidiLearnOverlay midiOverlay { proc.midiMap };
    std::unique_ptr<juce::FileChooser> chooser;

    std::vector<juce::File> programFiles, perfFiles;
    std::vector<juce::Component*> stripControls;
    juce::Rectangle<int> header, ledArea, stripArea, bottomPanel, impulseArea, morphArea, mutateArea, wheelArea;
    int panicFlash = 0, lastMask = -1, lastEdit = -2, lastFocus = -1, lastChange = -1, lastActivity = -1;
    float lastTempo = 0;
    juce::String message; int messageTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NorthPiedmontEditor)
};
