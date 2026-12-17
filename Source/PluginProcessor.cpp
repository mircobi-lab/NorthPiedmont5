#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace np5
{
using APVTS = juce::AudioProcessorValueTreeState;
static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::String slotName (int s) { return juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 3, s))); }
bool isGlobalParam (const juce::String& id) { return id == "volume" || id == "bpm" || id == "tune" || id.startsWith ("imp"); }
juce::String pid (int slot, const juce::String& base)
{
    if (slot <= 0 || isGlobalParam (base)) return base;
    return juce::String::charToString ((juce::juce_wchar) ('a' + slot)) + "_" + base;
}
juce::String baseOf (const juce::String& id)
{
    return id.length() > 2 && id[1] == '_' && id[0] >= 'b' && id[0] <= 'd' ? id.substring (2) : id;
}

juce::String morphSourceName (int s)
{
    switch (s)
    {
        case msWheel: return "RUOTA";
        case msVelocity: return u8 ("VELOCIT\xc3\x80");
        case msImp1: return "IMPULSE 1";
        case msImp2: return "IMPULSE 2";
        case msImp3: return "IMPULSE 3";
        default: return {};
    }
}

juce::StringArray noteNames()
{
    juce::StringArray n;
    for (int k = 0; k < 128; ++k) n.add (juce::MidiMessage::getMidiNoteName (k, true, true, 4));
    return n;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout l;
    const Params d;
    auto ten = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v * 10.f, 1); })
                                              .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 10.f; });
    auto bip = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.005f ? "+" : "") + String (v * 10.f, 1); })
                                              .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 10.f; });
    auto semis = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (roundToInt (v)) + " ST"; });
    auto cents = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (roundToInt (v * 100)) + " CT"; });

    for (int s = 0; s < numSlots; ++s)
    {
        const String pre = slotName (s) + " ";
        auto id = [&] (const char* base) { return ParameterID { pid (s, base), 1 }; };
        auto F = [&] (const char* i, const char* name, float def) { l.add (std::make_unique<AudioParameterFloat> (id (i), pre + name, NormalisableRange<float> (0.f, 1.f), def, ten)); };
        auto Bp = [&] (const char* i, const char* name, float def) { l.add (std::make_unique<AudioParameterFloat> (id (i), pre + name, NormalisableRange<float> (-1.f, 1.f), def, bip)); };
        auto B = [&] (const char* i, const char* name, bool def) { l.add (std::make_unique<AudioParameterBool> (id (i), pre + name, def)); };
        auto C = [&] (const char* i, const char* name, StringArray items, int def) { l.add (std::make_unique<AudioParameterChoice> (id (i), pre + name, items, def)); };

        // SLOT (performance)
        B ("on", "Slot acceso", s == 0);
        {
            StringArray ch { "OMNI" }; for (int c = 1; c <= 16; ++c) ch.add ("CANALE " + String (c));
            C ("chan", "Canale MIDI", ch, 0);
        }
        C ("lokey", "Nota piu' bassa", noteNames(), 0);
        C ("hikey", "Nota piu' alta", noteNames(), 127);
        C ("oct", "Ottava", { "-2 OTT", "-1 OTT", "0 OTT", "+1 OTT", "+2 OTT" }, 2);
        // VOCE
        C ("vmode", "Modo voce", { "POLY", "LEGATO", "MONO", "UNISON 1", "UNISON 2", "UNISON 3" }, d.voiceMode);
        F ("glide", "Glide", d.glide); F ("unidet", "Unison detune", d.uniDetune);
        l.add (std::make_unique<AudioParameterFloat> (id ("bend"), pre + "Escursione bend", NormalisableRange<float> (1.f, 24.f, 1.f), d.bendRange, semis));
        B ("chordmem", "Memoria accordo", d.chordMem);
        // LFO 1
        C ("l1wave", "LFO 1 forma", { "TRIANGOLO", "QUADRA", "SEGA", "SEGA INV", "SEGA MORB", "INV MORB" }, d.lfo1Wave);
        F ("l1rate", "LFO 1 velocita'", d.lfo1Rate); Bp ("l1amt", "LFO 1 quantita'", d.lfo1Amt);
        C ("l1dest", "LFO 1 destinazione", { "FILTRO", "OSC MOD", "OSC MIX", "OSC 2", "AMP", "FX", "PW" }, d.lfo1Dest);
        B ("l1sync", "LFO 1 clock", d.lfo1Sync); B ("l1key", "LFO 1 riparte col tasto", d.lfo1KeySync);
        // ARPEGGIATORE
        B ("arpon", "Arpeggiatore", d.arpOn);
        C ("arpmode", "Arp direzione", { "SU", u8 ("GI\xc3\x99"), u8 ("SU/GI\xc3\x99"), "CASUALE", "POLY" }, d.arpMode);
        C ("arprange", "Arp ottave", { "1 OTTAVA", "2 OTTAVE", "3 OTTAVE", "4 OTTAVE" }, d.arpRange - 1);
        F ("arprate", "Arp velocita'", d.arpRate); B ("arpsync", "Arp clock", d.arpSync);
        l.add (std::make_unique<AudioParameterFloat> (id ("arpgate"), pre + "Arp durata nota", NormalisableRange<float> (.1f, .95f), d.arpGate, ten));
        // LFO 2
        C ("l2wave", "LFO 2 forma", { "QUADRA", "SEGA", "SEGA INV", "RUMORE", "CASUALE", "TRIANGOLO" }, d.lfo2Wave);
        F ("l2rate", "LFO 2 velocita'", d.lfo2Rate); Bp ("l2amt", "LFO 2 quantita'", d.lfo2Amt);
        C ("l2dest", "LFO 2 destinazione", { "FILTRO", "OSC MOD", "OSC 1+2", "OSC 2", "PAN", "PW", "OSC 1", "FX" }, d.lfo2Dest);
        B ("l2sync", "LFO 2 clock", d.lfo2Sync);
        // MOD ENV
        F ("mea", "Mod env attacco", d.meA); F ("med", "Mod env decadimento", d.meD); Bp ("meamt", "Mod env quantita'", d.meAmt);
        C ("medest", "Mod env destinazione", { "OSC MIX", "OSC MOD", "OSC 1+2", "OSC 2", "FX", "LFO 2", "OSC 1" }, d.meDest);
        B ("meimp", "Mod env da Impulse", d.meImpulse);
        // OSCILLATORI
        {
            StringArray w; for (int k = 0; k < numOsc1Waves; ++k) w.add (osc1WaveName (k));
            C ("osc1wave", "OSC 1 forma", w, d.osc1Wave);
        }
        C ("modtype", "OSC MOD tipo", { "FM 1", "FM 2", "FM 3", "SYNC MORB", "SYNC DURO" }, d.oscModType);
        F ("modamt", "OSC MOD quantita'", d.oscModAmt);
        C ("osc2wave", "OSC 2 forma", { "TRIANGOLO", "SEGA", "IMPULSO", "PWM", "RUMORE", "SINUSOIDE", "IMPULSO 25", "IMPULSO 10" }, d.osc2Wave);
        l.add (std::make_unique<AudioParameterFloat> (id ("osc2semi"), pre + "OSC 2 semitoni", NormalisableRange<float> (-60.f, 60.f, 1.f), d.osc2Semi, semis));
        l.add (std::make_unique<AudioParameterFloat> (id ("osc2fine"), pre + "OSC 2 fine", NormalisableRange<float> (-1.f, 1.f), d.osc2Fine, cents));
        B ("osc2kbd", "OSC 2 tastiera spenta", d.osc2KbdOff);
        F ("pw", "Larghezza impulso", d.pw); F ("oscmix", "OSC mix", d.oscMix);
        // FILTRO
        C ("ftype", "Filtro tipo", { "LP 12", "LP 24", "LP 48", "LADDER M", "LADDER TB", "BP 24", "HP 24" }, d.filterType);
        F ("cutoff", "Filtro frequenza", d.cutoff); F ("res", "Filtro risonanza", d.res); Bp ("envamt", "Filtro inviluppo", d.envAmt);
        F ("drive", "Filtro drive", d.drive); F ("velenv", "Velocity su inviluppo", d.velEnv);
        C ("kbd", "Filtro tastiera", { "KBD OFF", "KBD 1/3", "KBD 2/3", "KBD 1/1" }, d.kbdTrack);
        F ("fa", "Filtro attacco", d.fA); F ("fd", "Filtro decadimento", d.fD); F ("fs", "Filtro sostegno", d.fS); F ("fr", "Filtro rilascio", d.fR);
        // AMPLIFICATORE
        F ("aa", "Amp attacco", d.aA); F ("ad", "Amp decadimento", d.aD); F ("as", "Amp sostegno", d.aS); F ("ar", "Amp rilascio", d.aR);
        F ("ampvel", "Amp velocity", d.ampVel); F ("gain", "Livello", d.gain);
        // EFFETTI
        C ("fxtype", "FX tipo", { "OFF", "CRUSH", "DRIVE", "TALK 1", "TALK 2", "COMP", "COMB" }, d.fxType);
        F ("fxamt", "FX quantita'", d.fxAmt);
        C ("dlytype", "Delay/riverbero tipo", { "DELAY", "ROOM", "STAGE", "HALL" }, d.dlyType);
        B ("dlyon", "Delay/riverbero acceso", d.dlyOn); B ("dlysync", "Delay clock", d.dlySync); B ("pingpong", "Ping pong", d.pingPong);
        F ("dlytime", "Delay tempo / riverbero", d.dlyTime); F ("dlyfb", "Ripetizioni / coda", d.dlyFb); F ("dlybright", "Brillantezza", d.dlyBright);
        F ("dlymix", "Dry/wet", d.dlyMix);
    }
    // GENERALI
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bpm", 1 }, "Clock BPM", NormalisableRange<float> (40.f, 240.f, 1.f), d.bpm,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " BPM"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tune", 1 }, "Accordatura", NormalisableRange<float> (-1.f, 1.f), 0.f, cents));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0.f, 1.f), d.volume, ten));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "imp1", 1 }, "Impulse morph 1", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "imp2", 1 }, "Impulse morph 2", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "imp3", 1 }, "Impulse morph 3", false));
    return l;
}

