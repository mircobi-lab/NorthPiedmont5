#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace np5
{
using APVTS = juce::AudioProcessorValueTreeState;
static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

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
    auto F = [&] (const char* id, const char* name, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.f, 1.f), def, ten)); };
    auto Bp = [&] (const char* id, const char* name, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (-1.f, 1.f), def, bip)); };
    auto B = [&] (const char* id, const char* name, bool def) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto C = [&] (const char* id, const char* name, StringArray items, int def) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    // VOCE
    C ("vmode", "Modo voce", { "POLY", "LEGATO", "MONO", "UNISON 1", "UNISON 2", "UNISON 3" }, d.voiceMode);
    F ("glide", "Glide", d.glide); F ("unidet", "Unison detune", d.uniDetune);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bend", 1 }, "Escursione bend", NormalisableRange<float> (1.f, 24.f, 1.f), d.bendRange, semis));
    B ("chordmem", "Memoria accordo", d.chordMem);
    // LFO 1
    C ("l1wave", "LFO 1 forma", { "TRIANGOLO", "QUADRA", "SEGA", "SEGA INV", "SEGA MORB", "INV MORB" }, d.lfo1Wave);
    F ("l1rate", "LFO 1 velocita'", d.lfo1Rate); F ("l1amt", "LFO 1 quantita'", d.lfo1Amt);
    C ("l1dest", "LFO 1 destinazione", { "FILTRO", "OSC MOD", "OSC MIX", "OSC 2", "AMP", "FX" }, d.lfo1Dest);
    B ("l1sync", "LFO 1 clock", d.lfo1Sync); B ("l1key", "LFO 1 riparte col tasto", d.lfo1KeySync);
    // ARPEGGIATORE
    B ("arpon", "Arpeggiatore", d.arpOn);
    C ("arpmode", "Arp direzione", { "SU", u8 ("GI\xc3\x99"), u8 ("SU/GI\xc3\x99"), "CASUALE", "POLY" }, d.arpMode);
    C ("arprange", "Arp ottave", { "1 OTTAVA", "2 OTTAVE", "3 OTTAVE", "4 OTTAVE" }, d.arpRange - 1);
    F ("arprate", "Arp velocita'", d.arpRate); B ("arpsync", "Arp clock", d.arpSync);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "arpgate", 1 }, "Arp durata nota", NormalisableRange<float> (.1f, .95f), d.arpGate, ten));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bpm", 1 }, "Clock BPM", NormalisableRange<float> (40.f, 240.f, 1.f), d.bpm,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " BPM"; })));
    // LFO 2
    C ("l2wave", "LFO 2 forma", { "QUADRA", "SEGA", "SEGA INV", "RUMORE", "CASUALE" }, d.lfo2Wave);
    F ("l2rate", "LFO 2 velocita'", d.lfo2Rate); F ("l2amt", "LFO 2 quantita'", d.lfo2Amt);
    C ("l2dest", "LFO 2 destinazione", { "FILTRO", "OSC MOD", "OSC 1+2", "OSC 2", "PAN", "PW" }, d.lfo2Dest);
    B ("l2sync", "LFO 2 clock", d.lfo2Sync);
    // MOD ENV
    F ("mea", "Mod env attacco", d.meA); F ("med", "Mod env decadimento", d.meD); Bp ("meamt", "Mod env quantita'", d.meAmt);
    C ("medest", "Mod env destinazione", { "OSC MIX", "OSC MOD", "OSC 1+2", "OSC 2", "FX", "LFO 2" }, d.meDest);
    B ("meimp", "Mod env da Impulse", d.meImpulse);
    // OSCILLATORI
    {
        StringArray w; for (int k = 0; k < numOsc1Waves; ++k) w.add (osc1WaveName (k));
        C ("osc1wave", "OSC 1 forma", w, d.osc1Wave);
    }
    C ("modtype", "OSC MOD tipo", { "FM 1", "FM 2", "FM 3", "SYNC MORB", "SYNC DURO" }, d.oscModType);
    F ("modamt", "OSC MOD quantita'", d.oscModAmt);
    C ("osc2wave", "OSC 2 forma", { "TRIANGOLO", "SEGA", "IMPULSO", "PWM", "RUMORE" }, d.osc2Wave);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "osc2semi", 1 }, "OSC 2 semitoni", NormalisableRange<float> (-24.f, 48.f, 1.f), d.osc2Semi, semis));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "osc2fine", 1 }, "OSC 2 fine", NormalisableRange<float> (-1.f, 1.f), d.osc2Fine, cents));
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
    // GENERALE
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tune", 1 }, "Accordatura", NormalisableRange<float> (-1.f, 1.f), 0.f, cents));
    F ("volume", "Volume", d.volume);
    // IMPULSE MORPH (tasti momentanei)
    B ("imp1", "Impulse morph 1", false); B ("imp2", "Impulse morph 2", false); B ("imp3", "Impulse morph 3", false);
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
    add ("ORGANO DEL SANTUARIO", { { "gain", .7f }, { "volume", .62f }, { "osc1wave", 31 }, { "oscmix", 0 }, { "cutoff", .8f }, { "aa", .05f }, { "ar", .3f }, { "ampvel", 0 },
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
}

using namespace np5;

NorthPiedmontProcessor::NorthPiedmontProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "NorthPiedmont5", createLayout())
{
    for (auto* par : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par))
        {
            Slot s; s.p = rp; s.raw = params.getRawParameterValue (rp->paramID);
            const auto& id = rp->paramID;
            s.morphable = ! (id.startsWith ("imp") || id == "volume" || id == "bpm" || id == "tune" || id == "bend");
            index[id] = (int) slots.size();
            slots.push_back (s);
        }
    plain.assign (slots.size(), 0.f);
    morph.reset (new std::atomic<float>[slots.size() * numMorphSources]);
    clearAllMorphs();
    presets = factoryPresets();
    synth.prepare (44100.0);          // costruisce le tavole subito, servono anche al pannello
    midiMap.setBanks ({ juce::StringArray { "cutoff", "res", "envamt", "drive", "l1rate", "l1amt", "modamt", "oscmix" },
                        juce::StringArray { "fa", "fd", "fs", "fr", "aa", "ad", "as", "ar" },
                        juce::StringArray { "glide", "l2rate", "l2amt", "meamt", "fxamt", "dlymix", "dlyfb", "volume" },
                        juce::StringArray { "osc2semi", "osc2fine", "pw", "mea", "med", "gain", "dlytime", "dlybright" } });
    midiMap.loadDefault();
    setCurrentProgram (1);
}

