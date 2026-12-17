// MBStudio91 NorthPiedmont5 - motore. Vedi Engine.h.
#include "Engine.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace np5
{
namespace
{
constexpr double twoPi = 6.283185307179586;
inline float clamp01 (float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float mtof (float note) { return 440.f * std::exp2 ((note - 69.f) / 12.f); }
// tempi dei controlli da 0 a 1: da 0,5 ms a 20 s
inline float envTime (float x) { return 0.0005f * std::pow (40000.f, clamp01 (x)); }
inline float fastTanh (float x) { x = clampf (x, -3.f, 3.f); const float x2 = x * x; return x * (27.f + x2) / (27.f + 9.f * x2); }

const char* const osc1Names[numOsc1Waves] = {
    "SINUSOIDE", "TRIANGOLO", "SEGA", "IMPULSO 50", "IMPULSO 25", "IMPULSO 10", "PWM",
    "ANALOGICA 1", "ANALOGICA 2", "ANALOGICA 3", "ANALOGICA 4",
    "CAMPANA 1", "CAMPANA 2", "CAMPANA 3", "CAMPANA 4",
    "CLASSICA 1", "CLASSICA 2", "CLASSICA 3", "CLASSICA 4",
    "DIGITALE 1", "DIGITALE 2", "DIGITALE 3", "DIGITALE 4",
    "ELETTRICA 1", "ELETTRICA 2", "ELETTRICA 3", "ELETTRICA 4",
    "FORMANTE A", "FORMANTE E", "FORMANTE I", "FORMANTE O",
    "ORGANO 1", "ORGANO 2", "ORGANO 3", "ORGANO 4",
    "PIANO 1", "PIANO 2", "PIANO 3", "PIANO 4" };
const char* const familyNames[9] = { "CLASSICHE", "ANALOGICHE", "CAMPANE", "CLASSICHE MIX", "DIGITALI", "ELETTRICHE", "FORMANTI", "ORGANI", "PIANOFORTI" };
const char* const divNames[numDivisions] = { "4/1", "2/1", "1/1", "1/2", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
const double divBeats[numDivisions] = { 16, 8, 4, 2, 1.5, 1, 2.0 / 3.0, .75, .5, 1.0 / 3.0, .25, 1.0 / 6.0, .125 };

// formanti (Hz) delle quattro vocali, prima e seconda, con il peso della seconda
const float formants[4][3] = { { 730, 1090, .5f }, { 530, 1840, .4f }, { 270, 2290, .3f }, { 570, 840, .6f } };

void fft (std::vector<std::complex<double>>& a, bool inverse)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = twoPi / (double) len * (inverse ? 1 : -1);
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1);
            for (size_t j = 0; j < len / 2; ++j)
            {
                auto u = a[i + j], t = a[i + j + len / 2] * w;
                a[i + j] = u + t; a[i + j + len / 2] = u - t; w *= wl;
            }
        }
    }
}

// spettro di una forma nel tempo (un periodo, Wavetables::size campioni)
std::vector<std::complex<double>> spectrumOf (const std::vector<double>& x)
{
    std::vector<std::complex<double>> a (x.begin(), x.end());
    fft (a, false);
    std::vector<std::complex<double>> s (Wavetables::size / 2);
    for (size_t k = 1; k < s.size(); ++k) s[k] = a[k] * (2.0 / Wavetables::size);
    return s;
}
// spettro da ampiezze di seni
std::vector<std::complex<double>> sines (std::initializer_list<std::pair<int, double>> list)
{
    std::vector<std::complex<double>> s (Wavetables::size / 2);
    for (auto& [h, a] : list) if (h > 0 && h < (int) s.size()) s[(size_t) h] += std::complex<double> (0, -a);
    return s;
}
template <typename F> std::vector<std::complex<double>> sinesBy (F amp, int maxH = 1000)
{
    std::vector<std::complex<double>> s (Wavetables::size / 2);
    for (int h = 1; h <= maxH && h < (int) s.size(); ++h) s[(size_t) h] = std::complex<double> (0, -amp (h));
    return s;
}
double drawbar (int level) { return level <= 0 ? 0 : std::pow (10.0, (level - 8) * 3.0 / 20.0); }
std::vector<std::complex<double>> organ (const char* bars)   // registri 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1'
{
    const int harm[9] = { 1, 3, 2, 4, 6, 8, 10, 12, 16 };
    std::vector<std::complex<double>> s (Wavetables::size / 2);
    for (int i = 0; i < 9; ++i) s[(size_t) harm[i]] += std::complex<double> (0, -drawbar (bars[i] - '0'));
    return s;
}
}

const char* osc1WaveName (int i) { return osc1Names[std::clamp (i, 0, numOsc1Waves - 1)]; }
int osc1Family (int i) { return i < 7 ? 0 : 1 + (std::clamp (i, 7, numOsc1Waves - 1) - 7) / 4; }
const char* osc1FamilyName (int f) { return familyNames[std::clamp (f, 0, 8)]; }
const char* divisionName (int i) { return divNames[std::clamp (i, 0, numDivisions - 1)]; }
double divisionBeats (int i) { return divBeats[std::clamp (i, 0, numDivisions - 1)]; }

// =========================================================================================== tavole
int Wavetables::levelFor (double f, double sampleRate)
{
    // livello L contiene al massimo 1000 / 2^L armoniche: si sceglie il primo che resta sotto 0,47 * sr
    const double ratio = 1000.0 * std::fabs (f) / (0.47 * sampleRate);
    if (ratio <= 1) return 0;
    return std::min (levels - 1, (int) std::ceil (std::log2 (ratio)));
}

void Wavetables::store (int table, const std::vector<std::complex<double>>& spec)
{
    std::vector<std::vector<double>> out (levels);
    double peak = 0;
    for (int L = 0; L < levels; ++L)
    {
        const int maxH = std::max (1, 1000 >> L);
        std::vector<std::complex<double>> a ((size_t) size);
        for (int h = 1; h <= maxH && h < (int) spec.size(); ++h)
        {
            a[(size_t) h] = spec[(size_t) h] * 0.5;
            a[(size_t) (size - h)] = std::conj (spec[(size_t) h]) * 0.5;
        }
        fft (a, true);
        out[(size_t) L].resize ((size_t) size);
        for (int i = 0; i < size; ++i) out[(size_t) L][(size_t) i] = a[(size_t) i].real();
        if (L == 0) for (double x : out[0]) peak = std::max (peak, std::fabs (x));
    }
    const double g = peak > 1e-9 ? 1.0 / peak : 1.0;
    for (int L = 0; L < levels; ++L)
    {
        float* t = data.data() + ((size_t) table * levels + (size_t) L) * (size + 1);
        for (int i = 0; i < size; ++i) t[i] = (float) (out[(size_t) L][(size_t) i] * g);
        t[size] = t[0];
    }
}