// ---------------------------------------------------------------------------------- suoni di fabbrica
std::vector<Preset> factoryPresets()
{
    std::vector<Preset> v;
    auto add = [&] (const char* name, std::vector<std::pair<const char*, float>> vals, std::vector<MorphTarget> m = {})
    { v.push_back ({ name, std::move (vals), std::move (m) }); };
    // tutti suoni originali MBStudio91
    add ("INIT", {});
    add ("LEAD DEL MONVISO", { { "gain", 0.95f }, { "vmode", 1 }, { "glide", .3f }, { "osc1wave", 2 }, { "osc2wave", 1 }, { "osc2fine", .1f }, { "oscmix", .45f },
                               { "ftype", 3 }, { "cutoff", .5f }, { "res", .35f }, { "envamt", .45f }, { "fd", .5f }, { "fs", .35f }, { "drive", .3f },
                               { "l2dest", 3 }, { "l2wave", 0 }, { "dlyon", 1 }, { "dlymix", .22f }, { "dlyfb", .4f }, { "dlysync", 1 }, { "dlytime", .67f } },
          { { msWheel, "l1amt", .25f }, { msWheel, "cutoff", .7f }, { msImp1, "modtype", 4 }, { msImp1, "modamt", .45f } });
    add ("SYNC DELLA STURA", { { "gain", 1.0f }, { "vmode", 2 }, { "modtype", 4 }, { "modamt", .25f }, { "osc2wave", 1 }, { "oscmix", 0 }, { "meamt", .55f }, { "medest", 1 },
                               { "med", .45f }, { "cutoff", .62f }, { "res", .2f }, { "envamt", .25f }, { "fd", .45f }, { "fs", .5f }, { "glide", .18f } },
          { { msWheel, "modamt", .7f }, { msVelocity, "meamt", .9f } });
    add ("PAD DI LANGA", { { "vmode", 3 }, { "unidet", .55f }, { "osc1wave", 7 }, { "osc2wave", 3 }, { "oscmix", .5f }, { "osc2fine", .12f },
                           { "ftype", 1 }, { "cutoff", .48f }, { "res", .2f }, { "envamt", .25f }, { "fa", .62f }, { "fd", .7f }, { "fs", .5f }, { "fr", .65f },
                           { "aa", .58f }, { "ad", .6f }, { "ar", .7f }, { "l2dest", 5 }, { "l2amt", .4f }, { "l2rate", .2f },
                           { "dlyon", 1 }, { "dlytype", 3 }, { "dlymix", .4f }, { "dlyfb", .55f } },
          { { msWheel, "cutoff", .75f }, { msImp2, "dlymix", .8f } });
    add ("ARCHI DI CUNEO", { { "vmode", 4 }, { "unidet", .45f }, { "osc1wave", 2 }, { "osc2wave", 1 }, { "oscmix", .5f }, { "osc2fine", -.08f },
                             { "ftype", 0 }, { "cutoff", .58f }, { "envamt", .1f }, { "aa", .5f }, { "ad", .6f }, { "as", .85f }, { "ar", .62f },
                             { "dlyon", 1 }, { "dlytype", 2 }, { "dlymix", .35f }, { "dlyfb", .5f }, { "ampvel", .4f } });
    add ("BASSO TB DEL TANARO", { { "gain", 1.0f }, { "vmode", 2 }, { "osc1wave", 2 }, { "oscmix", 0 }, { "ftype", 4 }, { "cutoff", .3f }, { "res", .75f },
                                  { "envamt", .55f }, { "fa", 0 }, { "fd", .38f }, { "fs", 0 }, { "aa", 0 }, { "ad", .5f }, { "as", .6f }, { "ar", .2f },
                                  { "drive", .35f }, { "velenv", .6f }, { "glide", .12f }, { "kbd", 1 } },
          { { msImp1, "res", .95f }, { msImp1, "envamt", .8f }, { msWheel, "cutoff", .55f } });
    add ("BASSO LADDER M", { { "gain", 1.0f }, { "vmode", 2 }, { "osc1wave", 3 }, { "osc2wave", 1 }, { "osc2semi", -12 }, { "oscmix", .5f }, { "ftype", 3 },
                             { "cutoff", .28f }, { "res", .3f }, { "envamt", .5f }, { "fd", .35f }, { "fs", .15f }, { "ar", .25f }, { "drive", .5f }, { "kbd", 2 } });
    add ("ARP DELLE ALPI", { { "gain", 0.95f }, { "arpon", 1 }, { "arpmode", 2 }, { "arprange", 2 }, { "arprate", 10.f / 12 }, { "arpsync", 1 }, { "osc1wave", 4 },
                             { "osc2wave", 1 }, { "osc2semi", 12 }, { "oscmix", .3f }, { "cutoff", .45f }, { "res", .45f }, { "envamt", .5f },
                             { "fd", .38f }, { "fs", .1f }, { "ad", .45f }, { "as", .3f }, { "ar", .4f },
                             { "dlyon", 1 }, { "dlysync", 1 }, { "dlytime", .67f }, { "dlyfb", .45f }, { "dlymix", .3f }, { "pingpong", 1 } },
          { { msWheel, "cutoff", .8f }, { msImp1, "arpmode", 3 }, { msImp2, "arprange", 3 } });
    add ("CAMPANE DI SALUZZO", { { "osc1wave", 11 }, { "modtype", 0 }, { "modamt", .2f }, { "osc2wave", 0 }, { "osc2semi", 19 }, { "oscmix", 0 },
                                 { "meamt", .4f }, { "medest", 1 }, { "med", .55f }, { "cutoff", .85f }, { "aa", 0 }, { "ad", .72f }, { "as", 0 }, { "ar", .7f },
                                 { "dlyon", 1 }, { "dlytype", 3 }, { "dlymix", .35f }, { "dlyfb", .6f } });
    add ("FM DI VETRO", { { "osc1wave", 0 }, { "modtype", 1 }, { "modamt", .35f }, { "osc2wave", 0 }, { "osc2semi", 12 }, { "oscmix", 0 },
                          { "meamt", .5f }, { "medest", 1 }, { "med", .4f }, { "cutoff", .9f }, { "ad", .6f }, { "as", .15f }, { "ar", .55f }, { "ampvel", .6f } },
          { { msVelocity, "modamt", .7f } });
    add ("PIANO ELETTRICO 91", { { "osc1wave", 23 }, { "modtype", 0 }, { "modamt", .15f }, { "osc2wave", 0 }, { "osc2semi", 12 }, { "meamt", .3f },
                                 { "medest", 1 }, { "med", .45f }, { "cutoff", .62f }, { "envamt", .2f }, { "fd", .5f }, { "fs", .2f },
                                 { "ad", .68f }, { "as", .1f }, { "ar", .45f }, { "ampvel", .7f }, { "l1dest", 4 }, { "l1amt", .25f }, { "l1rate", .48f },
                                 { "dlyon", 1 }, { "dlytype", 1 }, { "dlymix", .25f } },
          { { msWheel, "l1amt", .7f } });
    add ("ORGANO DEL SANTUARIO", { { "gain", .52f }, { "osc1wave", 31 }, { "oscmix", 0 }, { "cutoff", .8f }, { "aa", .05f }, { "ar", .3f }, { "ampvel", 0 },
                                   { "fxtype", 2 }, { "fxamt", .2f }, { "l2dest", 4 }, { "l2amt", .35f }, { "l2rate", .45f },
                                   { "dlyon", 1 }, { "dlytype", 3 }, { "dlymix", .3f } },
          { { msImp1, "osc1wave", 33 }, { msWheel, "l2rate", .75f } });
    add ("VOCE FORMANTE", { { "vmode", 1 }, { "glide", .2f }, { "osc1wave", 27 }, { "oscmix", 0 }, { "cutoff", .75f }, { "aa", .2f }, { "ar", .4f },
                            { "l2dest", 2 }, { "l2wave", 3 }, { "l2amt", .15f }, { "l2rate", .55f }, { "dlyon", 1 }, { "dlytype", 2 }, { "dlymix", .3f } },
          { { msImp1, "osc1wave", 28 }, { msImp2, "osc1wave", 29 }, { msImp3, "osc1wave", 30 } });
    add ("TALK BOX PIEMONTE", { { "gain", 0.65f }, { "vmode", 3 }, { "osc1wave", 2 }, { "osc2wave", 2 }, { "oscmix", .4f }, { "cutoff", .7f }, { "fxtype", 3 },
                                { "fxamt", .2f }, { "meamt", .7f }, { "medest", 4 }, { "mea", .3f }, { "med", .55f }, { "ar", .3f } },
          { { msWheel, "fxamt", .9f } });
    add ("CRUSH DIGITALE", { { "osc1wave", 21 }, { "osc2wave", 3 }, { "oscmix", .3f }, { "cutoff", .55f }, { "res", .4f }, { "envamt", .4f },
                             { "fd", .4f }, { "fs", .2f }, { "fxtype", 1 }, { "fxamt", .3f }, { "l1dest", 5 }, { "l1amt", .4f }, { "l1rate", .35f } },
          { { msImp1, "fxamt", .85f } });
    add ("COMB METALLICO", { { "osc1wave", 2 }, { "osc2wave", 4 }, { "osc2semi", 30 }, { "oscmix", .6f }, { "cutoff", .7f }, { "fxtype", 6 },
                             { "fxamt", .4f }, { "l2dest", 0 }, { "l1dest", 5 }, { "l1amt", .5f }, { "l1rate", .2f }, { "l1wave", 0 },
                             { "aa", .3f }, { "ar", .55f } });
    add ("UNISONO GROSSO", { { "gain", 0.7f }, { "vmode", 5 }, { "unidet", .7f }, { "osc1wave", 2 }, { "osc2wave", 1 }, { "osc2semi", -12 }, { "oscmix", .45f },
                             { "ftype", 2 }, { "cutoff", .5f }, { "res", .2f }, { "envamt", .35f }, { "fd", .55f }, { "fs", .4f }, { "ar", .35f },
                             { "fxtype", 5 }, { "fxamt", .35f } },
          { { msWheel, "unidet", 1 }, { msWheel, "cutoff", .75f } });
    add ("PWM DEGLI ANNI 80", { { "vmode", 3 }, { "osc1wave", 6 }, { "osc2wave", 3 }, { "osc2fine", .07f }, { "oscmix", .5f }, { "l2dest", 5 },
                               { "l2amt", .55f }, { "l2rate", .3f }, { "l2wave", 1 }, { "cutoff", .55f }, { "envamt", .2f }, { "aa", .3f }, { "ar", .5f },
                               { "dlyon", 1 }, { "dlytype", 2 }, { "dlymix", .3f } });
    add ("FILTRO CHE CAMMINA", { { "gain", 0.68f }, { "osc1wave", 2 }, { "osc2wave", 2 }, { "oscmix", .5f }, { "ftype", 5 }, { "cutoff", .45f }, { "res", .7f },
                                 { "l1dest", 0 }, { "l1amt", .45f }, { "l1sync", 1 }, { "l1rate", 8.f / 12 }, { "l1wave", 2 }, { "aa", .2f }, { "ar", .5f },
                                 { "dlyon", 1 }, { "dlysync", 1 }, { "dlytime", 7.f / 12 }, { "dlymix", .3f } },
          { { msImp1, "ftype", 6 }, { msImp2, "ftype", 3 } });
    add ("OTTONI SUL PO", { { "vmode", 3 }, { "unidet", .35f }, { "osc1wave", 2 }, { "osc2wave", 1 }, { "oscmix", .5f }, { "osc2fine", .05f },
                            { "cutoff", .38f }, { "res", .15f }, { "envamt", .55f }, { "fa", .3f }, { "fd", .5f }, { "fs", .45f }, { "aa", .2f },
                            { "ar", .4f }, { "velenv", .5f } },
          { { msVelocity, "envamt", .8f } });
    add ("RUMORE DI VENTO", { { "gain", 0.6f }, { "osc2wave", 4 }, { "osc2semi", 18 }, { "osc2fine", .7f }, { "oscmix", 1 }, { "ftype", 5 }, { "cutoff", .55f },
                              { "res", .6f }, { "l2dest", 0 }, { "l2wave", 3 }, { "l2amt", .5f }, { "l2rate", .15f }, { "aa", .55f }, { "ar", .7f },
                              { "dlyon", 1 }, { "dlytype", 3 }, { "dlymix", .5f }, { "dlyfb", .7f } });
    add ("PIANO DI VETRO", { { "osc1wave", 35 }, { "oscmix", 0 }, { "cutoff", .55f }, { "envamt", .3f }, { "fd", .55f }, { "fs", .1f },
                             { "ad", .7f }, { "as", 0 }, { "ar", .5f }, { "ampvel", .7f }, { "velenv", .6f }, { "kbd", 3 },
                             { "dlyon", 1 }, { "dlytype", 1 }, { "dlymix", .25f } });
    add ("DIGITALE ANNI 90", { { "osc1wave", 19 }, { "osc2wave", 2 }, { "osc2semi", 7 }, { "oscmix", .3f }, { "cutoff", .6f }, { "res", .3f },
                               { "envamt", .3f }, { "fd", .45f }, { "fs", .3f }, { "ar", .35f }, { "chordmem", 0 },
                               { "dlyon", 1 }, { "dlysync", 1 }, { "dlytime", 8.f / 12 }, { "dlymix", .25f } });
    add ("STAB ACCORDO", { { "gain", 1.0f }, { "chordmem", 1 }, { "osc1wave", 2 }, { "osc2wave", 2 }, { "oscmix", .4f }, { "cutoff", .42f }, { "res", .3f },
                           { "envamt", .5f }, { "fd", .35f }, { "fs", 0 }, { "ad", .45f }, { "as", 0 }, { "ar", .35f },
                           { "dlyon", 1 }, { "dlysync", 1 }, { "dlytime", 7.f / 12 }, { "dlymix", .3f }, { "pingpong", 1 } });
    add ("ACIDO MBSTUDIO", { { "vmode", 2 }, { "osc1wave", 2 }, { "oscmix", 0 }, { "ftype", 4 }, { "cutoff", .22f }, { "res", .85f }, { "envamt", .65f },
                             { "fd", .3f }, { "fs", 0 }, { "drive", .6f }, { "ad", .4f }, { "as", .5f }, { "ar", .15f }, { "glide", .1f },
                             { "arpon", 1 }, { "arpmode", 0 }, { "arprange", 1 }, { "arprate", 10.f / 12 }, { "arpgate", .6f } },
          { { msWheel, "cutoff", .55f }, { msImp1, "fxtype", 2 }, { msImp1, "fxamt", .6f } });
    add ("TRAPPOLA SOFT SYNC", { { "gain", 1.0f }, { "vmode", 1 }, { "glide", .25f }, { "modtype", 3 }, { "modamt", .3f }, { "osc1wave", 2 }, { "osc2wave", 0 },
                                 { "l1dest", 1 }, { "l1amt", .35f }, { "l1rate", .4f }, { "cutoff", .6f }, { "res", .2f }, { "ar", .3f } },
          { { msWheel, "modamt", .8f } });
    return v;
}