bool NorthPiedmontProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void NorthPiedmontProcessor::prepareToPlay (double sampleRate, int) { synth.prepare (sampleRate); synth.setChord (chordMask.load()); }

np5::Params NorthPiedmontProcessor::readParams()
{
    // valori di base, poi il morph (salvo quando si stanno modificando i punti d'arrivo)
    float level[numMorphSources] = { juce::jmax (wheelMidi, wheelUi.load()), lastVelocity, 0, 0, 0 };
    level[msImp1] = slots[(size_t) index.at ("imp1")].raw->load() > .5f ? 1.f : 0.f;
    level[msImp2] = slots[(size_t) index.at ("imp2")].raw->load() > .5f ? 1.f : 0.f;
    level[msImp3] = slots[(size_t) index.at ("imp3")].raw->load() > .5f ? 1.f : 0.f;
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
    Params s;
    s.voiceMode = i ("vmode"); s.glide = f ("glide"); s.uniDetune = f ("unidet"); s.bendRange = f ("bend"); s.chordMem = b ("chordmem");
    s.lfo1Wave = i ("l1wave"); s.lfo1Rate = f ("l1rate"); s.lfo1Amt = f ("l1amt"); s.lfo1Dest = i ("l1dest"); s.lfo1Sync = b ("l1sync"); s.lfo1KeySync = b ("l1key");
    s.arpOn = b ("arpon"); s.arpMode = i ("arpmode"); s.arpRange = i ("arprange") + 1; s.arpRate = f ("arprate"); s.arpSync = b ("arpsync");
    s.arpGate = f ("arpgate"); s.bpm = f ("bpm");
    s.lfo2Wave = i ("l2wave"); s.lfo2Rate = f ("l2rate"); s.lfo2Amt = f ("l2amt"); s.lfo2Dest = i ("l2dest"); s.lfo2Sync = b ("l2sync");
    s.meA = f ("mea"); s.meD = f ("med"); s.meAmt = f ("meamt"); s.meDest = i ("medest"); s.meImpulse = b ("meimp");
    s.osc1Wave = i ("osc1wave"); s.oscModType = i ("modtype"); s.oscModAmt = f ("modamt");
    s.osc2Wave = i ("osc2wave"); s.osc2Semi = f ("osc2semi"); s.osc2Fine = f ("osc2fine"); s.osc2KbdOff = b ("osc2kbd");
    s.pw = f ("pw"); s.oscMix = f ("oscmix");
    s.filterType = i ("ftype"); s.cutoff = f ("cutoff"); s.res = f ("res"); s.envAmt = f ("envamt"); s.drive = f ("drive"); s.velEnv = f ("velenv");
    s.kbdTrack = i ("kbd"); s.fA = f ("fa"); s.fD = f ("fd"); s.fS = f ("fs"); s.fR = f ("fr");
    s.aA = f ("aa"); s.aD = f ("ad"); s.aS = f ("as"); s.aR = f ("ar"); s.ampVel = f ("ampvel"); s.gain = f ("gain");
    s.fxType = i ("fxtype"); s.fxAmt = f ("fxamt");
    s.dlyType = i ("dlytype"); s.dlyOn = b ("dlyon"); s.dlySync = b ("dlysync"); s.pingPong = b ("pingpong");
    s.dlyTime = f ("dlytime"); s.dlyFb = f ("dlyfb"); s.dlyBright = f ("dlybright"); s.dlyMix = f ("dlymix");
    s.tune = f ("tune"); s.volume = f ("volume");
    return s;
}

void NorthPiedmontProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    midiMap.process (midi);
    if (panicRequested.exchange (false)) synth.panic();

    double bpm = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto t = pos->getBpm()) bpm = *t;
    synth.setHostTempo (bpm);
    hostTempo = bpm > 0;
    synth.setChord (chordMask.load());
    synth.setParams (readParams());
    synth.impulse (b ("imp1") || b ("imp2") || b ("imp3"));

    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    int done = 0;
    for (const auto meta : midi)
    {
        const int pos = juce::jlimit (0, n, meta.samplePosition);
        if (pos > done) { synth.render (L + done, R + done, pos - done); done = pos; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) { lastVelocity = m.getVelocity() / 127.f; synth.noteOn (m.getNoteNumber(), m.getVelocity()); }
        else if (m.isNoteOff()) synth.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) synth.pitchBend ((m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isSustainPedalOn()) synth.sustain (true);
        else if (m.isSustainPedalOff()) synth.sustain (false);
        else if (m.isController() && m.getControllerNumber() == 1) { wheelMidi = m.getControllerValue() / 127.f; synth.setParams (readParams()); }
        else if (m.isAllSoundOff() || m.isAllNotesOff()) synth.panic();
    }
    if (done < n) synth.render (L + done, R + done, n - done);
    if (chordSetRequested.exchange (false)) chordMask = synth.captureChord();
    lfo1Shown = synth.lfo1Value(); lfo2Shown = synth.lfo2Value();
    tempoShown = (float) synth.tempo();
    int mask = 0;
    const auto on = synth.voiceOn();
    for (int k = 0; k < Synth::maxVoices; ++k) if (on[(size_t) k]) mask |= 1 << k;
    voiceMask = mask;
}

