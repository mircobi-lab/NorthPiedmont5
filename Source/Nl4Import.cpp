#include "Nl4Import.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace np5
{
namespace
{
#include "Nl4Fields.inc"

// I file scritti da Nord Sound Manager con versione 0 hanno i dati 20 byte prima di quanto riportano gli appunti
// di nlconvert; nelle performance i quattro slot partono da questi scostamenti (verificati su 396 programmi e 115 performance).
constexpr int programBase = -20;
constexpr int slotBase[4] = { -13, 302, 617, 932 };

int field (const uint8_t* d, size_t n, int base, const char* name)
{
    for (const auto& f : nl4Fields)
        if (std::strcmp (f.name, name) == 0)
        {
            int v = 0;
            for (int i = 0; i < f.count; ++i)
            {
                const long bit = (long) base * 8 + f.bits[i];
                if (bit < 0 || (size_t) (bit / 8) >= n) return -1;
                v = (v << 1) | ((d[bit / 8] >> (7 - bit % 8)) & 1);
            }
            return v;
        }
    return -1;
}

// posizione della tavola d'onda dell'originale -> famiglia (lettera) e numero, da nl4_wavetable.ods di nlconvert
struct WavePos { int pos; char family; int number; };
const WavePos wavePos[] = {
    { 0, 'O', 1 }, { 1, 'O', 2 }, { 2, 'O', 3 }, { 3, 'O', 4 }, { 4, 'O', 5 }, { 5, 'O', 6 }, { 6, 'O', 7 }, { 7, 'O', 8 }, { 8, 'O', 9 },
    { 9, 'P', 1 }, { 10, 'P', 2 }, { 11, 'B', 1 }, { 12, 'B', 2 }, { 13, 'B', 3 }, { 14, 'A', 1 }, { 15, 'A', 2 }, { 16, 'A', 3 }, { 17, 'A', 4 },
    { 18, 'A', 5 }, { 19, 'A', 6 }, { 20, 'E', 1 }, { 21, 'E', 2 }, { 23, 'D', 1 }, { 24, 'D', 2 }, { 27, 'A', 7 }, { 28, 'P', 3 }, { 29, 'D', 3 },
    { 30, 'D', 4 }, { 31, 'D', 5 }, { 32, 'A', 8 }, { 33, 'D', 6 }, { 34, 'D', 7 }, { 35, 'P', 4 }, { 39, 'D', 8 }, { 40, 'C', 1 }, { 41, 'A', 9 },
    { 42, 'C', 2 }, { 43, 'C', 3 }, { 44, 'C', 4 }, { 45, 'P', 5 }, { 46, 'P', 6 }, { 47, 'C', 5 }, { 48, 'C', 6 }, { 49, 'C', 7 }, { 50, 'C', 8 },
    { 51, 'C', 9 }, { 52, 'C', 10 }, { 68, 'C', 11 }, { 75, 'E', 30 }, { 76, 'C', 12 }, { 77, 'C', 13 }, { 78, 'C', 14 }, { 79, 'C', 15 },
    { 80, 'C', 16 }, { 81, 'F', 1 }, { 82, 'F', 2 }, { 83, 'F', 3 }, { 84, 'F', 4 }, { 85, 'F', 5 }, { 86, 'F', 6 }, { 87, 'F', 7 }, { 88, 'F', 8 },
    { 89, 'F', 9 }, { 90, 'F', 10 }, { 91, 'C', 17 }, { 92, 'A', 10 }, { 93, 'A', 11 }, { 94, 'A', 12 }, { 95, 'A', 13 }, { 96, 'A', 14 } };

// famiglia dell'originale -> prima tavola della stessa famiglia in NorthPiedmont5 (quattro per famiglia)
int osc1Table (int position)
{
    for (const auto& w : wavePos)
        if (w.pos == position)
        {
            int first = 7;
            switch (w.family)
            {
                case 'A': first = 7; break;  case 'B': first = 11; break; case 'C': first = 15; break; case 'D': first = 19; break;
                case 'E': first = 23; break; case 'F': first = 27; break; case 'O': first = 31; break; case 'P': first = 35; break;
                default: break;
            }
            return first + (w.number - 1) % 4;
        }
    return 7;
}

float bip (int v) { return std::clamp ((v - 60) / 60.f, -1.f, 1.f); }   // 0..120 con lo zero a 60
float u127 (int v) { return std::clamp (v / 127.f, 0.f, 1.f); }

void convert (const uint8_t* d, size_t n, int base, ImportedSlot& s)
{
    auto F = [&] (const char* name) { return std::max (0, field (d, n, base, name)); };
    auto put = [&] (const char* id, float v) { s.values.emplace_back (id, v); };

    // VOCE
    const int uni = F ("unison");
    int mode = 0;
    if (uni > 0) mode = 2 + uni;                       // UNISON 1-3
    else if (F ("legato")) mode = 1;
    else if (F ("mono")) mode = 2;
    put ("vmode", (float) mode);
    put ("glide", u127 (F ("glide")));
    put ("oct", (float) std::clamp (F ("oct_shift"), 0, 4));
    {
        static const int bendTable[13] = { 1, 1, 2, 3, 4, 5, 7, 10, 12, 24, 24, 12, 24 };
        put ("bend", (float) bendTable[std::clamp (F ("bend_range"), 0, 12)]);
    }
    put ("chordmem", (float) F ("chord_memory"));
    // LFO 1: quadra, sega su, sega giu', lenta giu', lenta su, triangolo
    {
        static const int shape[6] = { 1, 2, 3, 5, 4, 0 };
        put ("l1wave", (float) shape[std::clamp (F ("lfo1_shape"), 0, 5)]);
        static const int dest[6] = { 0, 1, 2, 3, 4, 6 };   // filtro, osc mod, osc mix, osc 2, amp, pw
        put ("l1dest", (float) dest[std::clamp (F ("lfo1_destination"), 0, 5)]);
        const int r = F ("lfo1_rate");
        put ("l1rate", r >= 127 ? .5f : r / 126.f);
        put ("l1amt", bip (F ("lfo1_amount")));
    }
    // LFO 2: quadra, sega su, sega giu', casuale morbido, casuale a gradini, triangolo
    {
        static const int shape[6] = { 0, 1, 2, 3, 4, 5 };
        put ("l2wave", (float) shape[std::clamp (F ("lfo2_shape"), 0, 5)]);
        static const int dest[7] = { 0, 1, 6, 2, 3, 4, 7 };  // filtro, osc mod, osc 1, osc 1+2, osc 2, pan, fx
        put ("l2dest", (float) dest[std::clamp (F ("lfo2_destination"), 0, 6)]);
        const int r = F ("lfo2_rate");
        put ("l2rate", r >= 127 ? .5f : r / 126.f);
        put ("l2amt", bip (F ("lfo2_amount")));
        put ("l2sync", (float) F ("lfo2_master_clock"));
    }
    // MOD ENV
    {
        put ("mea", u127 (F ("mod_env_attack")));
        const int dr = F ("mod_env_decay_release");
        put ("med", dr >= 127 ? 1.f : u127 (dr));
        put ("meamt", bip (F ("mod_env_amount")));
        static const int dest[7] = { 0, 1, 6, 2, 3, 4, 5 };  // osc mix, osc mod, osc 1, osc 1+2, osc 2, fx, lfo 2
        put ("medest", (float) dest[std::clamp (F ("mod_env_destination"), 0, 6)]);
        put ("meimp", (float) F ("mod_env_imp_sync"));
    }
    // OSCILLATORI: triangolo, sega, PWM, quadra 33%, impulso 10%, onda/rumore, sinusoide
    {
        const int t1 = F ("osc1_type");
        static const int osc1[7] = { 1, 2, 6, 4, -1, -1, 0 };
        int w = t1 == 4 ? 5 : (t1 == 5 ? osc1Table (F ("osc1_wave")) : osc1[std::clamp (t1, 0, 6)]);
        put ("osc1wave", (float) std::max (0, w));
        const int t2 = F ("osc2_type");
        static const int osc2[7] = { 0, 1, 3, 6, 7, 4, 5 };
        put ("osc2wave", (float) osc2[std::clamp (t2, 0, 6)]);
        if (t2 == 5)
        {
            // rumore: frequenza e risonanza del filtro del rumore sulle due manopole dell'OSC 2
            put ("osc2semi", std::round ((F ("osc2_noise_freq") - 60) * .6f));
            put ("osc2fine", F ("osc2_noise_res") / 127.f * 2.f - 1.f);
        }
        else
        {
            put ("osc2semi", (float) std::clamp (F ("osc2_semitones") - 60, -60, 60));
            put ("osc2fine", std::clamp ((F ("osc2_fine_tune") - 60) / 120.f, -.5f, .5f));
        }
        put ("osc2kbd", (float) F ("osc2_kbt_off"));
        const int mt = F ("osc1_mod_type");
        put ("modtype", (float) std::max (0, mt - 1));
        put ("modamt", mt == 0 ? 0.f : u127 (F ("osc1_mod_amount")));
        put ("oscmix", u127 (F ("osc_mix")));
        put ("pw", .5f);
    }
    // AMPLIFICATORE
    put ("aa", u127 (F ("amp_env_attack"))); put ("ad", u127 (F ("amp_env_decay")));
    put ("as", u127 (F ("amp_env_sustain"))); put ("ar", u127 (F ("amp_env_release")));
    put ("ampvel", F ("amp_velocity") ? .5f : 0.f);
    put ("gain", std::clamp (F ("output") / 127.f * 1.14f, 0.f, 1.f));
    // FILTRO: LP12, LP24, LP48, BP, HP, Ladder M, Ladder TB
    {
        static const int ft[7] = { 0, 1, 2, 5, 6, 3, 4 };
        put ("ftype", (float) ft[std::clamp (F ("filter_type"), 0, 6)]);
        put ("cutoff", u127 (F ("filter_freq"))); put ("res", u127 (F ("filter_resonance")));
        put ("envamt", bip (F ("filter_env_amout"))); put ("drive", u127 (F ("filter_drive")));
        put ("velenv", F ("filter_velocity") ? .5f : 0.f);
        put ("kbd", (float) std::clamp (F ("filter_kb_track"), 0, 3));
        put ("fa", u127 (F ("filter_attack"))); put ("fd", u127 (F ("filter_decay")));
        put ("fs", u127 (F ("filter_sustain"))); put ("fr", u127 (F ("filter_release")));
    }
    // ARPEGGIATORE
    put ("arpon", (float) F ("arp_run"));
    put ("arpmode", (float) std::clamp (F ("arp_type"), 0, 4));
    put ("arprange", (float) std::clamp (F ("arp_range"), 0, 3));
    { const int r = F ("arp_rate"); put ("arprate", r >= 127 ? .5f : r / 126.f); }
    put ("arpsync", 0.f);
    // FX: crush, compressore, drive, talk 1, talk 2, comb
    {
        static const int fx[6] = { 1, 5, 2, 3, 4, 6 };
        put ("fxtype", F ("fx_on") ? (float) fx[std::clamp (F ("fx_type"), 0, 5)] : 0.f);
        put ("fxamt", u127 (F ("fx_amount")));
    }
    // DELAY / RIVERBERO: il bit chiamato "delay_on" sceglie il riverbero, "reverb_on" accende la sezione
    {
        const bool reverb = F ("delay_on") != 0;
        put ("dlyon", (float) F ("reverb_on"));
        put ("dlytype", reverb ? (float) std::clamp (F ("reverb_type"), 1, 3) : 0.f);
        put ("dlymix", u127 (F ("dry_wet")));
        put ("dlyfb", std::clamp ((F ("delay_feedback") * 42 + 20) / 127.f, 0.f, 1.f));
        put ("dlytime", u127 (F ("delay_tempo")));
        put ("dlysync", (float) F ("delay_master_clock"));
        put ("dlybright", u127 (F ("reverb_bright")));
    }
}

bool header (const uint8_t* d, size_t n, const char* type, size_t size)
{
    return n == size && std::memcmp (d, "CBIN", 4) == 0 && std::memcmp (d + 8, type, 4) == 0;
}
}

bool decodeNl4Program (const uint8_t* d, size_t n, ImportedSlot& out)
{
    if (! header (d, n, "nl4s", 343)) return false;
    out = {};
    convert (d, n, programBase, out);
    return true;
}

bool decodeNl4Performance (const uint8_t* d, size_t n, std::array<ImportedSlot, 4>& out)
{
    if (! header (d, n, "nl4p", 1295)) return false;
    for (int s = 0; s < 4; ++s)
    {
        out[(size_t) s] = {};
        convert (d, n, slotBase[s], out[(size_t) s]);
        out[(size_t) s].on = (d[0x1a] & (4 << s)) != 0;     // slot A-D attivi: bit 2-5 del byte 0x1a
    }
    return true;
}

int nl4RawField (const uint8_t* d, size_t n, int base, const char* name) { return field (d, n, base, name); }
}