void Wavetables::build()
{
    // 6 classiche + 28 tavole armoniche (le formanti sono calcolate a parte)
    numTables = firstHarmonic + 28;
    data.assign ((size_t) numTables * levels * (size + 1), 0.f);
    const double pi = twoPi / 2;
    store (tSine, sines ({ { 1, 1.0 } }));
    store (tTri, sinesBy ([&] (int h) { return (h % 2) ? 8.0 / (pi * pi) / (h * h) * (((h - 1) / 2) % 2 ? -1 : 1) : 0.0; }));
    // dente di sega in salita
    store (tSaw, sinesBy ([&] (int h) { return -2.0 / (pi * h); }));
    store (tSquare, sinesBy ([&] (int h) { return (h % 2) ? 4.0 / (pi * h) : 0.0; }));
    auto pulse = [&] (double duty)
    {
        std::vector<double> x ((size_t) size);
        for (int i = 0; i < size; ++i) x[(size_t) i] = (double) i / size < duty ? 1.0 : -1.0;
        return spectrumOf (x);
    };
    store (tPulse25, pulse (.25));
    store (tPulse10, pulse (.10));

    int t = firstHarmonic;
    // ANALOGICHE
    store (t++, sinesBy ([] (int h) { return 1.0 / std::pow (h, 1.15); }));
    store (t++, sinesBy ([] (int h) { return (h % 2 ? 1.0 : .3) / h; }));
    store (t++, sinesBy ([] (int h) { return (1.0 + 3.0 * std::exp (-std::pow ((h - 6) / 2.0, 2))) / h; }));
    store (t++, sinesBy ([] (int h) { return 1.0 / h / (1.0 + std::pow (h / 12.0, 2)); }));
    // CAMPANE
    store (t++, sines ({ { 1, 1 }, { 5, .6 }, { 9, .4 }, { 14, .3 }, { 21, .2 } }));
    store (t++, sines ({ { 1, 1 }, { 4, .7 }, { 11, .5 }, { 19, .35 }, { 31, .15 } }));
    store (t++, sines ({ { 2, 1 }, { 3, .5 }, { 7, .6 }, { 13, .4 }, { 22, .25 }, { 1, .3 } }));
    store (t++, sines ({ { 1, .8 }, { 6, 1 }, { 15, .5 }, { 27, .3 }, { 40, .12 } }));
    // CLASSICHE MIX
    store (t++, sinesBy ([] (int h) { return h == 2 ? .5 : ((h % 2) ? 1.0 / (h * h) : 0.0); }));
    store (t++, sinesBy ([] (int h) { return 1.0 / h; }, 8));
    store (t++, sines ({ { 1, 1 }, { 2, .8 }, { 4, .6 }, { 8, .4 }, { 16, .2 } }));
    store (t++, sinesBy ([] (int h) { return (h % 2 ? 1.3 : .7) / std::pow (h, .8); }, 64));
    // DIGITALI
    store (t++, sinesBy ([] (int h) { return h == 1 ? 1.0 : (h >= 16 && h <= 24 ? .4 : 0.0); }));
    store (t++, sinesBy ([] (int h) { return h == 1 ? .6 : (h >= 8 && h <= 12 ? (h % 2 ? .7 : -.7) : 0.0); }));
    {
        std::vector<double> x ((size_t) size);   // sinusoide a 8 gradini
        for (int i = 0; i < size; ++i) x[(size_t) i] = std::round (std::sin (twoPi * i / size) * 4.0) / 4.0;
        store (t++, spectrumOf (x));
        for (int i = 0; i < size; ++i) x[(size_t) i] = std::floor ((double) i / size * 5.0) / 2.0 - 1.0;   // rampa a 5 gradini
        store (t++, spectrumOf (x));
    }
    // ELETTRICHE
    store (t++, sines ({ { 1, 1 }, { 2, .15 }, { 3, .05 }, { 7, .25 }, { 8, .1 } }));
    store (t++, sines ({ { 1, 1 }, { 2, .6 }, { 4, .3 }, { 5, .15 }, { 9, .12 } }));
    {
        std::vector<double> x ((size_t) size);
        for (int i = 0; i < size; ++i) { const double p = twoPi * i / size; x[(size_t) i] = std::tanh (3.0 * std::sin (p)) + .2 * std::sin (2 * p); }
        store (t++, spectrumOf (x));
    }
    store (t++, sinesBy ([] (int h) { return std::sin (3.14159 * h * .15) / h; }));
    // ORGANI
    store (t++, organ ("888000000"));
    store (t++, organ ("800000888"));
    store (t++, organ ("688600000"));
    store (t++, organ ("008080800"));
    // PIANOFORTI: armoniche che calano, con i vuoti dovuti al punto di percussione
    store (t++, sinesBy ([] (int h) { return std::exp (-h / 8.0) / std::sqrt (h) * (.15 + std::fabs (std::sin (3.14159 * h / 7.0))); }, 80));
    store (t++, sinesBy ([] (int h) { return std::exp (-h / 14.0) / std::sqrt (h) * (.15 + std::fabs (std::sin (3.14159 * h / 8.0))); }, 120));
    store (t++, sinesBy ([] (int h) { return std::exp (-h / 6.0) / h * (.2 + std::fabs (std::sin (3.14159 * h / 5.0))); }, 60));
    store (t++, sinesBy ([] (int h) { return std::exp (-h / 10.0) / std::sqrt (h) * (.3 + std::fabs (std::sin (3.14159 * h / 9.0))) * (h % 2 ? 1.0 : .7); }, 100));
}