// ---------------------------------------------------------------------------------- morph
void NorthPiedmontProcessor::clearAllMorphs()
{
    for (size_t k = 0; k < slots.size() * numMorphSources; ++k) morph[k] = -1.f;
}

void NorthPiedmontProcessor::clearMorph (int source)
{
    if (source < 0 || source >= numMorphSources) return;
    for (size_t k = 0; k < slots.size(); ++k) morph[k * numMorphSources + (size_t) source] = -1.f;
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
    for (size_t k = 0; k < slots.size(); ++k) if (morph[k * numMorphSources + (size_t) source].load() >= 0) ++c;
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

juce::ValueTree NorthPiedmontProcessor::morphTree() const
{
    juce::ValueTree t ("MORPH");
    for (size_t k = 0; k < slots.size(); ++k)
        for (int s = 0; s < numMorphSources; ++s)
        {
            const float v = morph[k * numMorphSources + (size_t) s].load();
            if (v >= 0)
            {
                juce::ValueTree m ("T");
                m.setProperty ("src", s, nullptr); m.setProperty ("id", slots[k].p->paramID, nullptr); m.setProperty ("v", v, nullptr);
                t.appendChild (m, nullptr);
            }
        }
    return t;
}

void NorthPiedmontProcessor::morphFromTree (const juce::ValueTree& t)
{
    clearAllMorphs();
    for (auto m : t)
    {
        auto it = index.find (m.getProperty ("id").toString());
        const int s = m.getProperty ("src", -1);
        if (it != index.end() && s >= 0 && s < numMorphSources)
            morph[(size_t) it->second * numMorphSources + (size_t) s] = juce::jlimit (0.f, 1.f, (float) m.getProperty ("v", 0.f));
    }
}

// ---------------------------------------------------------------------------------- mutatore
void NorthPiedmontProcessor::mutate (int style)
{
    if (editSource.load() >= 0) endMorphEdit();
    static const juce::StringArray keep { "vmode", "arpon", "dlyon", "chordmem", "gain", "volume", "bpm", "tune", "bend", "imp1", "imp2", "imp3",
                                          "arpsync", "l1sync", "l2sync", "dlysync", "arprange", "arpmode", "meimp", "osc2kbd", "l1key" };
    const float spread = style == mutVary ? .06f : .2f;
    for (auto& s : slots)
    {
        if (keep.contains (s.p->paramID)) continue;
        const bool discrete = dynamic_cast<juce::AudioParameterChoice*> (s.p) || dynamic_cast<juce::AudioParameterBool*> (s.p);
        float v = s.p->getValue();
        if (style == mutRandom) v = random.nextFloat();
        else if (discrete) { if (style == mutMutate && random.nextFloat() < .15f) v = random.nextFloat(); }
        else v += (float) (random.nextFloat() * 2 - 1) * spread;
        s.p->setValueNotifyingHost (juce::jlimit (0.f, 1.f, v));
    }
    if (style == mutRandom)
    {
        // limiti perche' il risultato resti suonabile
        auto clampPlain = [this] (const char* id, float lo, float hi)
        { auto* p = slots[(size_t) index.at (id)].p; p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (lo, hi, p->convertFrom0to1 (p->getValue())))); };
        clampPlain ("cutoff", .3f, 1.f); clampPlain ("res", 0, .8f); clampPlain ("aa", 0, .55f); clampPlain ("as", .3f, 1.f);
        clampPlain ("ar", .2f, .7f); clampPlain ("fxamt", 0, .6f); clampPlain ("dlymix", 0, .4f); clampPlain ("dlyfb", 0, .7f);
        clampPlain ("oscmix", 0, .8f); clampPlain ("drive", 0, .5f); clampPlain ("l1amt", 0, .4f); clampPlain ("l2amt", 0, .4f);
        clampPlain ("osc2semi", -12, 24);
        if (auto* p = slots[(size_t) index.at ("fxtype")].p; random.nextFloat() < .5f) p->setValueNotifyingHost (0.f);
    }
    currentName = mbstudio::ui::upper (currentName.upToFirstOccurrenceOf (" *", false, false)) + " *";
}