juce::File presetFolder()
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MBStudio91").getChildFile ("NorthPiedmont5");
    f.createDirectory();
    return f;
}
juce::File importFolder()
{
    auto f = presetFolder().getChildFile ("Importati");
    f.createDirectory();
    return f;
}
}

using namespace np5;

// ============================================================================================ costruzione
NorthPiedmontProcessor::NorthPiedmontProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "NorthPiedmont5", createLayout())
{
    for (auto* par : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par))
        {
            Slot s; s.p = rp; s.raw = params.getRawParameterValue (rp->paramID);
            const auto& id = rp->paramID;
            s.base = baseOf (id);
            s.slot = isGlobalParam (s.base) ? -1 : (id != s.base ? id[0] - 'a' : 0);
            static const juce::StringArray fixed { "on", "chan", "lokey", "hikey", "oct", "bend" };
            s.morphable = s.slot >= 0 && ! fixed.contains (s.base);
            index[id] = (int) slots.size();
            if (s.slot >= 0) slotIndex[(size_t) s.slot][s.base.toStdString()] = (int) slots.size();
            slots.push_back (s);
        }
    plain.assign (slots.size(), 0.f);
    morph.reset (new std::atomic<float>[slots.size() * numMorphSources]);
    clearAllMorphs();
    for (auto& c : chordMask) c = 1;
    for (auto& s : sentNote) s.fill (-1);
    presets = factoryPresets();
    for (auto& s : synth) s.prepare (44100.0);
    midiMap.setBanks (banksFor (0));
    midiMap.loadDefault();
    // nessuna assegnazione salvata: sceglie il profilo dal controller collegato (Launchkey MK2, Launch Control XL...)
    {
        juce::StringArray ports;
        for (const auto& d : juce::MidiInput::getAvailableDevices()) ports.add (d.name);
        midiMap.autoSelectFromPorts (ports);
    }
    setupLaunchkey();
    scanLibrary();
    for (int s = 1; s < numSlots; ++s) names[(size_t) s] = "INIT";
    setCurrentProgram (1);
}

