#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <atomic>
#include <functional>

/*  MBStudio Launchkey MK2 — pad, tondi e tasti dei fader della Novation Launchkey MK2 (25/49/61) come comandi
    del plugin, con le luci dei 16 pad come ritorno.

    Fonte: Launchkey MK2 Programmer's Reference Guide v1.01 (Focusrite), letto il 17 dicembre 2026.
    - La tastiera resta in modo Basic (InControl spento): manopole CC 21-28, fader CC 41-48, master CC 7,
      tasti dei fader CC 51-59, tondi CC 104/105, pad note 36-51 (pad 1 = 40, pad 9 = 36) sul canale dei pad
      (10 di fabbrica: DA VERIFICARE sull'esemplare).
    - Le luci si mandano sulla porta InControl: Note On canale 16, note 36-51, velocity = colore della tavolozza.
    - Il plugin non ha un'uscita MIDI: le luci vanno direttamente alla porta InControl ("Launchkey MK2 61 Launchkey
      InControl" sul Mac, "MIDIOUT2 (Launchkey MK2 61)" su Windows). Se un'altra app (Live con la Launchkey come
      superficie di controllo) usa la stessa porta, le luci si contendono.

    Uso nel processore:
        mbstudio::midi::LaunchkeyMk2 launchkey;
        launchkey.colourFor = [this] (int pad) { return ...; };        // thread dei messaggi, 0..15 (0-7 riga alta)
        launchkey.onControl = [this] (int control, bool down) { ... };  // thread dei messaggi
        processBlock: togliere dal buffer i messaggi per cui launchkey.capture (msg) restituisce true.   */
namespace mbstudio::midi
{
class LaunchkeyMk2 : private juce::Timer
{
public:
    enum Control { pad0 = 0, roundUp = 16, roundDown = 17, faderButton0 = 20 };   // tasti dei fader 20-28 (CC 51-59)
    // tavolozza (indice di velocity) - DA VERIFICARE: la guida la mostra solo come immagine
    enum Colour { off = 0, white = 3, red = 5, redDim = 7, amber = 9, amberDim = 11, yellow = 13, green = 21, greenDim = 23,
                  cyan = 37, blue = 45, blueDim = 47, purple = 53, greyDim = 1 };

    LaunchkeyMk2();
    ~LaunchkeyMk2() override;

    bool capture (const juce::MidiMessage&) noexcept;   // thread audio
    bool isConnected() const noexcept { return connected.load(); }
    void pretendConnectedForTest() { connected = true; testMode = true; }   // solo per le prove senza tastiera
    juce::String portName() const { return outName; }
    int padChannel = 10;                                 // canale dei pad in modo Basic

    std::function<int (int pad)> colourFor;
    std::function<void (int control, bool down)> onControl;

    static int padNote (int pad) { static const int n[16] = { 40, 41, 42, 43, 48, 49, 50, 51, 36, 37, 38, 39, 44, 45, 46, 47 }; return n[pad & 15]; }

private:
    void timerCallback() override;
    void connect();
    bool testMode = false;
    void allOff();
    std::unique_ptr<juce::MidiOutput> out;
    juce::String outName;
    std::atomic<bool> connected { false };
    std::array<int, 16> sent {};
    int ticks = 0;
    juce::AbstractFifo fifo { 256 };
    std::array<int, 256> events {};
};
}