// ---------------------------------------------------------------------------------- suoni
void NorthPiedmontProcessor::applyPreset (const Preset& pr)
{
    if (editSource.load() >= 0) { editSource = -1; }
    for (auto& s : slots) s.p->setValueNotifyingHost (s.p->getDefaultValue());
    for (auto& [id, val] : pr.values)
        if (auto it = index.find (id); it != index.end()) slots[(size_t) it->second].p->setValueNotifyingHost (slots[(size_t) it->second].p->convertTo0to1 (val));
    clearAllMorphs();
    for (auto& m : pr.morphs)
        if (auto it = index.find (m.id); it != index.end())
            morph[(size_t) it->second * numMorphSources + (size_t) m.source] = slots[(size_t) it->second].p->convertTo0to1 (m.plain);
}

void NorthPiedmontProcessor::setCurrentProgram (int index_)
{
    if (index_ < 0 || index_ >= (int) presets.size()) return;
    current = index_;
    applyPreset (presets[(size_t) index_]);
    currentName = presets[(size_t) index_].name;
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
    auto state = params.copyState();
    state.appendChild (morphTree(), nullptr);
    state.setProperty ("chord", juce::String::toHexString ((juce::int64) chordMask.load()), nullptr);
    auto xml = state.createXml();
    if (xml == nullptr) return false;
    currentName = mbstudio::ui::upper (file.getFileNameWithoutExtension());
    return xml->writeTo (file);
}

bool NorthPiedmontProcessor::loadPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (params.state.getType())) return false;
    editSource = -1;
    auto t = juce::ValueTree::fromXml (*xml);
    morphFromTree (t.getChildWithName ("MORPH"));
    if (t.hasProperty ("chord")) chordMask = (uint64_t) t.getProperty ("chord").toString().getHexValue64();
    replaceAll (t);
    currentName = mbstudio::ui::upper (file.getFileNameWithoutExtension());
    return true;
}

void NorthPiedmontProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (editSource.load() >= 0) endMorphEdit();
    juce::XmlElement xml ("NORTHPIEDMONT5");
    auto st = params.copyState();
    xml.addChildElement (st.createXml().release());
    xml.addChildElement (morphTree().createXml().release());
    xml.addChildElement (midiMap.toValueTree().createXml().release());
    xml.setAttribute ("program", current);
    xml.setAttribute ("name", currentName);
    xml.setAttribute ("chord", juce::String::toHexString ((juce::int64) chordMask.load()));
    copyXmlToBinary (xml, dest);
}

void NorthPiedmontProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("NORTHPIEDMONT5")) return;
    editSource = -1;
    current = juce::jlimit (0, (int) presets.size() - 1, xml->getIntAttribute ("program", 0));
    currentName = xml->getStringAttribute ("name", "INIT");
    chordMask = (uint64_t) xml->getStringAttribute ("chord", "1").getHexValue64();
    if (auto* m = xml->getChildByName ("MORPH")) morphFromTree (juce::ValueTree::fromXml (*m));
    if (auto* mm = xml->getChildByName ("MIDIMAP")) midiMap.fromValueTree (juce::ValueTree::fromXml (*mm));
    if (auto* c = xml->getChildByName (params.state.getType())) replaceAll (juce::ValueTree::fromXml (*c));
}

juce::AudioProcessorEditor* NorthPiedmontProcessor::createEditor() { return new NorthPiedmontEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NorthPiedmontProcessor(); }