bool NorthPiedmontProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NorthPiedmontProcessor::prepareToPlay (double sampleRate, int block)
{
    for (int s = 0; s < numSlots; ++s) { synth[s].prepare (sampleRate); synth[s].setChord (chordMask[(size_t) s].load()); }
    scratch.setSize (2, juce::jmax (512, block));
    filtered.ensureSize (8192);
    for (auto& s : sentNote) s.fill (-1);
}

float NorthPiedmontProcessor::f (int slot, std::string_view base) const
{
    const auto& m = slotIndex[(size_t) slot];
    auto it = m.find (base);
    return it != m.end() ? plain[(size_t) it->second] : 0.f;
}

void NorthPiedmontProcessor::setParam (const juce::String& id, float v)
{
    if (auto it = index.find (id); it != index.end())
    {
        auto* p = slots[(size_t) it->second].p;
        p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
}

void NorthPiedmontProcessor::slotsChanged()
{
    currentName = names[(size_t) focus.load()];
    ++changeCount;
}

void NorthPiedmontProcessor::setFocusSlot (int s)
{
    if (editSource.load() >= 0) endMorphEdit();
    focus = juce::jlimit (0, numSlots - 1, s);
    midiMap.retargetBanks (banksFor (focus.load()));      // manopole e fader seguono lo slot in modifica
    slotsChanged();
}

std::array<juce::StringArray, 4> NorthPiedmontProcessor::banksFor (int s) const
{
    auto bank = [s] (std::initializer_list<const char*> ids) { juce::StringArray a; for (auto* id : ids) a.add (pid (s, id)); return a; };
    return { bank ({ "cutoff", "res", "envamt", "drive", "l1rate", "l1amt", "modamt", "oscmix" }),
             bank ({ "fa", "fd", "fs", "fr", "aa", "ad", "as", "ar" }),
             bank ({ "glide", "l2rate", "l2amt", "meamt", "fxamt", "dlymix", "dlyfb", "volume" }),
             bank ({ "osc2semi", "osc2fine", "pw", "mea", "med", "gain", "dlytime", "dlybright" }) };
}

// Launchkey MK2: riga alta dei pad = slot A-D, Impulse 1-3, PANIC; riga bassa = ON degli slot A-D, ARP, ACCORDO,
// MUTA, suono successivo. Tondi = suono precedente/successivo. Tasti dei fader 1-4 = slot A-D, 5-8 = ON degli slot.
void NorthPiedmontProcessor::setupLaunchkey()
{
    using LK = mbstudio::midi::LaunchkeyMk2;
    auto toggle = [this] (const juce::String& id)
    {
        if (auto* p = params.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > .5f ? 0.f : 1.f); p->endChangeGesture(); }
    };
    auto step = [this] (int dir) { stepSound (dir); };
    launchkey.onControl = [this, toggle, step] (int c, bool down)
    {
        if (c >= 4 && c <= 6)   // Impulse: momentanei
        {
            if (auto* p = params.getParameter ("imp" + juce::String (c - 3))) { p->beginChangeGesture(); p->setValueNotifyingHost (down ? 1.f : 0.f); p->endChangeGesture(); }
            return;
        }
        if (! down) return;
        if (c >= 0 && c <= 3) setFocusSlot (c);
        else if (c == 7) { requestPanic(); keyboardState.allNotesOff (0); padFlash = 8; }
        else if (c >= 8 && c <= 11) toggle (pid (c - 8, "on"));
        else if (c == 12) toggle (pid (focus.load(), "arpon"));
        else if (c == 13) toggle (pid (focus.load(), "chordmem"));
        else if (c == 14) mutate (mutVary);
        else if (c == 15 || c == LK::roundDown) step (1);
        else if (c == LK::roundUp) step (-1);
        else if (c >= LK::faderButton0 && c < LK::faderButton0 + 4) setFocusSlot (c - LK::faderButton0);
        else if (c >= LK::faderButton0 + 4 && c < LK::faderButton0 + 8) toggle (pid (c - LK::faderButton0 - 4, "on"));
    };
    launchkey.colourFor = [this] (int pad)
    {
        auto on = [this] (const juce::String& id) { return params.getRawParameterValue (id)->load() > .5f; };
        const int fs = focus.load();
        if (pad <= 3)
        {
            if (pad == fs) return (int) LK::blue;
            if (! on (pid (pad, "on"))) return (int) LK::off;
            return (slotActivity.load() >> pad) & 1 ? (int) LK::green : (int) LK::greenDim;
        }
        if (pad <= 6) return on ("imp" + juce::String (pad - 3)) ? (int) LK::amber : (int) LK::amberDim;
        if (pad == 7) { if (padFlash > 0) { --padFlash; return (int) LK::red; } return (int) LK::redDim; }
        if (pad <= 11) return on (pid (pad - 8, "on")) ? (int) LK::green : (int) LK::redDim;
        if (pad == 12) return on (pid (fs, "arpon")) ? (int) LK::green : (int) LK::greyDim;
        if (pad == 13) return on (pid (fs, "chordmem")) ? (int) LK::amber : (int) LK::greyDim;
        if (pad == 14) return (int) LK::purple;
        return (int) LK::blueDim;
    };
}

