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
    proc.setCurrentProgram (argc > 2 ? std::atoi (argv[2]) : 1);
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
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "northpiedmont5.png"));
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds()), os);
    return 0;
}