// =========================================================================================== effetti
void Effects::prepare (double sampleRate)
{
    sr = sampleRate;
    combL.assign ((size_t) (sr * .05) + 4, 0.f); combR = combL;
    dL.assign ((size_t) (sr * 1.5) + 4, 0.f); dR = dL;
    const int base[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
    for (int i = 0; i < 8; ++i) rv[(size_t) i].assign ((size_t) (base[i] * 2.6 * sr / 44100.0) + 8, 0.f);
    const int apBase[4] = { 142, 107, 379, 277 };
    for (int i = 0; i < 4; ++i) { apLen[(size_t) i] = (int) (apBase[i] * sr / 44100.0); ap[(size_t) i].assign ((size_t) apLen[(size_t) i] + 2, 0.f); }
    lastRvType = -1;
    clear();
}

void Effects::clear()
{
    crushHoldL = crushHoldR = crushCount = 0;
    for (auto& b : talk) b = {};
    compEnv = 0; driveLpL = driveLpR = 0;
    std::fill (combL.begin(), combL.end(), 0.f); std::fill (combR.begin(), combR.end(), 0.f);
    std::fill (dL.begin(), dL.end(), 0.f); std::fill (dR.begin(), dR.end(), 0.f);
    dLpL = dLpR = 0; dTimeSm = -1;
    for (auto& b : rv) std::fill (b.begin(), b.end(), 0.f);
    for (auto& b : ap) std::fill (b.begin(), b.end(), 0.f);
    rvLp = {};
}

void Effects::setupReverb (int type)
{
    const float scale = type == dtRoom ? .55f : (type == dtStage ? 1.2f : 2.5f);
    const int base[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
    for (int i = 0; i < 8; ++i)
    {
        rvLen[(size_t) i] = std::min ((int) rv[(size_t) i].size() - 2, (int) (base[i] * scale * sr / 44100.0));
        rvPos[(size_t) i] %= std::max (1, rvLen[(size_t) i]);
    }
    lastRvType = type;
}

void Effects::process (float* L, float* R, int n, int type, float amount, const Params& p, double bpm)
{
    const float a = clamp01 (amount);
    switch (type)
    {
        case fxCrush:
        {
            const float hold = 1.f + a * a * 40.f;
            const float steps = std::pow (2.f, 16.f - a * 12.f);
            for (int i = 0; i < n; ++i)
            {
                if ((crushCount += 1.f) >= hold) { crushCount -= hold; crushHoldL = std::round (L[i] * steps) / steps; crushHoldR = std::round (R[i] * steps) / steps; }
                L[i] = crushHoldL; R[i] = crushHoldR;
            }
            break;
        }
        case fxDrive:
        {
            const float g = 1.f + a * a * 30.f, comp = 1.f / (1.f + a * 2.f);
            const float c = 1.f - std::exp (-(float) twoPi * (3000.f + 9000.f * (1 - a)) / (float) sr);
            for (int i = 0; i < n; ++i)
            {
                driveLpL += c * (std::tanh (L[i] * g) - driveLpL); driveLpR += c * (std::tanh (R[i] * g) - driveLpR);
                L[i] = driveLpL * comp * 1.6f; R[i] = driveLpR * comp * 1.6f;
            }
            break;
        }
        case fxTalk1: case fxTalk2:
        {
            // vocali A E I O U attraversate dalla quantita'
            static const float male[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
            static const float female[5][3] = { { 850, 1220, 2810 }, { 610, 2330, 2990 }, { 310, 2790, 3310 }, { 590, 920, 2710 }, { 370, 950, 2670 } };
            const auto& tab = type == fxTalk1 ? male : female;
            const float pos = a * 3.999f; const int i0 = (int) pos; const float fr = pos - i0;
            float g[3];
            for (int k = 0; k < 3; ++k) { const float f = tab[i0][k] + fr * (tab[i0 + 1][k] - tab[i0][k]); g[k] = std::tan ((float) twoPi / 2 * std::min (f, (float) sr * .45f) / (float) sr); }
            const float kq = .12f, amp[3] = { 1.f, .7f, .35f };
            for (int i = 0; i < n; ++i)
            {
                float l = 0, r = 0;
                for (int k = 0; k < 3; ++k) { l += amp[k] * talk[(size_t) k].run (L[i], g[k], kq); r += amp[k] * talk[(size_t) k + 3].run (R[i], g[k], kq); }
                L[i] = l * .45f; R[i] = r * .45f;
            }
            break;
        }
        case fxComp:
        {
            const float thr = std::pow (10.f, -a * 36.f / 20.f), att = 1.f - std::exp (-1.f / (.003f * (float) sr)), rel = 1.f - std::exp (-1.f / (.15f * (float) sr));
            const float makeup = std::pow (10.f, a * 18.f / 20.f);
            for (int i = 0; i < n; ++i)
            {
                const float lv = std::max (std::fabs (L[i]), std::fabs (R[i]));
                compEnv += (lv > compEnv ? att : rel) * (lv - compEnv);
                float gr = 1;
                if (compEnv > thr) gr = std::pow (compEnv / thr, 1.f / 4.f - 1.f);
                L[i] *= gr * makeup; R[i] *= gr * makeup;
            }
            break;
        }
        case fxComb:
        {
            const float freq = 60.f * std::pow (40.f, a);
            const int len = std::clamp ((int) (sr / freq), 2, (int) combL.size() - 2);
            const int sz = (int) combL.size();
            for (int i = 0; i < n; ++i)
            {
                int rp = combPos - len; if (rp < 0) rp += sz;
                const float yl = L[i] + .82f * combL[(size_t) rp], yr = R[i] + .82f * combR[(size_t) rp];
                combL[(size_t) combPos] = yl; combR[(size_t) combPos] = yr;
                if (++combPos >= sz) combPos = 0;
                L[i] = .5f * (L[i] + yl * .35f); R[i] = .5f * (R[i] + yr * .35f);
            }
            break;
        }
        default: break;
    }
    if (p.dlyOn)
    {
        if (p.dlyType == dtDelay) delayBlock (L, R, n, p, bpm);
        else reverbBlock (L, R, n, p);
    }
}

void Effects::delayBlock (float* L, float* R, int n, const Params& p, double bpm)
{
    float secs = .01f * std::pow (140.f, p.dlyTime);
    if (p.dlySync) secs = (float) (divisionBeats ((int) std::lround (p.dlyTime * (numDivisions - 1))) * 60.0 / std::max (20.0, bpm));
    const int sz = (int) dL.size();
    secs = std::min (secs, (float) ((sz - 4) / sr));
    const float target = secs * (float) sr;
    if (dTimeSm < 0) dTimeSm = target;
    const float fb = p.dlyFb * .95f, mix = p.dlyMix;
    const float c = 1.f - std::exp (-(float) twoPi * (800.f * std::pow (20.f, p.dlyBright)) / (float) sr);
    for (int i = 0; i < n; ++i)
    {
        dTimeSm += .0005f * (target - dTimeSm);
        float rp = (float) dPos - dTimeSm; if (rp < 0) rp += (float) sz;
        const int i0 = (int) rp; const float fr = rp - (float) i0; const int i1 = (i0 + 1) % sz;
        const float yl = dL[(size_t) i0] + fr * (dL[(size_t) i1] - dL[(size_t) i0]);
        const float yr = dR[(size_t) i0] + fr * (dR[(size_t) i1] - dR[(size_t) i0]);
        dLpL += c * (yl - dLpL); dLpR += c * (yr - dLpR);
        if (p.pingPong)
        {
            dL[(size_t) dPos] = .5f * (L[i] + R[i]) + fb * dLpR;
            dR[(size_t) dPos] = fb * dLpL;
        }
        else { dL[(size_t) dPos] = L[i] + fb * dLpL; dR[(size_t) dPos] = R[i] + fb * dLpR; }
        if (++dPos >= sz) dPos = 0;
        // il segnale diretto resta intero fino a meta' corsa, poi cala verso il solo effetto
        const float dry = 1.f - std::max (0.f, mix - .5f) * 1.6f;
        L[i] = L[i] * dry + mix * yl; R[i] = R[i] * dry + mix * yr;
    }
}

void Effects::reverbBlock (float* L, float* R, int n, const Params& p)
{
    if (p.dlyType != lastRvType) setupReverb (p.dlyType);
    const float size = p.dlyType == dtRoom ? .55f : (p.dlyType == dtStage ? 1.2f : 2.5f);
    const float decay = .4f + p.dlyFb * 5.5f * size;          // secondi a -60 dB
    const float damp = 1.f - std::exp (-(float) twoPi * (1200.f * std::pow (12.f, p.dlyBright)) / (float) sr);
    std::array<float, 8> g {};
    for (int k = 0; k < 8; ++k) g[(size_t) k] = std::pow (10.f, -3.f * (float) rvLen[(size_t) k] / ((float) sr * decay));
    const float wet = p.dlyMix, dry = 1.f - std::max (0.f, p.dlyMix - .5f) * 1.2f;
    for (int i = 0; i < n; ++i)
    {
        float in = .5f * (L[i] + R[i]);
        for (int k = 0; k < 4; ++k)   // diffusione in ingresso
        {
            auto& b = ap[(size_t) k]; int& pos = apPos[(size_t) k]; const int len = apLen[(size_t) k];
            const float d = b[(size_t) pos];
            const float y = -.6f * in + d;
            b[(size_t) pos] = in + .6f * y;
            if (++pos >= len) pos = 0;
            in = y;
        }
        std::array<float, 8> o;
        float sum = 0;
        for (int k = 0; k < 8; ++k)
        {
            auto& b = rv[(size_t) k];
            o[(size_t) k] = b[(size_t) rvPos[(size_t) k]];
            rvLp[(size_t) k] += damp * (o[(size_t) k] - rvLp[(size_t) k]);
            o[(size_t) k] = rvLp[(size_t) k];
            sum += o[(size_t) k];
        }
        sum *= 2.f / 8.f;
        float outL = 0, outR = 0;
        for (int k = 0; k < 8; ++k)
        {
            const float fbk = (o[(size_t) k] - sum) * g[(size_t) k];
            auto& b = rv[(size_t) k];
            b[(size_t) rvPos[(size_t) k]] = in * .35f + fbk;
            if (++rvPos[(size_t) k] >= rvLen[(size_t) k]) rvPos[(size_t) k] = 0;
            (k % 2 ? outR : outL) += o[(size_t) k];
        }
        L[i] = L[i] * dry + wet * outL * .5f;
        R[i] = R[i] * dry + wet * outR * .5f;
    }
}

// =========================================================================================== sintetizzatore
struct Mods
{
    float lfo1 = 0, lfo2 = 0;
    float bendSemis = 0;
    float glideCoef = 1;
    float meAttInc = 1, meDecCoef = 0;
};

float Synth::Env::tick (float a, float d, float s, float r, double rate)
{
    switch (stage)
    {
        case 1:
            value += 1.f / std::max (.001f * (float) rate, envTime (a) * (float) rate);
            if (value >= 1.f) { value = 1.f; stage = 2; }
            break;
        case 2:
        {
            const float c = std::exp (-4.6f / std::max (1.f, envTime (d) * (float) rate));
            value = s + (value - s) * c;
            break;
        }
        case 3:
        {
            const float c = std::exp (-4.6f / std::max (1.f, envTime (r) * (float) rate));
            value *= c;
            if (value < 1e-5f) { value = 0; stage = 0; }
            break;
        }
        default: break;
    }
    return value;
}

void Synth::prepare (double sampleRate)
{
    sr = sampleRate;
    if (! wt.built()) wt.build();
    fx.prepare (sr);
    fxBufL.assign (4096, 0.f); fxBufR.assign (4096, 0.f);
    panic();
}

void Synth::panic()
{
    for (auto& x : v) { x = Voice(); }
    held.clear(); sustained.clear(); playing.clear(); arpNotes.clear();
    held.reserve (128); sustained.reserve (128); playing.reserve (256); arpNotes.reserve (512);
    sustainDown = false; bend = 0; arpIndex = -1; arpGateOn = false; arpPhase = 0;
    dcL = dcR = dcInL = dcInR = 0;
    fx.clear();
}

std::array<bool, Synth::maxVoices> Synth::voiceOn() const
{
    std::array<bool, maxVoices> r {};
    for (int i = 0; i < maxVoices; ++i) r[(size_t) i] = v[(size_t) i].aenv.stage != 0;
    return r;
}

uint64_t Synth::captureChord()
{
    if (held.empty()) return chordMask;
    const int low = *std::min_element (held.begin(), held.end());
    uint64_t m = 0;
    for (int n : held) if (n - low < 64) m |= uint64_t (1) << (n - low);
    chordMask = m ? m : 1;
    return chordMask;
}

void Synth::sustain (bool down)
{
    sustainDown = down;
    if (down) return;
    auto rel = sustained; sustained.clear();
    for (int n : rel)
        if (std::find (held.begin(), held.end(), n) == held.end() && ! prm.arpOn) stopNote (n);
}

void Synth::impulse (bool anyPressed)
{
    if (anyPressed && ! impulseDown && prm.meImpulse)
        for (auto& x : v) if (x.aenv.stage != 0) { x.meStage = 1; x.me = 0; }
    impulseDown = anyPressed;
}

void Synth::noteOn (int note, int velocity)
{
    if (velocity <= 0) { noteOff (note); return; }
    held.erase (std::remove (held.begin(), held.end(), note), held.end());
    held.push_back (note);
    sustained.erase (std::remove (sustained.begin(), sustained.end(), note), sustained.end());
    lastVel = velocity / 127.f;
    if (prm.arpOn)
    {
        arpVel = velocity;
        if (held.size() == 1) { arpPhase = 1.0; arpIndex = -1; arpDir = 1; }   // il primo passo parte subito
        return;
    }
    if (prm.lfo1KeySync && held.size() == 1) lfo1Phase = 0;
    playNote (note, velocity);
}

void Synth::noteOff (int note)
{
    held.erase (std::remove (held.begin(), held.end(), note), held.end());
    if (prm.arpOn) return;
    if (sustainDown) { sustained.push_back (note); return; }
    stopNote (note);
}

void Synth::playNote (int note, int vel)
{
    if (prm.chordMem)
    {
        for (int i = 0; i < 64; ++i)
            if ((chordMask >> i) & 1) if (note + i < 128) allocate (note + i, vel);
    }
    else allocate (note, vel);
}

void Synth::stopNote (int note)
{
    if (prm.chordMem) { for (int i = 0; i < 64; ++i) if ((chordMask >> i) & 1) releaseVoicesOf (note + i); }
    else releaseVoicesOf (note);
}

Synth::Voice* Synth::freeVoice()
{
    Voice* best = nullptr;
    for (auto& x : v) if (x.aenv.stage == 0) { if (! best || x.age < best->age) best = &x; }
    if (best) return best;
    for (auto& x : v) if (! x.gate && (! best || x.aenv.value < best->aenv.value)) best = &x;
    if (best) return best;
    for (auto& x : v) if (! best || x.age < best->age) best = &x;
    return best;
}

void Synth::startVoice (Voice& x, int note, float vel, bool retrigger, float detune, float pan)
{
    const bool idle = x.aenv.stage == 0;
    x.note = note; x.gate = true; x.vel = vel; x.age = ++counter; x.detune = detune; x.pan = pan;
    x.target = (float) note;
    if (idle)
    {
        x.ph1 = (uni (rng) + 1) * .5; x.ph2 = (uni (rng) + 1) * .5; x.prev1 = x.prev2 = 0; x.out2 = 0;
        for (auto& s : x.svf) s.reset();
        x.lad = {}; x.noiseF.reset(); x.noiseLp = 0;
        x.fenv.value = 0; x.aenv.value = 0;
    }
    if (retrigger || idle)
    {
        x.fenv.stage = 1; x.aenv.stage = 1; x.meStage = 1; x.me = 0;
    }
}

void Synth::allocate (int note, int vel)
{
    const float vf = vel / 127.f;
    playing.erase (std::remove (playing.begin(), playing.end(), note), playing.end());
    playing.push_back (note);
    const int mode = prm.voiceMode;
    if (mode == vmMono || mode == vmLegato)
    {
        Voice& x = v[0];
        const bool wasOn = x.gate && x.aenv.stage != 0;
        const bool legato = mode == vmLegato && wasOn;
        const float from = x.aenv.stage != 0 ? x.pitch : (float) note;
        startVoice (x, note, legato ? x.vel : vf, ! legato, 0, 0);
        x.level = 1.f;
        x.pitch = (prm.glide > 0 && (mode == vmMono ? x.aenv.stage != 0 : legato)) ? from : (float) note;
        if (mode == vmMono && ! wasOn && prm.glide > 0) x.pitch = lastNote;
        for (size_t i = 1; i < v.size(); ++i) if (v[i].gate) { v[i].gate = false; v[i].aenv.stage = v[i].aenv.stage ? 3 : 0; v[i].fenv.stage = 3; }
        lastNote = (float) note;
        return;
    }
    const int count = mode == vmUni1 ? 2 : (mode == vmUni2 ? 3 : (mode == vmUni3 ? 4 : 1));
    const float maxDet[4] = { 0, .12f, .2f, .28f };
    for (int i = 0; i < count; ++i)
    {
        const float s = count == 1 ? 0.f : 2.f * i / (count - 1) - 1.f;
        Voice* x = freeVoice();
        if (! x) return;
        startVoice (*x, note, vf, true, s * maxDet[count - 1] * (.2f + prm.uniDetune * 1.6f), s * .7f);
        x->level = 1.f / std::sqrt ((float) count);
        x->pitch = prm.glide > 0 ? lastNote : (float) note;
    }
    lastNote = (float) note;
}

void Synth::releaseVoicesOf (int note)
{
    playing.erase (std::remove (playing.begin(), playing.end(), note), playing.end());
    const int mode = prm.voiceMode;
    if ((mode == vmMono || mode == vmLegato) && v[0].note == note && v[0].gate)
    {
        if (! playing.empty())
        {
            // torna all'ultima nota ancora tenuta
            const int back = playing.back();
            Voice& x = v[0];
            x.note = back; x.target = (float) back;
            if (mode == vmMono) { x.fenv.stage = 1; x.aenv.stage = 1; x.meStage = 1; x.me = 0; }
            if (prm.glide <= 0) x.pitch = (float) back;
            lastNote = (float) back;
            return;
        }
    }
    for (auto& x : v)
        if (x.note == note && x.gate) { x.gate = false; if (x.aenv.stage) x.aenv.stage = 3; if (x.fenv.stage) x.fenv.stage = 3; }
}

void Synth::lfoTick (int n)
{
    const double bpm = tempo();
    auto rate = [&] (float x, bool sync)
    {
        if (sync) return bpm / 60.0 / divisionBeats ((int) std::lround (x * (numDivisions - 1)));
        return 0.03 * std::pow (1333.33, (double) x);
    };
    // LFO 1
    {
        lfo1Phase += rate (prm.lfo1Rate, prm.lfo1Sync) * n / sr;
        lfo1Phase -= std::floor (lfo1Phase);
        const float p = (float) lfo1Phase;
        float y = 0;
        switch (prm.lfo1Wave)
        {
            case l1Tri: y = 1.f - 4.f * std::fabs (p - .5f); break;
            case l1Square: y = p < .5f ? 1.f : -1.f; break;
            case l1Saw: y = 2.f * p - 1.f; break;
            case l1SawInv: y = 1.f - 2.f * p; break;
            case l1SawSoft: y = std::sin ((float) twoPi * .5f * p) * 2.f - 1.f; break;          // sale e si arrotonda in cima
            case l1SawInvSoft: y = 1.f - 2.f * (1.f - std::cos ((float) twoPi * .25f * p)); break;
            default: break;
        }
        lfo1Out = clampf (y, -1, 1);
    }
    // LFO 2
    {
        const double prev = lfo2Phase;
        lfo2Phase += rate (prm.lfo2Rate, prm.lfo2Sync) * n / sr;
        const bool wrapped = lfo2Phase >= 1.0;
        lfo2Phase -= std::floor (lfo2Phase);
        (void) prev;
        if (wrapped) { lfo2Hold = uni (rng); lfo2Target = uni (rng); }
        const float p = (float) lfo2Phase;
        float y = 0;
        switch (prm.lfo2Wave)
        {
            case l2Square: y = p < .5f ? 1.f : -1.f; break;
            case l2Saw: y = 2.f * p - 1.f; break;
            case l2SawInv: y = 1.f - 2.f * p; break;
            case l2Noise:
            {
                const float hz = (float) rate (prm.lfo2Rate, prm.lfo2Sync);
                const float c = 1.f - std::exp (-(float) twoPi * hz * 2.f * n / (float) sr);
                lfo2NoiseLp += c * (lfo2Target - lfo2NoiseLp);
                y = lfo2NoiseLp * 1.4f;
                break;
            }
            case l2Random: y = lfo2Hold; break;
            case l2Tri: y = 1.f - 4.f * std::fabs (p - .5f); break;
            default: break;
        }
        lfo2Out = clampf (y, -1, 1);
    }
}

void Synth::arpTick (int n)
{
    if (! prm.arpOn)
    {
        if (arpGateOn || ! arpNotes.empty())
        {
            for (int note : arpNotes) stopNote (note);
            arpNotes.clear(); arpGateOn = false;
        }
        return;
    }
    if (held.empty() && ! sustainDown)
    {
        if (arpGateOn) { for (int note : arpNotes) stopNote (note); arpNotes.clear(); arpGateOn = false; }
        return;
    }
    double stepsPerSec;
    if (prm.arpSync) stepsPerSec = tempo() / 60.0 / divisionBeats ((int) std::lround (prm.arpRate * (numDivisions - 1)));
    else stepsPerSec = .5 * std::pow (40.0, (double) prm.arpRate);
    arpPhase += stepsPerSec * n / sr;
    if (arpGateOn && arpPhase >= prm.arpGate)
    {
        for (int note : arpNotes) stopNote (note);
        arpNotes.clear(); arpGateOn = false;
    }
    if (arpPhase < 1.0) return;
    arpPhase -= std::floor (arpPhase);
    if (arpGateOn) { for (int note : arpNotes) stopNote (note); arpNotes.clear(); }
    std::vector<int> src (held.begin(), held.end());
    if (src.empty()) src = sustained;
    if (src.empty()) { arpGateOn = false; return; }
    std::sort (src.begin(), src.end());
    const int oct = std::clamp (prm.arpRange, 1, 4);
    if (prm.arpMode == amPoly)
    {
        const int o = (arpIndex + 1) % oct; arpIndex = o;
        for (int nn : src) if (nn + 12 * o < 128) { playNote (nn + 12 * o, arpVel); arpNotes.push_back (nn + 12 * o); }
        arpGateOn = true;
        return;
    }
    const int total = (int) src.size() * oct;
    int idx = arpIndex;
    switch (prm.arpMode)
    {
        case amUp: idx = (idx + 1) % total; break;
        case amDown: idx = idx <= 0 ? total - 1 : idx - 1; break;
        case amUpDown:
            if (total == 1) { idx = 0; break; }
            idx += arpDir;
            if (idx >= total) { idx = total - 2; arpDir = -1; }
            if (idx < 0) { idx = 1; arpDir = 1; }
            break;
        case amRandom: idx = (int) ((uni (rng) + 1) * .5f * total) % total; break;
        default: break;
    }
    arpIndex = std::clamp (idx, 0, total - 1);
    const int note = src[(size_t) (arpIndex % (int) src.size())] + 12 * (arpIndex / (int) src.size());
    if (note < 128) { playNote (note, arpVel); arpNotes.push_back (note); }
    arpGateOn = true;
}

float Synth::osc1 (Voice& x, double phase, int level, float pw) const
{
    const int w = prm.osc1Wave;
    if (w < 6) return wt.read (w == 3 ? Wavetables::tSquare : (w == 4 ? Wavetables::tPulse25 : (w == 5 ? Wavetables::tPulse10 : w)), level, phase);
    if (w == 6) return (wt.read (Wavetables::tSaw, level, phase) - wt.read (Wavetables::tSaw, level, phase + pw) + (2.f * pw - 1.f)) * .7f;
    if (w >= 27 && w <= 30)
    {
        // formanti indipendenti dall'altezza: lampi di sinusoide alla frequenza della formante, finestrati su ogni periodo
        const float* f = formants[w - 27];
        const float note = x.pitch + x.detune;
        const float f0 = std::max (20.f, mtof (note));
        double p = phase - std::floor (phase);
        const float win = .5f - .5f * std::cos ((float) (twoPi * p));
        const float a = std::sin ((float) (twoPi * p * (f[0] / f0))) + f[2] * std::sin ((float) (twoPi * p * (f[1] / f0)));
        return win * a * 1.3f;
    }
    int t = Wavetables::firstHarmonic + (w - 7);
    if (w > 30) t -= 4;
    return wt.read (t, level, phase);
}

float Synth::filter (Voice& x, float in, float semis, float res)
{
    const float fc = clampf (20.f * std::exp2 (semis / 12.f), 15.f, (float) sr * .45f);
    const float g = std::tan ((float) twoPi * .5f * fc / (float) sr);
    const float drive = 1.f + prm.drive * prm.drive * 8.f;
    float lp, bp, hp;
    switch (prm.filterType)
    {
        case ftLp12:
        {
            const float xin = prm.drive > 0 ? fastTanh (in * drive) / std::sqrt (drive) : in;
            x.svf[0].run (xin, g, 2.f * (1.f - res * .985f), lp, bp, hp);
            return lp;
        }
        case ftLp24:
        {
            const float xin = prm.drive > 0 ? fastTanh (in * drive) / std::sqrt (drive) : in;
            x.svf[0].run (xin, g, 1.848f, lp, bp, hp);
            x.svf[1].run (lp, g, .765f * (1.f - res) + .012f, lp, bp, hp);
            return lp;
        }
        case ftLp48:
        {
            float y = prm.drive > 0 ? fastTanh (in * drive) / std::sqrt (drive) : in;
            const float k[4] = { 1.962f, 1.663f, 1.111f, .39f * (1.f - res) + .01f };
            for (int i = 0; i < 4; ++i) { x.svf[(size_t) i].run (y, g, k[i], lp, bp, hp); y = lp; }
            return y;
        }
        case ftBp:
        {
            const float xin = prm.drive > 0 ? fastTanh (in * drive) / std::sqrt (drive) : in;
            const float k = 2.f * (1.f - res * .97f);
            x.svf[0].run (xin, g, 1.414f, lp, bp, hp);
            float y = bp * 1.414f;
            x.svf[1].run (y, g, k, lp, bp, hp);
            return bp * k * 2.f;
        }
        case ftHp:
        {
            const float xin = prm.drive > 0 ? fastTanh (in * drive) / std::sqrt (drive) : in;
            x.svf[0].run (xin, g, 1.848f, lp, bp, hp);
            x.svf[1].run (hp, g, .765f * (1.f - res) + .012f, lp, bp, hp);
            return hp;
        }
        case ftLadderM:
        {
            const float G = g / (1.f + g);
            const float k = res * 4.15f, c = 1.f + .35f * k;
            auto& s = x.lad;
            const float S = G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3];
            const float S2 = S * (1.f - G);
            const float G4 = G * G * G * G;
            const float est = (G4 * c * in * drive + S2) / (1.f + k * G4);
            float u = fastTanh (c * in * drive * .7f - k * est) ;
            for (int i = 0; i < 4; ++i)
            {
                const float vv = (u - s[(size_t) i]) * G;
                const float y = vv + s[(size_t) i];
                s[(size_t) i] = y + vv;
                u = y;
            }
            return u * 2.0f / std::sqrt (drive);
        }
        case ftLadderTb:
        {
            // tre poli (18 dB/ottava) con reazione presa dopo un passa alto: risonanza sottile, bassi pieni
            const float G = g / (1.f + g);
            const float k = res * 7.4f;
            auto& s = x.lad;
            const float S = (G * G * s[0] + G * s[1] + s[2]) * (1.f - G);
            const float G3 = G * G * G;
            const float est = (G3 * in * drive + S) / (1.f + k * G3);
            const float hpC = 1.f - std::exp (-(float) twoPi * 140.f / (float) sr);
            s[3] += hpC * (est - s[3]);
            float u = fastTanh (in * drive * .8f - k * (est - s[3]));
            for (int i = 0; i < 3; ++i)
            {
                const float vv = (u - s[(size_t) i]) * G;
                const float y = vv + s[(size_t) i];
                s[(size_t) i] = y + vv;
                u = fastTanh (y * 1.05f);
            }
            return u * 5.5f / std::sqrt (drive);
        }
        default: return in;
    }
}

float Synth::renderVoice (Voice& x, const Mods& m)
{
    const float fe = x.fenv.tick (prm.fA, prm.fD, prm.fS, prm.fR, sr);
    const float ae = x.aenv.tick (prm.aA, prm.aD, prm.aS, prm.aR, sr);
    if (x.meStage == 1) { x.me += m.meAttInc; if (x.me >= 1.f) { x.me = 1.f; x.meStage = 2; } }
    else if (x.meStage == 2) x.me *= m.meDecCoef;
    const float me = x.me * prm.meAmt;
    x.pitch += (x.target - x.pitch) * m.glideCoef;

    const float l1 = m.lfo1 * prm.lfo1Amt, l2a = prm.lfo2Amt * (prm.meDest == medLfo2 ? clamp01 (1.f + me) : 1.f);
    const float l2 = m.lfo2 * l2a;
    const float base = x.pitch + x.detune + m.bendSemis + prm.tune;
    float p1 = base, p2 = (prm.osc2KbdOff ? 60.f : base) + prm.osc2Semi + prm.osc2Fine;
    const float pitchDepth1 = prm.lfo1Amt * std::fabs (prm.lfo1Amt) * 24.f, pitchDepth2 = l2a * std::fabs (l2a) * 24.f;
    if (prm.lfo1Dest == l1dOsc2) p2 += m.lfo1 * pitchDepth1;
    if (prm.lfo2Dest == l2dOsc12) { p1 += m.lfo2 * pitchDepth2; p2 += m.lfo2 * pitchDepth2; }
    if (prm.lfo2Dest == l2dOsc2) p2 += m.lfo2 * pitchDepth2;
    if (prm.lfo2Dest == l2dOsc1) p1 += m.lfo2 * pitchDepth2;
    if (prm.meDest == medOsc1) p1 += me * std::fabs (me) * 48.f;
    if (prm.meDest == medOsc12) { p1 += me * std::fabs (me) * 48.f; p2 += me * std::fabs (me) * 48.f; }
    if (prm.meDest == medOsc2) p2 += me * std::fabs (me) * 48.f;
    float modAmt = prm.oscModAmt;
    if (prm.lfo1Dest == l1dOscMod) modAmt += l1 * .5f;
    if (prm.lfo2Dest == l2dOscMod) modAmt += l2 * .5f;
    if (prm.meDest == medOscMod) modAmt += me;
    modAmt = clamp01 (modAmt);
    float mix = prm.oscMix;
    if (prm.lfo1Dest == l1dOscMix) mix += l1 * .5f;
    if (prm.meDest == medOscMix) mix += me;
    mix = clamp01 (mix);
    float pwT = prm.pw;
    if (prm.lfo2Dest == l2dPw) pwT += l2 * .45f;
    if (prm.lfo1Dest == l1dPw) pwT += l1 * .45f;
    pwT = clampf (pwT, .03f, .97f);
    x.pwSm += .01f * (pwT - x.pwSm);

    // ---- OSC 2 (anche sorgente di modulazione)
    const float f2 = mtof (p2);
    const double dt2 = std::min (.45, (double) f2 / sr);
    float o2 = 0;
    const int lev2 = Wavetables::levelFor (f2, sr);
    switch (prm.osc2Wave)
    {
        case o2Tri: o2 = wt.read (Wavetables::tTri, lev2, x.ph2); break;
        case o2Saw: o2 = wt.read (Wavetables::tSaw, lev2, x.ph2); break;
        case o2Pulse: o2 = wt.read (Wavetables::tSquare, lev2, x.ph2); break;
        case o2Sine: o2 = wt.read (Wavetables::tSine, lev2, x.ph2); break;
        case o2Pulse25: o2 = wt.read (Wavetables::tPulse25, lev2, x.ph2); break;
        case o2Pulse10: o2 = wt.read (Wavetables::tPulse10, lev2, x.ph2); break;
        case o2Pwm: o2 = wt.read (Wavetables::tSaw, lev2, x.ph2) - wt.read (Wavetables::tSaw, lev2, x.ph2 + x.pwSm) + (2.f * x.pwSm - 1.f); o2 *= .7f; break;
        case o2Noise:
        {
            // rumore colorato: SEMITONI = frequenza del filtro, FINE = risonanza
            const float nf = clampf (400.f * std::exp2 ((prm.osc2Semi + (p2 - base - prm.osc2Semi - prm.osc2Fine)) / 12.f), 40.f, (float) sr * .45f);
            const float g = std::tan ((float) twoPi * .5f * nf / (float) sr);
            float lp, bp, hp;
            x.noiseF.run (uni (rng), g, 2.f - 1.9f * clamp01 ((prm.osc2Fine + 1.f) * .5f), lp, bp, hp);
            o2 = lp * 1.6f;
            break;
        }
        default: break;
    }
    x.ph2 += dt2;
    bool wrapped = false; double tAfter = 0;
    if (x.ph2 >= 1.0) { x.ph2 -= 1.0; wrapped = true; tAfter = x.ph2 / dt2; }
    x.out2 = o2;

    // ---- OSC 1
    const int type = prm.oscModType;
    if (type == omHardSync) p1 += modAmt * 48.f;
    if (type == omSoftSync) p1 += modAmt * 36.f;
    float f1 = mtof (p1);
    if (type == omFm3) f1 *= std::exp2 (modAmt * modAmt * 3.f * o2);
    const double dt1 = std::min (.45, (double) f1 / sr);
    const int lev1 = Wavetables::levelFor (f1 * (type <= omFm2 ? 1.f + modAmt * 4.f : 1.f), sr);
    double rp = x.ph1;
    if (type == omFm1) rp += modAmt * 1.2 * std::sin (twoPi * x.ph2);
    else if (type == omFm2) rp += modAmt * 1.2 * o2;
    float o1 = osc1 (x, rp, lev1, x.pwSm) + x.prev1;   // prev1 = correzione polyBLEP rimasta dal sync
    x.prev1 = 0;
    const double oldPh1 = x.ph1;
    if (type == omSoftSync) x.ph1 += dt1 * (x.prev2 < 0 ? -1.0 : 1.0);
    else x.ph1 += dt1;
    x.ph1 -= std::floor (x.ph1);
    if (wrapped && modAmt > 0.001f)
    {
        if (type == omHardSync)
        {
            const double phEvent = oldPh1 + dt1 * (1.0 - tAfter);
            const float J = osc1 (x, 0.0, lev1, x.pwSm) - osc1 (x, phEvent, lev1, x.pwSm);
            const float t = (float) tAfter;
            o1 += .5f * J * t * t;                                // campione prima del salto
            x.prev1 = .5f * J * (2.f * t - t * t - 1.f);          // campione dopo
            x.ph1 = tAfter * dt1;
        }
        else if (type == omSoftSync) x.prev2 = x.prev2 < 0 ? 1.f : -1.f;   // inverte la direzione: niente salti
    }
    if (type != omSoftSync) x.prev2 = 1.f;
    else if (x.prev2 == 0) x.prev2 = 1.f;

    const float osc = o1 * (1.f - mix) + o2 * mix;

    // ---- FILTRO
    const float kt[4] = { 0, 1.f / 3.f, 2.f / 3.f, 1 };
    float cut = prm.cutoff * 119.6f;
    const float envScale = 1.f - prm.velEnv * (1.f - x.vel);
    cut += prm.envAmt * std::fabs (prm.envAmt) * fe * 96.f * envScale;
    cut += (base - 60.f) * kt[std::clamp (prm.kbdTrack, 0, 3)];
    if (prm.lfo1Dest == l1dFilter) cut += l1 * 48.f;
    if (prm.lfo2Dest == l2dFilter) cut += l2 * 48.f;
    const float y = filter (x, osc * .7f, cut, prm.res);

    // ---- AMPLIFICATORE
    float amp = ae * (1.f - prm.ampVel * (1.f - x.vel));
    if (prm.lfo1Dest == l1dAmp) amp *= 1.f - std::fabs (prm.lfo1Amt) * (.5f - .5f * m.lfo1 * (prm.lfo1Amt < 0 ? -1.f : 1.f));
    return y * amp * x.level;
}

void Synth::render (float* left, float* right, int n)
{
    std::fill (left, left + n, 0.f); std::fill (right, right + n, 0.f);
    int done = 0;
    while (done < n)
    {
        const int c = std::min (16, n - done);
        lfoTick (c);
        arpTick (c);
        Mods m;
        m.lfo1 = lfo1Out; m.lfo2 = lfo2Out;
        m.bendSemis = bend * prm.bendRange;
        m.glideCoef = prm.glide <= 0 ? 1.f : 1.f - std::exp (-1.f / (.002f + prm.glide * prm.glide * 2.f) / (float) sr * 3.f);
        m.meAttInc = 1.f / std::max (1.f, envTime (prm.meA) * (float) sr);
        m.meDecCoef = std::exp (-4.6f / std::max (1.f, envTime (prm.meD) * (float) sr));
        float meFx = 0;
        for (auto& x : v)
        {
            if (x.aenv.stage == 0) continue;
            float pan = x.pan;
            if (prm.lfo2Dest == l2dPan) pan += lfo2Out * prm.lfo2Amt;
            pan = clampf (pan, -1, 1);
            const float gl = std::sqrt (.5f * (1.f - pan)), gr = std::sqrt (.5f * (1.f + pan));
            float* L = left + done; float* R = right + done;
            for (int i = 0; i < c; ++i)
            {
                const float y = renderVoice (x, m);
                L[i] += y * gl; R[i] += y * gr;
            }
            if (! std::isfinite (x.lad[0]) || ! std::isfinite (x.svf[0].s1)) { x = Voice(); continue; }
            if (prm.meDest == medFx && x.gate) meFx = std::max (meFx, x.me * prm.meAmt);
        }
        // effetto: quantita' modulata da LFO 1 e MOD ENV
        float amt = prm.fxAmt;
        if (prm.lfo1Dest == l1dFx) amt += lfo1Out * prm.lfo1Amt * .5f;
        if (prm.lfo2Dest == l2dFx) amt += lfo2Out * prm.lfo2Amt * .5f;
        if (prm.meDest == medFx) amt += meFx;
        const float lvl = prm.gain * prm.gain * .8f;
        for (int i = 0; i < c; ++i) { left[done + i] *= lvl; right[done + i] *= lvl; }
        fx.process (left + done, right + done, c, prm.fxType, amt, prm, tempo());
        const float vol = prm.volume * prm.volume * 1.4f;
        for (int i = 0; i < c; ++i)
        {
            const float l = left[done + i], r = right[done + i];
            dcL = l - dcInL + .9995f * dcL; dcInL = l;
            dcR = r - dcInR + .9995f * dcR; dcInR = r;
            // limitatore di sicurezza: trasparente sotto 0,9, poi una curva morbida che non supera 1,2
            auto safe = [] (float y) { const float a = std::fabs (y); return a <= .9f ? y : std::copysign (.9f + .3f * std::tanh ((a - .9f) / .3f), y); };
            left[done + i] = std::isfinite (dcL) ? safe (dcL * vol) : 0.f;
            right[done + i] = std::isfinite (dcR) ? safe (dcR * vol) : 0.f;
        }
        if (! std::isfinite (dcL) || ! std::isfinite (dcR)) { dcL = dcR = dcInL = dcInR = 0; fx.clear(); }
        done += c;
    }
}
}
