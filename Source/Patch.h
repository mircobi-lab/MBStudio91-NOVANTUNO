// MBStudio91 NOVANTUNO - tabella dei parametri, condivisa da motore, plugin e preset.
// Il motore non dipende da JUCE: legge un array di float indicizzato da P.
#pragma once
#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace n91
{
enum P
{
    // VCO (dal ramo analogico di MuMU)
    O1WAVE, O1OCT, O2WAVE, O2OCT, O2SEMI, O2FINE,
    // FM a 4 operatori (dal ramo FM di OTTO)
    FMALG, FMFB, FMOCT, R1, R2, R3, R4, L1, L2, L3, L4,
    // MIXER
    MVCO1, MVCO2, MFM, MSUB, MNOISE, MSPEC,
    // FILTRO
    HPF, CUT, RES, FENV, FKEY, FVEL,
    // INVILUPPI: ampiezza, filtro, FM
    AA, AD, AS, AR, AVEL, FA, FD, FS, FR, MA, MD, MS, MR, MVEL,
    // TOCCO: cosa cambia con la forza del tasto
    VCURVE, VFENV, VRES, VDRIVE, VATT,
    // LFO
    LSHAPE, LRATE, LDELAY, LPITCH, LCUT, LFM, LWAVE,
    // SPETTRO (unisono) e carattere 91
    UNI, UDET, USPREAD, CALORE, DERIVA,
    // SPECTRUM: risintesi dell'impronta (IMITATOR)
    SPBRIGHT, SPDECAY, SPINH, SPNOISE, SPFORM,
    // VOCE
    MODE, GLIDE, BEND,
    // EFFETTI e USCITA
    CHORUS, SPAZIO, SIZE, BASSMONO, VOLUME,
    COUNT
};

enum class Kind { flt, integer, choice };

struct ParamDef
{
    P index;
    const char* id;
    const char* name;      // nome per la DAW
    Kind kind;
    float lo, hi, def;
    float centre;          // per i float: valore a meta' corsa della manopola (0 = lineare)
    const char* unit;      // "s", "hz", "%", "st", "ct", "" ...
    const char* choices;   // per le scelte: voci separate da '|'
};

// ordine identico all'enum P
inline const std::array<ParamDef, COUNT>& paramDefs()
{
    static const std::array<ParamDef, COUNT> d { {
        { O1WAVE, "o1w",   "VCO1 Wave",      Kind::flt,     0, 1, .5f, 0, "w", nullptr },
        { O1OCT,  "o1oct", "VCO1 Octave",    Kind::integer, -2, 2, 0, 0, "oct", nullptr },
        { O2WAVE, "o2w",   "VCO2 Wave",      Kind::flt,     0, 1, .5f, 0, "w", nullptr },
        { O2OCT,  "o2oct", "VCO2 Octave",    Kind::integer, -2, 2, 0, 0, "oct", nullptr },
        { O2SEMI, "o2semi","VCO2 Semitones", Kind::integer, -12, 12, 0, 0, "st", nullptr },
        { O2FINE, "o2fine","VCO2 Fine",      Kind::flt,     -50, 50, 7, 0, "ct", nullptr },

        { FMALG,  "fmalg", "FM Algorithm",   Kind::choice,  0, 7, 4, 0, "", "PILA|DOPPIO|RAMO|ALBERO|DUE COPPIE|UNO SU TRE|TRE + MOD|ADDITIVO" },
        { FMFB,   "fmfb",  "FM Feedback",    Kind::flt,     0, 1, 0, 0, "%", nullptr },
        { FMOCT,  "fmoct", "FM Octave",      Kind::integer, -2, 2, 0, 0, "oct", nullptr },
        { R1, "r1", "OP1 Ratio", Kind::choice, 0, 15, 1, 0, "", "0.5|1|1.5|2|3|4|5|6|7|8|9|10|11|12|14|16" },
        { R2, "r2", "OP2 Ratio", Kind::choice, 0, 15, 1, 0, "", "0.5|1|1.5|2|3|4|5|6|7|8|9|10|11|12|14|16" },
        { R3, "r3", "OP3 Ratio", Kind::choice, 0, 15, 1, 0, "", "0.5|1|1.5|2|3|4|5|6|7|8|9|10|11|12|14|16" },
        { R4, "r4", "OP4 Ratio", Kind::choice, 0, 15, 3, 0, "", "0.5|1|1.5|2|3|4|5|6|7|8|9|10|11|12|14|16" },
        { L1, "l1", "OP1 Level", Kind::flt, 0, 1, .8f, 0, "%", nullptr },
        { L2, "l2", "OP2 Level", Kind::flt, 0, 1, .35f, 0, "%", nullptr },
        { L3, "l3", "OP3 Level", Kind::flt, 0, 1, .6f, 0, "%", nullptr },
        { L4, "l4", "OP4 Level", Kind::flt, 0, 1, .3f, 0, "%", nullptr },

        { MVCO1,  "mvco1", "Mix VCO1",  Kind::flt, 0, 1, .7f, 0, "%", nullptr },
        { MVCO2,  "mvco2", "Mix VCO2",  Kind::flt, 0, 1, .5f, 0, "%", nullptr },
        { MFM,    "mfm",   "Mix FM",    Kind::flt, 0, 1, .35f, 0, "%", nullptr },
        { MSUB,   "msub",  "Mix Sub",   Kind::flt, 0, 1, .3f, 0, "%", nullptr },
        { MNOISE, "mnoise","Mix Noise", Kind::flt, 0, 1, 0, 0, "%", nullptr },
        { MSPEC,  "mspec", "Mix Spectrum", Kind::flt, 0, 1, 0, 0, "%", nullptr },

        { HPF,  "hpf",  "HPF",             Kind::flt, 20, 2000, 20, 150, "hz", nullptr },
        { CUT,  "cut",  "Cutoff",          Kind::flt, 30, 18000, 2400, 900, "hz", nullptr },
        { RES,  "res",  "Resonance",       Kind::flt, 0, 1, .2f, 0, "%", nullptr },
        { FENV, "fenv", "Filter Env",      Kind::flt, -1, 1, .3f, 0, "%", nullptr },
        { FKEY, "fkey", "Filter Key",      Kind::flt, 0, 1, .5f, 0, "%", nullptr },
        { FVEL, "fvel", "Filter Velocity", Kind::flt, 0, 1, .3f, 0, "%", nullptr },

        { AA, "aa", "Amp Attack",   Kind::flt, .001f, 10, .02f, .4f, "s", nullptr },
        { AD, "ad", "Amp Decay",    Kind::flt, .005f, 10, .6f, .8f, "s", nullptr },
        { AS, "as", "Amp Sustain",  Kind::flt, 0, 1, .8f, 0, "%", nullptr },
        { AR, "ar", "Amp Release",  Kind::flt, .005f, 15, .5f, 1.2f, "s", nullptr },
        { AVEL, "avel", "Amp Velocity", Kind::flt, 0, 1, .5f, 0, "%", nullptr },
        { FA, "fa", "Filter Attack",  Kind::flt, .001f, 10, .01f, .4f, "s", nullptr },
        { FD, "fd", "Filter Decay",   Kind::flt, .005f, 10, .8f, .8f, "s", nullptr },
        { FS, "fs", "Filter Sustain", Kind::flt, 0, 1, .4f, 0, "%", nullptr },
        { FR, "fr", "Filter Release", Kind::flt, .005f, 15, .6f, 1.2f, "s", nullptr },
        { MA, "ma", "FM Attack",  Kind::flt, .001f, 10, .005f, .4f, "s", nullptr },
        { MD, "md", "FM Decay",   Kind::flt, .005f, 10, 1.2f, .8f, "s", nullptr },
        { MS, "ms", "FM Sustain", Kind::flt, 0, 1, .5f, 0, "%", nullptr },
        { MR, "mr", "FM Release", Kind::flt, .005f, 15, .8f, 1.2f, "s", nullptr },
        { MVEL, "mvel", "FM Velocity", Kind::flt, 0, 1, .5f, 0, "%", nullptr },

        { VCURVE, "vcurve", "Velocity Curve",        Kind::flt, 0, 1, .5f, 0, "%", nullptr },
        { VFENV,  "vfenv",  "Velocity > Filter Env", Kind::flt, 0, 1, 0, 0, "%", nullptr },
        { VRES,   "vres",   "Velocity > Resonance",  Kind::flt, 0, 1, 0, 0, "%", nullptr },
        { VDRIVE, "vdrive", "Velocity > Calore",     Kind::flt, 0, 1, 0, 0, "%", nullptr },
        { VATT,   "vatt",   "Velocity > Attack",     Kind::flt, 0, 1, 0, 0, "%", nullptr },

        { LSHAPE, "lshape", "LFO Shape",   Kind::choice, 0, 5, 1, 0, "", "TRI|SINE|SAW|SQUARE|S&H|DERIVA" },
        { LRATE,  "lrate",  "LFO Rate",    Kind::flt, .02f, 20, .6f, 2, "hz", nullptr },
        { LDELAY, "ldelay", "LFO Delay",   Kind::flt, 0, 5, .4f, 1, "s", nullptr },
        { LPITCH, "lpitch", "LFO > Pitch", Kind::flt, 0, 1, 0, 0, "%", nullptr },
        { LCUT,   "lcut",   "LFO > Cutoff",Kind::flt, 0, 1, .1f, 0, "%", nullptr },
        { LFM,    "lfm",    "LFO > FM",    Kind::flt, 0, 1, 0, 0, "%", nullptr },
        { LWAVE,  "lwave",  "LFO > Wave",  Kind::flt, 0, 1, .15f, 0, "%", nullptr },

        { UNI,     "uni",     "Unison Voices", Kind::integer, 1, 4, 2, 0, "", nullptr },
        { UDET,    "udet",    "Unison Detune", Kind::flt, 0, 1, .25f, 0, "%", nullptr },
        { USPREAD, "uspread", "Unison Spread", Kind::flt, 0, 1, .7f, 0, "%", nullptr },
        { CALORE,  "calore",  "Calore",        Kind::flt, 0, 1, .35f, 0, "%", nullptr },
        { DERIVA,  "deriva",  "Deriva",        Kind::flt, 0, 1, .3f, 0, "%", nullptr },

        { SPBRIGHT, "spbright", "Spectrum Brightness", Kind::flt, 0, 1, .5f, 0, "%", nullptr },
        { SPDECAY,  "spdecay",  "Spectrum Decay",      Kind::flt, .25f, 4, 1, 1, "x", nullptr },
        { SPINH,    "spinh",    "Spectrum Inharmonic", Kind::flt, 0, 2, 1, 0, "x", nullptr },
        { SPNOISE,  "spnoise",  "Spectrum Noise",      Kind::flt, 0, 2, 1, 0, "x", nullptr },
        { SPFORM,   "spform",   "Spectrum Formant",    Kind::flt, 0, 1, 0, 0, "%", nullptr },

        { MODE,  "mode",  "Voice Mode", Kind::choice, 0, 1, 0, 0, "", "POLY|MONO" },
        { GLIDE, "glide", "Glide",      Kind::flt, 0, 2, 0, .25f, "s", nullptr },
        { BEND,  "bend",  "Bend Range", Kind::integer, 0, 12, 2, 0, "st", nullptr },

        { CHORUS,   "chorus",   "Chorus",     Kind::choice, 0, 3, 1, 0, "", "OFF|I|II|I+II" },
        { SPAZIO,   "spazio",   "Spazio",     Kind::flt, 0, 1, .3f, 0, "%", nullptr },
        { SIZE,     "size",     "Spazio Size",Kind::flt, 0, 1, .6f, 0, "%", nullptr },
        { BASSMONO, "bassmono", "Bass Mono",  Kind::choice, 0, 4, 2, 0, "", "OFF|60 HZ|100 HZ|150 HZ|200 HZ" },
        { VOLUME,   "volume",   "Volume",     Kind::flt, 0, 1, .75f, 0, "%", nullptr },
    } };
    return d;
}

using Values = std::array<float, COUNT>;

inline Values defaultValues()
{
    Values v {};
    for (auto& d : paramDefs()) v[(size_t) d.index] = d.def;
    return v;
}

struct Preset
{
    const char* name;
    std::vector<std::pair<P, float>> changes;   // differenze rispetto ai valori iniziali
    int imprint = -1;                            // impronta di fabbrica per SPECTRUM (-1 = nessuna)
};

// valori di un preset completo
inline Values presetValues (const Preset& p)
{
    auto v = defaultValues();
    for (auto& c : p.changes) v[(size_t) c.first] = c.second;
    return v;
}
}
