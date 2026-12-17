// MBStudio91 NorthPiedmont5 - processore: parametri, morph (ruota, velocity, tre Impulse), suoni, mutatore.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "MBStudioMidi.h"

namespace np5
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
enum MorphSource { msWheel = 0, msVelocity, msImp1, msImp2, msImp3, numMorphSources };
juce::String morphSourceName (int source);
struct MorphTarget { int source; const char* id; float plain; };
struct Preset
{
    juce::String name;
    std::vector<std::pair<const char*, float>> values;
    std::vector<MorphTarget> morphs;
};
std::vector<Preset> factoryPresets();
juce::File presetFolder();
}

class NorthPiedmontProcessor : public juce::AudioProcessor
{
public:
    NorthPiedmontProcessor();
    ~NorthPiedmontProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "NorthPiedmont5"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);
    void requestPanic() { panicRequested = true; }
    void requestChordSet() { chordSetRequested = true; }

    // ---- morph (thread dei messaggi)
    void beginMorphEdit (int source);           // i controlli mostrano e modificano il punto d'arrivo del morph
    void endMorphEdit();                        // salva le differenze come punti d'arrivo e rimette i valori di base
    int morphEditSource() const { return editSource.load(); }
    void clearMorph (int source);
    bool hasMorph (const juce::String& paramId) const;          // per il LED accanto al controllo
    int morphCount (int source) const;
    // ---- mutatore
    enum MutateStyle { mutVary = 0, mutMutate, mutRandom };
    void mutate (int style);

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboardState;
    mbstudio::midi::MidiMapper midiMap { *this, "NorthPiedmont5" };
    juce::String currentName { "INIT" };
    std::atomic<int> voiceMask { 0 };
    std::atomic<float> lfo1Shown { 0.f }, lfo2Shown { 0.f }, wheelUi { 0.f }, tempoShown { 120.f };
    std::atomic<bool> hostTempo { false };
    std::atomic<uint64_t> chordMask { 1 };
    const np5::Wavetables& tables() const { return synth.tables(); }

private:
    struct Slot { juce::RangedAudioParameter* p = nullptr; std::atomic<float>* raw = nullptr; bool morphable = true; };
    np5::Params readParams();
    void applyPreset (const np5::Preset&);
    void replaceAll (const juce::ValueTree&);
    juce::ValueTree morphTree() const;
    void morphFromTree (const juce::ValueTree&);
    void clearAllMorphs();

    np5::Synth synth;
    std::vector<np5::Preset> presets;
    int current = 0;
    std::atomic<bool> panicRequested { false }, chordSetRequested { false };

    std::vector<Slot> slots;
    std::map<juce::String, int> index;
    // punti d'arrivo del morph, normalizzati 0..1 (negativo = nessuno): [parametro * 5 + sorgente]
    std::unique_ptr<std::atomic<float>[]> morph;
    std::atomic<int> editSource { -1 };
    std::vector<float> editBase;
    std::vector<float> plain;                   // valori del blocco dopo il morph
    float wheelMidi = 0, lastVelocity = .8f;
    juce::Random random;

    float f (const char* id) const { return plain[(size_t) index.at (id)]; }
    bool b (const char* id) const { return f (id) > .5f; }
    int i (const char* id) const { return juce::roundToInt (f (id)); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NorthPiedmontProcessor)
};
