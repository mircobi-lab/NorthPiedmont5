// MBStudio91 NorthPiedmont5 - processore: quattro slot multitimbrici (A-D), morph (ruota, velocity, tre Impulse),
// suoni, performance, mutatore, lettura dei file del Nord Lead 4.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
#include "Nl4Import.h"
#include "MBStudioMidi.h"
#include "MBStudioLaunchkey.h"

namespace np5
{
constexpr int numSlots = 4;
juce::String slotName (int slot);                            // "A".."D"
juce::String pid (int slot, const juce::String& baseId);    // id del parametro di uno slot (A senza prefisso, B "b_"...)
bool isGlobalParam (const juce::String& baseId);             // volume, bpm, tune, imp1-3
juce::String baseOf (const juce::String& fullId);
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
juce::File importFolder();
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

    // i programmi dell'host caricano un suono di fabbrica nello slot in modifica
    int getNumPrograms() override { return (int) presets.size(); }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- suoni e performance (thread dei messaggi)
    bool savePreset (const juce::File&);          // .np5: lo slot in modifica
    bool savePerformance (const juce::File&);     // .np5p: i quattro slot
    bool loadFile (const juce::File&);            // .np5 .np5p .nl4s .nl4p
    struct ImportResult { int programs = 0, performances = 0; juce::File folder; juce::String error; };
    ImportResult importArchive (const juce::File&);   // .nl4sbundle .nl4pbundle .zip (anche zip dentro zip)
    void requestPanic() { panicRequested = true; }
    void requestChordSet() { chordSetRequested = true; }

    // ---- banchi di suoni: 0 = MBSTUDIO91 (fabbrica), poi I MIEI SUONI e i banchi importati (thread dei messaggi)
    struct Bank { juce::String name; std::vector<juce::File> files; };
    void scanLibrary();
    const std::vector<Bank>& soundBanks() const { return banks; }
    int currentBank() const { return bankIndex; }
    int currentItem() const { return itemIndex; }
    int bankSize (int bank) const;
    juce::String bankItemName (int bank, int item) const;
    void selectBank (int bank);                    // sceglie il banco senza cambiare suono
    void loadBankItem (int bank, int item);        // carica un suono nello slot in modifica
    void stepSound (int dir);                      // suono precedente/successivo nel banco scelto
    int bankOfFolder (const juce::File& folder) const;   // primo banco dentro una cartella (dopo un'importazione)
    int focusSlot() const { return focus.load(); }
    void setFocusSlot (int s);
    juce::String slotSoundName (int s) const { return names[(size_t) juce::jlimit (0, 3, s)]; }

    // ---- morph (thread dei messaggi)
    void beginMorphEdit (int source);
    void endMorphEdit();
    int morphEditSource() const { return editSource.load(); }
    void clearMorph (int source);                 // solo i parametri dello slot in modifica
    bool hasMorph (const juce::String& fullId) const;
    int morphCount (int source) const;            // slot in modifica
    // ---- mutatore (slot in modifica)
    enum MutateStyle { mutVary = 0, mutMutate, mutRandom };
    void mutate (int style);

    juce::AudioProcessorValueTreeState params;
    juce::MidiKeyboardState keyboardState;
    mbstudio::midi::MidiMapper midiMap { *this, "NorthPiedmont5" };
    mbstudio::midi::LaunchkeyMk2 launchkey;     // pad, tondi e tasti dei fader della Launchkey MK2, con le luci dei pad
    juce::String currentName { "INIT" };          // nome dello slot in modifica (per il pannello)
    std::atomic<int> voiceMask { 0 }, slotActivity { 0 };
    std::atomic<float> lfo1Shown { 0.f }, lfo2Shown { 0.f }, wheelUi { 0.f }, tempoShown { 120.f };
    std::atomic<bool> hostTempo { false };
    const np5::Wavetables& tables() const { return synth[0].tables(); }
    std::atomic<int> changeCount { 0 };           // cresce quando cambiano nomi, slot o suoni (il pannello lo controlla)

private:
    struct Slot { juce::RangedAudioParameter* p = nullptr; std::atomic<float>* raw = nullptr; bool morphable = true; int slot = -1; juce::String base; };
    np5::Params readParams (int slot);
    void applyValues (int slot, const std::vector<std::pair<juce::String, float>>& values, bool resetFirst);
    void applyPreset (int slot, const np5::Preset&);
    void applyImported (int slot, const np5::ImportedSlot&);
    void replaceAll (const juce::ValueTree&);
    juce::ValueTree morphTree (int onlySlot) const;  // -1 = tutti, con id completi; altrimenti id di base
    void morphFromTree (const juce::ValueTree&, int intoSlot);   // -1 = id completi
    void clearMorphsOf (int slot);
    void clearAllMorphs();
    void setParam (const juce::String& fullId, float plain);
    void slotsChanged();

    np5::Synth synth[np5::numSlots];
    std::vector<np5::Preset> presets;
    std::vector<Bank> banks;
    int bankIndex = 0, itemIndex = 1;
    int current = 0;
    std::atomic<int> focus { 0 };
    std::array<juce::String, np5::numSlots> names;
    std::array<std::atomic<uint64_t>, np5::numSlots> chordMask;
    std::atomic<bool> panicRequested { false }, chordSetRequested { false };

    std::vector<Slot> slots;
    std::map<juce::String, int> index;                                   // id completo -> indice
    std::array<std::map<std::string, int, std::less<>>, np5::numSlots> slotIndex;   // id di base -> indice, per il thread audio
    std::unique_ptr<std::atomic<float>[]> morph;  // [parametro * 5 + sorgente], normalizzato 0..1, negativo = nessuno
    std::atomic<int> editSource { -1 };
    std::vector<float> editBase;
    std::vector<float> plain;
    float wheelMidi = 0, lastVelocity = .8f;
    juce::AudioBuffer<float> scratch;
    juce::MidiBuffer filtered;
    int padFlash = 0;
    void setupLaunchkey();
    std::array<juce::StringArray, 4> banksFor (int slot) const;
    std::array<std::array<int, 128>, np5::numSlots> sentNote {};       // nota mandata a ogni slot per ogni tasto
    juce::Random random;

    float f (int slot, std::string_view base) const;
    bool b (int slot, std::string_view base) const { return f (slot, base) > .5f; }
    int i (int slot, std::string_view base) const { return juce::roundToInt (f (slot, base)); }
    float g (const char* id) const { return plain[(size_t) index.at (id)]; }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NorthPiedmontProcessor)
};