// ============================================================================================ banchi
void NorthPiedmontProcessor::scanLibrary()
{
    const juce::String keep = bankIndex < (int) banks.size() ? banks[(size_t) bankIndex].name : juce::String ("MBSTUDIO91");
    banks.clear();
    banks.push_back ({ "MBSTUDIO91", {} });
    std::vector<juce::File> files;
    for (const auto& e : juce::RangedDirectoryIterator (presetFolder(), true, "*.np5", juce::File::findFiles)) files.push_back (e.getFile());
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFullPathName().compareNatural (b.getFullPathName()) < 0; });
    // nome del banco: "I MIEI SUONI" per la cartella principale, altrimenti la cartella del banco importato
    auto group = [] (const juce::File& f)
    {
        auto dir = f.getParentDirectory();
        if (dir == presetFolder()) return juce::String ("I MIEI SUONI");
        if (dir.getFileName() == "Programmi") dir = dir.getParentDirectory();
        return mbstudio::ui::upper (dir.getFileName().replaceCharacter ('_', ' '));
    };
    for (auto& f : files)
    {
        const auto g = group (f);
        auto it = std::find_if (banks.begin(), banks.end(), [&] (const Bank& b) { return b.name == g; });
        if (it == banks.end()) { banks.push_back ({ g, {} }); it = banks.end() - 1; }
        it->files.push_back (f);
    }
    // "I MIEI SUONI" subito dopo la fabbrica
    std::stable_partition (banks.begin() + 1, banks.end(), [] (const Bank& b) { return b.name == "I MIEI SUONI"; });
    bankIndex = 0;
    for (int i = 0; i < (int) banks.size(); ++i) if (banks[(size_t) i].name == keep) bankIndex = i;
    itemIndex = juce::jlimit (0, juce::jmax (0, bankSize (bankIndex) - 1), itemIndex);
    ++changeCount;
}

int NorthPiedmontProcessor::bankSize (int b) const
{
    if (b == 0) return (int) presets.size();
    return b > 0 && b < (int) banks.size() ? (int) banks[(size_t) b].files.size() : 0;
}

juce::String NorthPiedmontProcessor::bankItemName (int b, int i) const
{
    if (b == 0) return i >= 0 && i < (int) presets.size() ? presets[(size_t) i].name : juce::String();
    if (b < 0 || b >= (int) banks.size() || i < 0 || i >= (int) banks[(size_t) b].files.size()) return {};
    return mbstudio::ui::upper (banks[(size_t) b].files[(size_t) i].getFileNameWithoutExtension());
}

void NorthPiedmontProcessor::selectBank (int b)
{
    bankIndex = juce::jlimit (0, juce::jmax (0, (int) banks.size() - 1), b);
    itemIndex = -1;
    ++changeCount;
}

void NorthPiedmontProcessor::loadBankItem (int b, int i)
{
    if (i < 0 || i >= bankSize (b)) return;
    bankIndex = b; itemIndex = i;
    if (b == 0) setCurrentProgram (i);
    else loadFile (banks[(size_t) b].files[(size_t) i]);
    ++changeCount;
}

void NorthPiedmontProcessor::stepSound (int dir)
{
    const int n = bankSize (bankIndex);
    if (n <= 0) return;
    const int next = itemIndex < 0 ? (dir > 0 ? 0 : n - 1) : (itemIndex + dir + n) % n;   // in giro dentro il banco
    loadBankItem (bankIndex, next);
}

int NorthPiedmontProcessor::bankOfFolder (const juce::File& folder) const
{
    for (int b = 1; b < (int) banks.size(); ++b)
        if (! banks[(size_t) b].files.empty() && banks[(size_t) b].files.front().isAChildOf (folder)) return b;
    return -1;
}

// ============================================================================================ audio
np5::Params NorthPiedmontProcessor::readParams (int s)
{
    Params p;
    p.voiceMode = i (s, "vmode"); p.glide = f (s, "glide"); p.uniDetune = f (s, "unidet"); p.bendRange = f (s, "bend"); p.chordMem = b (s, "chordmem");
    p.lfo1Wave = i (s, "l1wave"); p.lfo1Rate = f (s, "l1rate"); p.lfo1Amt = f (s, "l1amt"); p.lfo1Dest = i (s, "l1dest"); p.lfo1Sync = b (s, "l1sync"); p.lfo1KeySync = b (s, "l1key");
    p.arpOn = b (s, "arpon"); p.arpMode = i (s, "arpmode"); p.arpRange = i (s, "arprange") + 1; p.arpRate = f (s, "arprate"); p.arpSync = b (s, "arpsync");
    p.arpGate = f (s, "arpgate"); p.bpm = g ("bpm");
    p.lfo2Wave = i (s, "l2wave"); p.lfo2Rate = f (s, "l2rate"); p.lfo2Amt = f (s, "l2amt"); p.lfo2Dest = i (s, "l2dest"); p.lfo2Sync = b (s, "l2sync");
    p.meA = f (s, "mea"); p.meD = f (s, "med"); p.meAmt = f (s, "meamt"); p.meDest = i (s, "medest"); p.meImpulse = b (s, "meimp");
    p.osc1Wave = i (s, "osc1wave"); p.oscModType = i (s, "modtype"); p.oscModAmt = f (s, "modamt");
    p.osc2Wave = i (s, "osc2wave"); p.osc2Semi = f (s, "osc2semi"); p.osc2Fine = f (s, "osc2fine"); p.osc2KbdOff = b (s, "osc2kbd");
    p.pw = f (s, "pw"); p.oscMix = f (s, "oscmix");
    p.filterType = i (s, "ftype"); p.cutoff = f (s, "cutoff"); p.res = f (s, "res"); p.envAmt = f (s, "envamt"); p.drive = f (s, "drive"); p.velEnv = f (s, "velenv");
    p.kbdTrack = i (s, "kbd"); p.fA = f (s, "fa"); p.fD = f (s, "fd"); p.fS = f (s, "fs"); p.fR = f (s, "fr");
    p.aA = f (s, "aa"); p.aD = f (s, "ad"); p.aS = f (s, "as"); p.aR = f (s, "ar"); p.ampVel = f (s, "ampvel"); p.gain = f (s, "gain");
    p.fxType = i (s, "fxtype"); p.fxAmt = f (s, "fxamt");
    p.dlyType = i (s, "dlytype"); p.dlyOn = b (s, "dlyon"); p.dlySync = b (s, "dlysync"); p.pingPong = b (s, "pingpong");
    p.dlyTime = f (s, "dlytime"); p.dlyFb = f (s, "dlyfb"); p.dlyBright = f (s, "dlybright"); p.dlyMix = f (s, "dlymix");
    p.tune = g ("tune"); p.volume = g ("volume");
    return p;
}

void NorthPiedmontProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();
    // comandi della Launchkey MK2 (pad, tondi, tasti dei fader): non suonano e non vanno al MIDI Learn
    if (launchkey.isConnected())
    {
        filtered.clear();
        for (const auto meta : midi)
            if (! launchkey.capture (meta.getMessage())) filtered.addEvent (meta.getMessage(), meta.samplePosition);
        midi.swapWith (filtered);
    }
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    midiMap.process (midi);
    if (panicRequested.exchange (false)) { for (auto& s : synth) s.panic(); for (auto& s : sentNote) s.fill (-1); }

    double bpm = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto t = pos->getBpm()) bpm = *t;
    hostTempo = bpm > 0;

    // valori del blocco: base piu' morph (salvo durante la modifica dei punti d'arrivo)
    auto computePlain = [this]
    {
        float level[numMorphSources] = { juce::jmax (wheelMidi, wheelUi.load()), lastVelocity,
                                         slots[(size_t) index.at ("imp1")].raw->load() > .5f ? 1.f : 0.f,
                                         slots[(size_t) index.at ("imp2")].raw->load() > .5f ? 1.f : 0.f,
                                         slots[(size_t) index.at ("imp3")].raw->load() > .5f ? 1.f : 0.f };
        const bool editing = editSource.load() >= 0;
        for (size_t k = 0; k < slots.size(); ++k)
        {
            const auto& s = slots[k];
            float val = s.raw->load();
            if (! editing && s.morphable)
            {
                const float base = s.p->convertTo0to1 (val);
                float norm = base; bool any = false;
                for (int src = 0; src < numMorphSources; ++src)
                {
                    const float t = morph[k * numMorphSources + (size_t) src].load (std::memory_order_relaxed);
                    if (t >= 0 && level[src] > 0) { norm += level[src] * (t - base); any = true; }
                }
                if (any) val = s.p->convertFrom0to1 (juce::jlimit (0.f, 1.f, norm));
            }
            plain[k] = val;
        }
        for (int s = 0; s < numSlots; ++s) synth[s].setParams (readParams (s));
    };
    computePlain();
    const bool imp = g ("imp1") > .5f || g ("imp2") > .5f || g ("imp3") > .5f;
    for (int s = 0; s < numSlots; ++s)
    {
        synth[s].setHostTempo (bpm);
        synth[s].setChord (chordMask[(size_t) s].load());
        synth[s].impulse (imp);
    }

    if (scratch.getNumSamples() < n) scratch.setSize (2, n, false, false, true);   // solo se l'host supera il blocco annunciato
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    auto renderAll = [&] (int from, int len)
    {
        if (len <= 0) return;
        for (int s = 0; s < numSlots; ++s)
        {
            const bool sounding = synth[s].voiceOn() != std::array<bool, Synth::maxVoices> {};
            if (! b (s, "on") && ! sounding && ! b (s, "dlyon")) continue;
            auto* sl = scratch.getWritePointer (0); auto* sr = scratch.getWritePointer (1);
            synth[s].render (sl, sr, len);
            juce::FloatVectorOperations::add (L + from, sl, len);
            juce::FloatVectorOperations::add (R + from, sr, len);
        }
    };
    int done = 0;
    for (const auto meta : midi)
    {
        const int pos = juce::jlimit (0, n, meta.samplePosition);
        if (pos > done) { renderAll (done, pos - done); done = pos; }
        const auto m = meta.getMessage();
        const int ch = m.getChannel();
        if (m.isNoteOn())
        {
            lastVelocity = m.getVelocity() / 127.f;
            const int key = m.getNoteNumber();
            for (int s = 0; s < numSlots; ++s)
            {
                const int want = i (s, "chan");
                if (! b (s, "on") || (want != 0 && want != ch) || key < i (s, "lokey") || key > i (s, "hikey")) continue;
                const int note = key + 12 * (i (s, "oct") - 2);
                if (note < 0 || note > 127) continue;
                sentNote[(size_t) s][(size_t) key] = note;
                synth[s].noteOn (note, m.getVelocity());
            }
        }
        else if (m.isNoteOff())
        {
            const int key = m.getNoteNumber();
            for (int s = 0; s < numSlots; ++s)
                if (const int note = sentNote[(size_t) s][(size_t) key]; note >= 0) { synth[s].noteOff (note); sentNote[(size_t) s][(size_t) key] = -1; }
        }
        else if (m.isPitchWheel()) for (auto& s : synth) s.pitchBend ((m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isSustainPedalOn()) for (auto& s : synth) s.sustain (true);
        else if (m.isSustainPedalOff()) for (auto& s : synth) s.sustain (false);
        else if (m.isController() && m.getControllerNumber() == 1) { wheelMidi = m.getControllerValue() / 127.f; computePlain(); }
        else if (m.isAllSoundOff() || m.isAllNotesOff()) { for (auto& s : synth) s.panic(); for (auto& s : sentNote) s.fill (-1); }
    }
    renderAll (done, n - done);
    // somma degli slot: un po' piu' bassa quando suonano insieme, poi lo stesso limitatore morbido del motore
    {
        int on = 0; for (int sl = 0; sl < numSlots; ++sl) on += b (sl, "on") ? 1 : 0;
        const float g = on > 1 ? 1.f / std::sqrt ((float) on) * 1.25f : 1.f;
        for (int c = 0; c < 2; ++c)
        {
            auto* x = buffer.getWritePointer (c);
            for (int k = 0; k < n; ++k)
            {
                const float y = x[k] * g, a = std::abs (y);
                x[k] = a <= .9f ? y : std::copysign (.9f + .3f * std::tanh ((a - .9f) / .3f), y);
            }
        }
    }

    const int fs = focus.load();
    if (chordSetRequested.exchange (false)) chordMask[(size_t) fs] = synth[fs].captureChord();
    lfo1Shown = synth[fs].lfo1Value(); lfo2Shown = synth[fs].lfo2Value();
    tempoShown = (float) synth[fs].tempo();
    int mask = 0, act = 0;
    for (int s = 0; s < numSlots; ++s)
    {
        const auto on = synth[s].voiceOn();
        for (int k = 0; k < Synth::maxVoices; ++k)
            if (on[(size_t) k]) { act |= 1 << s; if (s == fs) mask |= 1 << k; }
    }
    voiceMask = mask; slotActivity = act;
}

// ============================================================================================ morph
void NorthPiedmontProcessor::clearAllMorphs() { for (size_t k = 0; k < slots.size() * numMorphSources; ++k) morph[k] = -1.f; }

void NorthPiedmontProcessor::clearMorphsOf (int slot)
{
    for (size_t k = 0; k < slots.size(); ++k)
        if (slots[k].slot == slot) for (int s = 0; s < numMorphSources; ++s) morph[k * numMorphSources + (size_t) s] = -1.f;
}

void NorthPiedmontProcessor::clearMorph (int source)
{
    if (source < 0 || source >= numMorphSources) return;
    for (size_t k = 0; k < slots.size(); ++k) if (slots[k].slot == focus.load()) morph[k * numMorphSources + (size_t) source] = -1.f;
}

bool NorthPiedmontProcessor::hasMorph (const juce::String& id) const
{
    auto it = index.find (id);
    if (it == index.end()) return false;
    for (int s = 0; s < numMorphSources; ++s) if (morph[(size_t) it->second * numMorphSources + (size_t) s].load() >= 0) return true;
    return false;
}

int NorthPiedmontProcessor::morphCount (int source) const
{
    int c = 0;
    for (size_t k = 0; k < slots.size(); ++k)
        if (slots[k].slot == focus.load() && morph[k * numMorphSources + (size_t) source].load() >= 0) ++c;
    return c;
}

void NorthPiedmontProcessor::beginMorphEdit (int source)
{
    if (editSource.load() >= 0) endMorphEdit();
    if (source < 0 || source >= numMorphSources) return;
    editBase.resize (slots.size());
    for (size_t k = 0; k < slots.size(); ++k) editBase[k] = slots[k].p->getValue();
    editSource = source;
    for (size_t k = 0; k < slots.size(); ++k)
    {
        const float t = morph[k * numMorphSources + (size_t) source].load();
        if (t >= 0 && slots[k].morphable) slots[k].p->setValueNotifyingHost (t);
    }
}

void NorthPiedmontProcessor::endMorphEdit()
{
    const int source = editSource.load();
    if (source < 0) return;
    for (size_t k = 0; k < slots.size(); ++k)
    {
        if (! slots[k].morphable) continue;
        const float now = slots[k].p->getValue();
        morph[k * numMorphSources + (size_t) source] = std::abs (now - editBase[k]) > 1e-4f ? now : -1.f;
        slots[k].p->setValueNotifyingHost (editBase[k]);
    }
    editSource = -1;
}

juce::ValueTree NorthPiedmontProcessor::morphTree (int onlySlot) const
{
    juce::ValueTree t ("MORPH");
    for (size_t k = 0; k < slots.size(); ++k)
    {
        if (onlySlot >= 0 && slots[k].slot != onlySlot) continue;
        for (int s = 0; s < numMorphSources; ++s)
        {
            const float v = morph[k * numMorphSources + (size_t) s].load();
            if (v < 0) continue;
            juce::ValueTree m ("T");
            m.setProperty ("src", s, nullptr);
            m.setProperty ("id", onlySlot >= 0 ? slots[k].base : slots[k].p->paramID, nullptr);
            m.setProperty ("v", v, nullptr);
            t.appendChild (m, nullptr);
        }
    }
    return t;
}

void NorthPiedmontProcessor::morphFromTree (const juce::ValueTree& t, int intoSlot)
{
    if (intoSlot < 0) clearAllMorphs(); else clearMorphsOf (intoSlot);
    for (auto m : t)
    {
        const juce::String id = intoSlot >= 0 ? pid (intoSlot, m.getProperty ("id").toString()) : m.getProperty ("id").toString();
        auto it = index.find (id);
        const int s = m.getProperty ("src", -1);
        if (it != index.end() && s >= 0 && s < numMorphSources)
            morph[(size_t) it->second * numMorphSources + (size_t) s] = juce::jlimit (0.f, 1.f, (float) m.getProperty ("v", 0.f));
    }
}

