#include "MBStudioLaunchkey.h"

namespace mbstudio::midi
{
LaunchkeyMk2::LaunchkeyMk2()
{
    sent.fill (-1);
    startTimerHz (15);
}

LaunchkeyMk2::~LaunchkeyMk2()
{
    stopTimer();
    allOff();
}

void LaunchkeyMk2::allOff()
{
    if (out == nullptr) return;
    out->sendMessageNow (juce::MidiMessage::controllerEvent (16, 0, 0));   // BFh 00h 00h: spegne tutti i pad
    sent.fill (-1);
}

void LaunchkeyMk2::connect()
{
    // porta InControl della Launchkey MK2: "... Launchkey InControl" (Mac) o "MIDIOUT2 (Launchkey MK2 ..)" (Windows)
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
    {
        const auto n = d.name.toLowerCase();
        if (n.contains ("launchkey") && ! n.contains ("mk3") && ! n.contains ("mk4") && (n.contains ("incontrol") || n.contains ("midiout2")))
        {
            if (out != nullptr && outName == d.name) return;
            out = juce::MidiOutput::openDevice (d.identifier);
            if (out != nullptr) { outName = d.name; sent.fill (-1); connected = true; }
            return;
        }
    }
    if (out != nullptr) { out.reset(); outName.clear(); }
    connected = false;
}

bool LaunchkeyMk2::capture (const juce::MidiMessage& m) noexcept
{
    if (! connected.load (std::memory_order_relaxed)) return false;
    int code = -1; bool down = false;
    if ((m.isNoteOn() || m.isNoteOff()) && m.getChannel() == padChannel)
    {
        const int note = m.getNoteNumber();
        for (int p = 0; p < 16; ++p) if (padNote (p) == note) code = p;
        down = m.isNoteOn();
    }
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        if (cc == 104) code = roundUp;
        else if (cc == 105) code = roundDown;
        else if (cc >= 51 && cc <= 59) code = faderButton0 + (cc - 51);
        down = m.getControllerValue() >= 64;
    }
    if (code < 0) return false;
    int s1, n1, s2, n2;
    fifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) { events[(size_t) s1] = code | (down ? 0x100 : 0); fifo.finishedWrite (1); }
    return true;
}

void LaunchkeyMk2::timerCallback()
{
    if (++ticks % 30 == 1 && ! testMode) connect();             // ogni 2 s: tastiera collegata o staccata
    int s1, n1, s2, n2;
    const int ready = fifo.getNumReady();
    fifo.prepareToRead (ready, s1, n1, s2, n2);
    auto run = [this] (int start, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const int e = events[(size_t) (start + i)];
            if (onControl) onControl (e & 0xFF, (e & 0x100) != 0);
        }
    };
    run (s1, n1); run (s2, n2);
    fifo.finishedRead (n1 + n2);
    if (out == nullptr || ! colourFor) return;
    for (int p = 0; p < 16; ++p)
    {
        const int c = juce::jlimit (0, 127, colourFor (p));
        if (c == sent[(size_t) p]) continue;
        sent[(size_t) p] = c;
        out->sendMessageNow (juce::MidiMessage::noteOn (16, padNote (p), (juce::uint8) c));
    }
}
}
