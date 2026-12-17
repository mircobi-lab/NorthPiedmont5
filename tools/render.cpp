// NorthPiedmont5 - prova del motore senza JUCE: scrive WAV e controlla livelli, valori non validi e tempo di calcolo.
#include "Engine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using namespace np5;
static const int SR = 48000;

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const uint32_t n = (uint32_t) L.size();
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + n * 4); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 (SR); u32 (SR * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (n * 4);
    for (uint32_t i = 0; i < n; ++i) for (float x : { L[i], R[i] }) u16 ((uint16_t) (int16_t) std::lround (std::fmax (-1.f, std::fmin (1.f, x)) * 32767.f));
    std::fclose (f);
}

struct Ev { double t; int note; bool on; };
static int failures = 0;
static void play (const char* name, Params p, std::vector<Ev> ev, double len, const std::string& dir)
{
    Synth s; s.prepare (SR); s.setParams (p);
    std::vector<float> L ((size_t) (len * SR)), R (L.size());
    size_t e = 0; float pk = 0; bool bad = false;
    std::sort (ev.begin(), ev.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < L.size(); i += 64)
    {
        const double t = (double) i / SR;
        while (e < ev.size() && ev[e].t <= t) { if (ev[e].on) s.noteOn (ev[e].note, 100); else s.noteOff (ev[e].note); ++e; }
        s.render (&L[i], &R[i], (int) std::min<size_t> (64, L.size() - i));
    }
    const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / len * 100.0;
    double rms = 0;
    for (size_t i = 0; i < L.size(); ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) bad = true; pk = std::fmax (pk, std::fmax (std::fabs (L[i]), std::fabs (R[i]))); rms += L[i] * L[i]; }
    const double db = 10 * std::log10 (rms / L.size() + 1e-12);
    const bool silent = db < -60, loud = pk > 1.5f;
    if (bad || silent || loud) ++failures;
    std::printf ("%-18s picco %.2f  rms %6.1f dB  cpu %5.1f%% %s%s%s\n", name, pk, db, cpu, bad ? "NAN! " : "", silent ? "MUTO! " : "", loud ? "TROPPO FORTE!" : "");
    writeWav (dir + "/" + name + ".wav", L, R);
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    std::vector<Ev> chords, lead, big;
    const int prog[4][4] = { { 57, 60, 64, 69 }, { 53, 57, 60, 65 }, { 55, 59, 62, 67 }, { 52, 55, 59, 64 } };
    for (int c = 0; c < 4; ++c) for (int k = 0; k < 4; ++k) { chords.push_back ({ c * 1.0, prog[c][k], true }); chords.push_back ({ c * 1.0 + .9, prog[c][k], false }); }
    const int mel[8] = { 69, 72, 76, 74, 72, 69, 67, 69 };
    for (int i = 0; i < 8; ++i) { lead.push_back ({ i * .4, mel[i], true }); lead.push_back ({ i * .4 + .38, mel[i], false }); }
    for (int k = 0; k < 20; ++k) { big.push_back ({ 0, 36 + k * 3, true }); big.push_back ({ 2.5, 36 + k * 3, false }); }

    Params p;
    p.osc1Wave = 2; p.osc2Wave = o2Saw; p.oscMix = .5f; p.osc2Fine = .08f; p.cutoff = .45f; p.envAmt = .6f; p.fD = .5f; p.aR = .35f;
    play ("01_sega_lp24", p, chords, 4.5, dir);
    for (int ft = 0; ft < 7; ++ft)
    {
        Params q = p; q.filterType = ft; q.res = .85f; q.cutoff = .35f; q.envAmt = .7f;
        const char* nm[7] = { "02_lp12", "03_lp24", "04_lp48", "05_ladder_m", "06_ladder_tb", "07_bp", "08_hp" };
        play (nm[ft], q, lead, 3.4, dir);
    }
    Params q = p; q.oscModType = omHardSync; q.oscModAmt = .35f; q.meDest = medOscMod; q.meAmt = .5f; q.meD = .45f; q.oscMix = 0; q.voiceMode = vmLegato; q.glide = .25f;
    play ("09_hard_sync", q, lead, 3.4, dir);
    q.oscModType = omSoftSync; play ("10_soft_sync", q, lead, 3.4, dir);
    for (int m = 0; m < 3; ++m)
    {
        Params r = p; r.oscModType = m; r.oscModAmt = .4f; r.osc2Wave = o2Tri; r.osc2Semi = 12 + 7 * m; r.oscMix = 0; r.osc1Wave = 0; r.cutoff = .9f; r.aD = .6f; r.aS = .2f;
        const char* nm[3] = { "11_fm1", "12_fm2", "13_fm3" };
        play (nm[m], r, chords, 4.5, dir);
    }
    for (int w = 0; w < numOsc1Waves; w += 4)
    {
        Params r = p; r.osc1Wave = w; r.oscMix = 0; r.cutoff = .9f; r.envAmt = 0;
        char nm[64]; std::snprintf (nm, sizeof nm, "20_osc1_%02d", w);
        play (nm, r, lead, 3.4, dir);
    }
    Params r = p; r.osc1Wave = 28; r.oscMix = 0; r.cutoff = .9f; r.envAmt = 0; play ("21_formante", r, lead, 3.4, dir);
    r = p; r.osc2Wave = o2Noise; r.oscMix = 1; r.osc2Semi = 24; r.osc2Fine = .6f; play ("22_rumore", r, chords, 4.5, dir);
    r = p; r.voiceMode = vmUni3; r.uniDetune = .7f; play ("23_unison3", r, chords, 4.5, dir);
    r = p; r.arpOn = true; r.arpRange = 2; r.arpMode = amUpDown; r.arpRate = 10.f / 12; play ("24_arp", r, chords, 4.5, dir);
    r = p; r.chordMem = true; play ("25_accordo", r, lead, 3.4, dir);
    const char* fxn[7] = { "", "26_crush", "27_drive", "28_talk1", "29_talk2", "30_comp", "31_comb" };
    for (int f = 1; f < 7; ++f) { r = p; r.fxType = f; r.fxAmt = .6f; r.lfo1Dest = l1dFx; r.lfo1Amt = .5f; play (fxn[f], r, chords, 4.5, dir); }
    r = p; r.dlyOn = true; r.dlyMix = .4f; r.dlyFb = .5f; r.pingPong = true; play ("32_delay", r, lead, 4.0, dir);
    for (int t = 1; t < 4; ++t) { Params u = p; u.dlyOn = true; u.dlyType = t; u.dlyMix = .45f; u.dlyFb = .6f; const char* nm[4] = { "", "33_room", "34_stage", "35_hall" }; play (nm[t], u, chords, 6, dir); }
    r = p; r.lfo2Dest = l2dPw; r.lfo2Amt = .7f; r.osc1Wave = 6; r.oscMix = 0; play ("36_pwm", r, chords, 4.5, dir);
    r = p; r.filterType = ftLadderM; r.res = 1; r.drive = 1; r.envAmt = 1; r.cutoff = .1f; play ("37_estremo", r, big, 3.5, dir);
    r = p; r.osc1Wave = 20; r.oscModType = omFm2; r.oscModAmt = 1; r.voiceMode = vmUni3; play ("38_20voci_pesante", r, big, 3.5, dir);
    std::printf ("%s\n", failures ? "PROBLEMI" : "TUTTO A POSTO");
    return failures ? 1 : 0;
}