// ============================================================================================ mutatore
void NorthPiedmontProcessor::mutate (int style)
{
    if (editSource.load() >= 0) endMorphEdit();
    const int fs = focus.load();
    static const juce::StringArray keep { "vmode", "arpon", "dlyon", "chordmem", "gain", "bend", "arpsync", "l1sync", "l2sync", "dlysync",
                                          "arprange", "arpmode", "meimp", "osc2kbd", "l1key", "on", "chan", "lokey", "hikey", "oct" };
    const float spread = style == mutVary ? .06f : .2f;
    for (auto& s : slots)
    {
        if (s.slot != fs || keep.contains (s.base)) continue;
        const bool discrete = dynamic_cast<juce::AudioParameterChoice*> (s.p) || dynamic_cast<juce::AudioParameterBool*> (s.p);
        float v = s.p->getValue();
        if (style == mutRandom) v = random.nextFloat();
        else if (discrete) { if (style == mutMutate && random.nextFloat() < .15f) v = random.nextFloat(); }
        else v += (float) (random.nextFloat() * 2 - 1) * spread;
        s.p->setValueNotifyingHost (juce::jlimit (0.f, 1.f, v));
    }
    if (style == mutRandom)
    {
        auto clampPlain = [this, fs] (const char* id, float lo, float hi)
        {
            auto* p = slots[(size_t) index.at (pid (fs, id))].p;
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (lo, hi, p->convertFrom0to1 (p->getValue()))));
        };
        clampPlain ("cutoff", .3f, 1.f); clampPlain ("res", 0, .8f); clampPlain ("aa", 0, .55f); clampPlain ("as", .3f, 1.f);
        clampPlain ("ar", .2f, .7f); clampPlain ("fxamt", 0, .6f); clampPlain ("dlymix", 0, .4f); clampPlain ("dlyfb", 0, .7f);
        clampPlain ("oscmix", 0, .8f); clampPlain ("drive", 0, .5f); clampPlain ("l1amt", -.4f, .4f); clampPlain ("l2amt", -.4f, .4f);
        clampPlain ("osc2semi", -12, 24);
        if (random.nextFloat() < .5f) setParam (pid (fs, "fxtype"), 0);
    }
    names[(size_t) fs] = names[(size_t) fs].upToFirstOccurrenceOf (" *", false, false) + " *";
    slotsChanged();
}

// ============================================================================================ suoni
void NorthPiedmontProcessor::applyValues (int slot, const std::vector<std::pair<juce::String, float>>& values, bool resetFirst)
{
    static const juce::StringArray performance { "on", "chan", "lokey", "hikey" };
    if (resetFirst)
        for (auto& s : slots)
            if (s.slot == slot && ! performance.contains (s.base)) s.p->setValueNotifyingHost (s.p->getDefaultValue());
    for (auto& [id, val] : values) if (! isGlobalParam (id)) setParam (pid (slot, id), val);
}

void NorthPiedmontProcessor::applyPreset (int slot, const Preset& pr)
{
    if (editSource.load() >= 0) editSource = -1;
    std::vector<std::pair<juce::String, float>> v;
    for (auto& [id, val] : pr.values) if (juce::String (id) != "volume") v.emplace_back (id, val);
    applyValues (slot, v, true);
    clearMorphsOf (slot);
    for (auto& m : pr.morphs)
        if (auto it = index.find (pid (slot, m.id)); it != index.end())
            morph[(size_t) it->second * numMorphSources + (size_t) m.source] = slots[(size_t) it->second].p->convertTo0to1 (m.plain);
    names[(size_t) slot] = pr.name;
    chordMask[(size_t) slot] = 1;
}

void NorthPiedmontProcessor::applyImported (int slot, const ImportedSlot& is)
{
    std::vector<std::pair<juce::String, float>> v;
    for (auto& [id, val] : is.values) v.emplace_back (juce::String (id), val);
    applyValues (slot, v, true);
    clearMorphsOf (slot);
    chordMask[(size_t) slot] = 1;
}

void NorthPiedmontProcessor::setCurrentProgram (int k)
{
    if (k < 0 || k >= (int) presets.size()) return;
    current = k;
    bankIndex = 0; itemIndex = k;
    applyPreset (focus.load(), presets[(size_t) k]);
    slotsChanged();
}

const juce::String NorthPiedmontProcessor::getProgramName (int k)
{
    return k >= 0 && k < (int) presets.size() ? presets[(size_t) k].name : juce::String();
}

void NorthPiedmontProcessor::replaceAll (const juce::ValueTree& t)
{
    auto copy = t.createCopy();
    for (auto name : { "MORPH", "MIDIMAP" })
        if (auto c = copy.getChildWithName (name); c.isValid()) copy.removeChild (c, nullptr);
    params.replaceState (copy);
    for (auto& s : slots) s.p->setValueNotifyingHost (s.p->convertTo0to1 (s.raw->load()));
}

bool NorthPiedmontProcessor::savePreset (const juce::File& file)
{
    if (editSource.load() >= 0) endMorphEdit();
    const int fs = focus.load();
    juce::ValueTree t ("NP5PROGRAM");
    for (auto& s : slots)
        if (s.slot == fs)
        {
            juce::ValueTree p ("PARAM");
            p.setProperty ("id", s.base, nullptr); p.setProperty ("value", s.raw->load(), nullptr);
            t.appendChild (p, nullptr);
        }
    t.appendChild (morphTree (fs), nullptr);
    t.setProperty ("chord", juce::String::toHexString ((juce::int64) chordMask[(size_t) fs].load()), nullptr);
    auto xml = t.createXml();
    if (xml == nullptr) return false;
    names[(size_t) fs] = mbstudio::ui::upper (file.getFileNameWithoutExtension());
    slotsChanged();
    return xml->writeTo (file);
}

bool NorthPiedmontProcessor::savePerformance (const juce::File& file)
{
    if (editSource.load() >= 0) endMorphEdit();
    juce::ValueTree t ("NP5PERFORMANCE");
    t.appendChild (params.copyState(), nullptr);
    t.appendChild (morphTree (-1), nullptr);
    for (int s = 0; s < numSlots; ++s)
    {
        t.setProperty ("chord" + juce::String (s), juce::String::toHexString ((juce::int64) chordMask[(size_t) s].load()), nullptr);
        t.setProperty ("name" + juce::String (s), names[(size_t) s], nullptr);
    }
    auto xml = t.createXml();
    return xml != nullptr && xml->writeTo (file);
}

bool NorthPiedmontProcessor::loadFile (const juce::File& file)
{
    if (editSource.load() >= 0) endMorphEdit();
    const auto ext = file.getFileExtension().toLowerCase();
    const int fs = focus.load();
    const juce::String nice = mbstudio::ui::upper (file.getFileNameWithoutExtension());
    if (ext == ".nl4s" || ext == ".nl4p")
    {
        juce::MemoryBlock mb;
        if (! file.loadFileAsData (mb)) return false;
        const auto* d = static_cast<const uint8_t*> (mb.getData());
        if (ext == ".nl4s")
        {
            ImportedSlot is;
            if (! decodeNl4Program (d, mb.getSize(), is)) return false;
            applyImported (fs, is);
            names[(size_t) fs] = nice;
        }
        else
        {
            std::array<ImportedSlot, 4> ps;
            if (! decodeNl4Performance (d, mb.getSize(), ps)) return false;
            for (int s = 0; s < numSlots; ++s)
            {
                applyImported (s, ps[(size_t) s]);
                setParam (pid (s, "on"), ps[(size_t) s].on ? 1.f : 0.f);
                setParam (pid (s, "chan"), 0); setParam (pid (s, "lokey"), 0); setParam (pid (s, "hikey"), 127);
                names[(size_t) s] = nice + " " + slotName (s);
            }
        }
        slotsChanged();
        return true;
    }
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr) return false;
    auto t = juce::ValueTree::fromXml (*xml);
    if (t.hasType ("NP5PERFORMANCE"))
    {
        editSource = -1;
        if (auto st = t.getChildWithName (params.state.getType()); st.isValid()) replaceAll (st);
        morphFromTree (t.getChildWithName ("MORPH"), -1);
        for (int s = 0; s < numSlots; ++s)
        {
            chordMask[(size_t) s] = (uint64_t) t.getProperty ("chord" + juce::String (s), "1").toString().getHexValue64();
            names[(size_t) s] = t.getProperty ("name" + juce::String (s), "INIT").toString();
        }
        slotsChanged();
        return true;
    }
    // programma: NP5PROGRAM, oppure il formato della versione 0.1 (stato completo con id dello slot A)
    if (t.hasType ("NP5PROGRAM") || t.hasType (params.state.getType()))
    {
        std::vector<std::pair<juce::String, float>> v;
        for (auto p : t)
            if (p.hasType ("PARAM"))
            {
                const juce::String id = baseOf (p.getProperty ("id").toString());
                if (! isGlobalParam (id)) v.emplace_back (id, (float) p.getProperty ("value", 0.f));
            }
        applyValues (fs, v, true);
        morphFromTree (t.getChildWithName ("MORPH"), fs);
        chordMask[(size_t) fs] = (uint64_t) t.getProperty ("chord", "1").toString().getHexValue64();
        names[(size_t) fs] = nice;
        slotsChanged();
        return true;
    }
    return false;
}

