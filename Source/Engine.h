// MBStudio91 NorthPiedmont5 - motore del sintetizzatore, senza JUCE.
// Schema ispirato al pannello del Nord Lead 4 (2013): due oscillatori per voce, OSC 1 con forme classiche
// e tavole d'onda, modulazione OSC 2 -> OSC 1 (tre FM, sync morbido e duro), filtro a sette modi con drive,
// tre inviluppi, due LFO, arpeggiatore, memoria d'accordo, modi di voce con unison, FX e delay/riverbero.
// Tutto il codice e le tavole sono scritti da zero: nessun campione, programma o codice Clavia.
#pragma once
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <random>
#include <vector>

namespace np5
{
// ---- elenchi (l'ordine deve restare uguale a quello dei parametri) --------------------------------
enum VoiceMode { vmPoly = 0, vmLegato, vmMono, vmUni1, vmUni2, vmUni3 };
enum OscMod { omFm1 = 0, omFm2, omFm3, omSoftSync, omHardSync };
enum Osc2Wave { o2Tri = 0, o2Saw, o2Pulse, o2Pwm, o2Noise, o2Sine, o2Pulse25, o2Pulse10 };
enum FilterType { ftLp12 = 0, ftLp24, ftLp48, ftLadderM, ftLadderTb, ftBp, ftHp };
enum Lfo1Wave { l1Tri = 0, l1Square, l1Saw, l1SawInv, l1SawSoft, l1SawInvSoft };
enum Lfo1Dest { l1dFilter = 0, l1dOscMod, l1dOscMix, l1dOsc2, l1dAmp, l1dFx, l1dPw };
enum Lfo2Wave { l2Square = 0, l2Saw, l2SawInv, l2Noise, l2Random, l2Tri };
enum Lfo2Dest { l2dFilter = 0, l2dOscMod, l2dOsc12, l2dOsc2, l2dPan, l2dPw, l2dOsc1, l2dFx };
enum ModEnvDest { medOscMix = 0, medOscMod, medOsc12, medOsc2, medFx, medLfo2, medOsc1 };
enum ArpMode { amUp = 0, amDown, amUpDown, amRandom, amPoly };
enum FxType { fxOff = 0, fxCrush, fxDrive, fxTalk1, fxTalk2, fxComp, fxComb };
enum DelayType { dtDelay = 0, dtRoom, dtStage, dtHall };

constexpr int numOsc1Waves = 39;            // 7 classiche + 32 tavole (8 famiglie x 4)
const char* osc1WaveName (int index);       // "SEGA", "ANALOGICA 1"...
int osc1Family (int index);                 // 0 classiche, 1 analogiche ... 8 pianoforti
const char* osc1FamilyName (int family);
constexpr int numDivisions = 13;
const char* divisionName (int index);       // "1/16"...
double divisionBeats (int index);

struct Params
{
    // VOCE
    int voiceMode = vmPoly; float glide = 0, uniDetune = .5f, bendRange = 2; bool chordMem = false;
    // LFO 1 e arpeggiatore
    // quantita' degli LFO: -1..1
    int lfo1Wave = l1Tri; float lfo1Rate = .55f, lfo1Amt = 0; int lfo1Dest = l1dFilter; bool lfo1Sync = false, lfo1KeySync = false;
    bool arpOn = false; int arpMode = amUp, arpRange = 1; float arpRate = .5f; bool arpSync = true; float arpGate = .5f;
    float bpm = 120;                         // clock interno, se l'host non manda il tempo
    // LFO 2
    int lfo2Wave = l2Square; float lfo2Rate = .4f, lfo2Amt = 0; int lfo2Dest = l2dFilter; bool lfo2Sync = false;
    // MOD ENV (attacco, decadimento/rilascio, quantita' bipolare)
    float meA = 0, meD = .35f, meAmt = 0; int meDest = medOscMod; bool meImpulse = false;
    // OSCILLATORI
    int osc1Wave = 2; int oscModType = omFm1; float oscModAmt = 0;
    int osc2Wave = o2Saw; float osc2Semi = 0, osc2Fine = 0; bool osc2KbdOff = false;
    float pw = .5f, oscMix = 0;              // mix 0 = solo OSC 1, 1 = solo OSC 2
    // FILTRO
    int filterType = ftLp24; float cutoff = .75f, res = 0, envAmt = 0, drive = 0, velEnv = 0; int kbdTrack = 2;   // 0 off, 1 1/3, 2 2/3, 3 1/1
    float fA = 0, fD = .4f, fS = .4f, fR = .25f;
    // AMPLIFICATORE
    float aA = 0, aD = .4f, aS = 1, aR = .45f, ampVel = .3f, gain = .8f;
    // EFFETTI
    int fxType = fxOff; float fxAmt = .5f;
    int dlyType = dtDelay; bool dlyOn = false, dlySync = false, pingPong = false; float dlyTime = .45f, dlyFb = .35f, dlyBright = .6f, dlyMix = .25f;
    float tune = 0, volume = .8f;
};

// ---- tavole d'onda a banda limitata, una per ottava -----------------------------------------------
class Wavetables
{
public:
    static constexpr int size = 2048, levels = 10;
    enum Table { tSine = 0, tTri, tSaw, tSquare, tPulse25, tPulse10, firstHarmonic };
    void build();
    bool built() const { return ! data.empty(); }
    int count() const { return numTables; }
    static int levelFor (double freq, double sampleRate);
    float read (int table, int level, double phase) const
    {
        const float* t = data.data() + ((size_t) table * levels + (size_t) level) * (size + 1);
        const double p = (phase - std::floor (phase)) * size;
        const int i = (int) p; const float fr = (float) (p - i);
        return t[i] + fr * (t[i + 1] - t[i]);
    }
private:
    void store (int table, const std::vector<std::complex<double>>& spectrum);   // spettro per armonica (1..)
    int numTables = 0;
    std::vector<float> data;
};

// ---- effetti globali ------------------------------------------------------------------------------
class Effects
{
public:
    void prepare (double sampleRate);
    void clear();
    // amount gia' comprensivo di modulazioni (0..1)
    void process (float* L, float* R, int n, int type, float amount, const Params&, double bpm);
private:
    double sr = 48000;
    // crush
    float crushHoldL = 0, crushHoldR = 0, crushCount = 0;
    // talk: tre passa banda per canale
    struct Bp { float s1 = 0, s2 = 0; float run (float x, float g, float k) { const float hp = (x - (k + g) * s1 - s2) / (1 + g * (g + k)); const float bp = g * hp + s1; s1 = g * hp + bp; const float lp = g * bp + s2; s2 = g * bp + lp; return bp; } };
    std::array<Bp, 6> talk;
    // compressore
    float compEnv = 0;
    // comb
    std::vector<float> combL, combR; int combPos = 0;
    // drive: tono
    float driveLpL = 0, driveLpR = 0;
    // delay
    std::vector<float> dL, dR; int dPos = 0; float dLpL = 0, dLpR = 0, dTimeSm = -1;
    // riverbero: rete di 8 linee con matrice di Householder
    std::array<std::vector<float>, 8> rv; std::array<int, 8> rvPos {}, rvLen {}; std::array<float, 8> rvLp {};
    std::array<std::vector<float>, 4> ap; std::array<int, 4> apPos {}, apLen {};
    int lastRvType = -1;
    void setupReverb (int type);
    void delayBlock (float* L, float* R, int n, const Params&, double bpm);
    void reverbBlock (float* L, float* R, int n, const Params&);
};

struct Mods;

// ---- sintetizzatore -------------------------------------------------------------------------------
class Synth
{
public:
    static constexpr int maxVoices = 20;
    void prepare (double sampleRate);
    void setParams (const Params& p) { prm = p; }
    void setHostTempo (double bpmOrZero) { hostBpm = bpmOrZero; }
    void setChord (uint64_t intervalMask) { chordMask = intervalMask ? intervalMask : 1; }
    uint64_t captureChord();                 // accordo dalle note tenute (bit 0 = nota piu' bassa)
    void noteOn (int note, int velocity);
    void noteOff (int note);
    void sustain (bool down);
    void pitchBend (float v) { bend = v; }
    void impulse (bool anyPressed);          // fronte di salita: riparte il MOD ENV se richiesto
    void panic();
    void render (float* left, float* right, int n);
    std::array<bool, maxVoices> voiceOn() const;
    float lfo1Value() const { return lfo1Out; }
    float lfo2Value() const { return lfo2Out; }
    double tempo() const { return hostBpm > 0 ? hostBpm : prm.bpm; }
    const Wavetables& tables() const { return wt; }

private:
    struct Env
    {
        float value = 0; int stage = 0;      // 0 fermo, 1 attacco, 2 decadimento/sostegno, 3 rilascio
        float tick (float a, float d, float s, float r, double sr);
    };
    struct Svf
    {
        float s1 = 0, s2 = 0;
        void reset() { s1 = s2 = 0; }
        // ritorna lp, bp, hp
        inline void run (float x, float g, float k, float& lp, float& bp, float& hp)
        {
            hp = (x - (k + g) * s1 - s2) / (1 + g * (g + k));
            bp = g * hp + s1; s1 = g * hp + bp;
            lp = g * bp + s2; s2 = g * bp + lp;
        }
    };
    struct Voice
    {
        int note = -1; bool gate = false; float vel = 1; uint32_t age = 0;
        float pitch = 60, target = 60;       // semitoni, per il glide
        float detune = 0, pan = 0, level = 1; // unison
        double ph1 = 0, ph2 = 0;
        float out2 = 0;                      // ultima uscita di OSC 2 (per la FM)
        float prev1 = 0, prev2 = 0;          // un campione di ritardo per la correzione polyBLEP del sync
        float pwSm = .5f, noiseLp = 0;
        Env fenv, aenv; float me = 0; int meStage = 0;
        Svf noiseF; std::array<Svf, 4> svf; std::array<float, 4> lad {};
        float driftPhase = 0;
    };
    Voice* freeVoice();
    void startVoice (Voice&, int note, float vel, bool retrigger, float detune, float pan);
    void playNote (int note, int vel);       // dopo l'arpeggiatore e la memoria d'accordo
    void stopNote (int note);
    void allocate (int note, int vel);
    void releaseVoicesOf (int note);
    float renderVoice (Voice&, const Mods&);
    float osc1 (Voice&, double phase, int level, float pw) const;
    float filter (Voice&, float x, float cutoffSemis, float res);
    void arpTick (int n);
    void lfoTick (int n);

    Params prm;
    Wavetables wt;
    Effects fx;
    double sr = 48000, hostBpm = 0;
    std::array<Voice, maxVoices> v;
    uint32_t counter = 0;
    float bend = 0; bool sustainDown = false, impulseDown = false;
    std::vector<int> held, sustained;        // note fisiche tenute (ordine d'arrivo)
    std::vector<int> playing;                // note suonate dalle voci (dopo arp/accordo)
    uint64_t chordMask = 1;
    float lastVel = .8f;
    float lastNote = 60;                     // per il glide polifonico
    // LFO globali
    double lfo1Phase = 0, lfo2Phase = 0; float lfo1Out = 0, lfo2Out = 0, lfo2Hold = 0, lfo2NoiseLp = 0, lfo2Target = 0;
    // arpeggiatore
    double arpPhase = 0; int arpIndex = -1, arpDir = 1; std::vector<int> arpNotes; bool arpGateOn = false; int arpVel = 100;
    // filtro di uscita per la continua
    float dcL = 0, dcR = 0, dcInL = 0, dcInR = 0;
    std::vector<float> fxBufL, fxBufR;
    std::minstd_rand rng { 11 };
    std::uniform_real_distribution<float> uni { -1.f, 1.f };
};
}