// ============================================================================================ importazione di archivi
namespace
{
juce::String cleanName (juce::String n)
{
    n = n.replaceCharacters ("/\\:*?\"<>|", "---------").trim();
    while (n.contains ("  ")) n = n.replace ("  ", " ");
    return n.isEmpty() ? "SENZA NOME" : n;
}
}

NorthPiedmontProcessor::ImportResult NorthPiedmontProcessor::importArchive (const juce::File& file)
{
    ImportResult r;
    r.folder = importFolder().getChildFile (cleanName (file.getFileNameWithoutExtension()));
    r.folder.createDirectory();
    // scrive ogni suono come file NorthPiedmont5 (.np5 o .np5p) nella cartella Importati
    std::function<void (juce::InputStream&, int, juce::File)> walk = [&] (juce::InputStream& in, int depth, juce::File dest)
    {
        if (depth > 4) return;
        juce::ZipFile zip (in);
        for (int k = 0; k < zip.getNumEntries(); ++k)
        {
            const auto* e = zip.getEntry (k);
            if (e == nullptr || e->filename.contains ("__MACOSX") || e->filename.fromLastOccurrenceOf ("/", false, false).startsWith ("._")) continue;
            const auto name = e->filename.fromLastOccurrenceOf ("/", false, false);
            const auto ext = name.fromLastOccurrenceOf (".", true, false).toLowerCase();
            std::unique_ptr<juce::InputStream> s (zip.createStreamForEntry (k));
            if (s == nullptr) continue;
            juce::MemoryBlock mb; s->readIntoMemoryBlock (mb);
            if (ext == ".zip" || ext == ".nl4sbundle" || ext == ".nl4pbundle")
            {
                // ogni banco dentro l'archivio diventa un gruppo a se' nel menu
                juce::MemoryInputStream mi (mb, false);
                walk (mi, depth + 1, r.folder.getChildFile (cleanName (name.upToLastOccurrenceOf (".", false, false))));
                continue;
            }
            const auto* d = static_cast<const uint8_t*> (mb.getData());
            const juce::String title = cleanName (name.upToLastOccurrenceOf (".", false, false));
            if (ext == ".nl4s")
            {
                ImportedSlot is;
                if (! decodeNl4Program (d, mb.getSize(), is)) continue;
                juce::ValueTree t ("NP5PROGRAM");
                for (auto& [id, val] : is.values) { juce::ValueTree p ("PARAM"); p.setProperty ("id", juce::String (id), nullptr); p.setProperty ("value", val, nullptr); t.appendChild (p, nullptr); }
                auto dir = dest.getChildFile ("Programmi"); dir.createDirectory();
                if (auto x = t.createXml()) if (x->writeTo (dir.getChildFile (title + ".np5"))) ++r.programs;
            }
            else if (ext == ".nl4p")
            {
                std::array<ImportedSlot, 4> ps;
                if (! decodeNl4Performance (d, mb.getSize(), ps)) continue;
                // stato completo: valori di fabbrica dei parametri, poi i quattro slot
                juce::ValueTree st (params.state.getType());
                for (auto& sl : slots)
                {
                    float val = sl.p->convertFrom0to1 (sl.p->getDefaultValue());
                    if (isGlobalParam (sl.base)) val = sl.raw->load();
                    if (sl.slot >= 0)
                    {
                        const auto& is = ps[(size_t) sl.slot];
                        for (auto& [id, v] : is.values) if (sl.base == juce::String (id)) val = v;
                        if (sl.base == "on") val = is.on ? 1.f : 0.f;
                    }
                    juce::ValueTree p ("PARAM"); p.setProperty ("id", sl.p->paramID, nullptr); p.setProperty ("value", val, nullptr);
                    st.appendChild (p, nullptr);
                }
                juce::ValueTree t ("NP5PERFORMANCE");
                t.appendChild (st, nullptr);
                t.appendChild (juce::ValueTree ("MORPH"), nullptr);
                for (int s = 0; s < numSlots; ++s) t.setProperty ("name" + juce::String (s), mbstudio::ui::upper (title) + " " + slotName (s), nullptr);
                auto dir = dest.getChildFile ("Performance"); dir.createDirectory();
                if (auto x = t.createXml()) if (x->writeTo (dir.getChildFile (title + ".np5p"))) ++r.performances;
            }
        }
    };
    juce::FileInputStream in (file);
    if (! in.openedOk()) { r.error = "FILE NON LEGGIBILE"; return r; }
    walk (in, 0, r.folder);
    if (r.programs + r.performances == 0) { r.error = "NESSUN SUONO DEL NORD LEAD 4 TROVATO"; r.folder.deleteRecursively(); }
    return r;
}

// ============================================================================================ stato
void NorthPiedmontProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (editSource.load() >= 0) endMorphEdit();
    juce::XmlElement xml ("NORTHPIEDMONT5");
    xml.setAttribute ("version", 2);
    xml.addChildElement (params.copyState().createXml().release());
    xml.addChildElement (morphTree (-1).createXml().release());
    xml.addChildElement (midiMap.toValueTree().createXml().release());
    xml.setAttribute ("program", current);
    xml.setAttribute ("focus", focus.load());
    for (int s = 0; s < numSlots; ++s)
    {
        xml.setAttribute ("chord" + juce::String (s), juce::String::toHexString ((juce::int64) chordMask[(size_t) s].load()));
        xml.setAttribute ("name" + juce::String (s), names[(size_t) s]);
    }
    copyXmlToBinary (xml, dest);
}

void NorthPiedmontProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("NORTHPIEDMONT5")) return;
    editSource = -1;
    current = juce::jlimit (0, (int) presets.size() - 1, xml->getIntAttribute ("program", 0));
    focus = juce::jlimit (0, numSlots - 1, xml->getIntAttribute ("focus", 0));
    for (int s = 0; s < numSlots; ++s)
    {
        // versione 0.1: un solo nome e un solo accordo
        chordMask[(size_t) s] = (uint64_t) xml->getStringAttribute ("chord" + juce::String (s), s == 0 ? xml->getStringAttribute ("chord", "1") : "1").getHexValue64();
        names[(size_t) s] = xml->getStringAttribute ("name" + juce::String (s), s == 0 ? xml->getStringAttribute ("name", "INIT") : "INIT");
    }
    if (auto* mm = xml->getChildByName ("MIDIMAP")) midiMap.fromValueTree (juce::ValueTree::fromXml (*mm));
    if (auto* c = xml->getChildByName (params.state.getType())) replaceAll (juce::ValueTree::fromXml (*c));
    if (auto* m = xml->getChildByName ("MORPH")) morphFromTree (juce::ValueTree::fromXml (*m), -1);
    midiMap.retargetBanks (banksFor (focus.load()));
    slotsChanged();
}

juce::AudioProcessorEditor* NorthPiedmontProcessor::createEditor() { return new NorthPiedmontEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NorthPiedmontProcessor(); }
