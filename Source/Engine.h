// MBStudio91 NOVANTUNO - motore audio, senza JUCE.
//
// Per ogni voce: fino a 4 strati di unisono (SPETTRO), ognuno con due VCO a forma d'onda continua
// (ramo MuMU) e un FM a 4 operatori (ramo OTTO); sub oscillatore e rumore al centro, sempre mono.
// Poi CALORE (saturazione asimmetrica morbida), passa-alto, ladder a 4 poli stereo e VCA.
// Le voci girano a frequenza doppia (sotto i 60 kHz) e vengono riportate alla frequenza dell'host con
// un filtro a mezza banda: saturazione, FM e filtro non producono aliasing udibile.
// Dopo le voci: chorus a due linee (ramo Giovane6) che non tocca i bassi, SPAZIO (riverbero a 8 linee
// con ingresso filtrato sotto i 180 Hz), bassi in mono, blocco della continua e volume.
#pragma once
#include "Patch.h"
#include "Imprint.h"
#include <cstdint>
#include <vector>

namespace n91
{
namespace dsp
{
struct Rng
{
    uint32_t s = 0x9e3779b9u;
    float next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * (1.f / 2147483648.f); }
    float uni() noexcept { return next() * .5f + .5f; }
};

struct Envelope        // ADSR a carica di condensatore: attacco verso 1,3 (curva analogica), decadimento e rilascio esponenziali
{
    enum Stage { idle, attack, decay, sustain, release };
    Stage stage = idle;
    float out = 0;
    void set (float a, float d, float s, float r, double sr) noexcept;
    void gateOn() noexcept { stage = attack; }
    void gateOff() noexcept { if (stage != idle) stage = release; }
    void kill() noexcept { stage = idle; out = 0; }
    float tick() noexcept;
    bool active() const noexcept { return stage != idle; }
private:
    float aC = 0, dC = 0, rC = 0, sus = 1;
};

struct Ladder          // ladder 4 poli a zero ritardo con tanh nel ritorno (ramo MuMU)
{
    float s[4] {};
    float process (float x, float g, float k) noexcept;
    void reset() noexcept { s[0] = s[1] = s[2] = s[3] = 0; }
};

struct Svf             // stato variabile TPT, usato come passa-alto a 12 dB
{
    float ic1 = 0, ic2 = 0;
    float hp (float x, float g, float k) noexcept
    {
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        return x - k * v1 - v2;
    }
    float lp (float x, float g, float k) noexcept
    {
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        return v2;
    }
    void reset() noexcept { ic1 = ic2 = 0; }
};

struct DelayLine
{
    std::vector<float> buf;
    int w = 0, mask = 0;
    void init (int minSize);
    void clear() noexcept;
    void write (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    float read (float delay) const noexcept;    // in campioni, interpolazione lineare
};
}

// ------------------------------------------------------------------------------------------------ SPECTRUM
// risintesi additiva dell'impronta: un oscillatore a rotazione per armonica, guadagni a passo di controllo
struct SpecVoice
{
    int n = 0;
    float ratio[maxPartials] {}, amp[maxPartials] {}, w[maxPartials] {};
    float ramp[maxPartials] {}, rampInc[maxPartials] {};
    float e1[maxPartials] {}, e2[maxPartials] {}, d1[maxPartials] {}, d2[maxPartials] {};
    float c[maxPartials] {}, s[maxPartials] {}, cw[maxPartials] {}, sw[maxPartials] {};
    float g[maxPartials] {}, gStep[maxPartials] {}, pl[maxPartials] {}, pr[maxPartials] {};
    float bPh[maxPartials] {}, bInc[maxPartials] {}, bR[maxPartials] {};      // battimenti
    float lastPitch = -1000;
    float noiseLevel = 0, noiseEnv = 0, noiseMul = 1, breath = 0, noiseG = .1f;
    float level = 1, ampSum = 1;            // livello attuale delle armoniche rispetto all'inizio (per il fiato)
    float vibRate = 0, vibCents = 0;
    double vibPh = 0;

    void prepare (const Imprint&, int note, float vel, const Values&, double sr, uint32_t seed) noexcept;
    void control (float pitchSemis, double sr, int step) noexcept;
};

// ------------------------------------------------------------------------------------------------ voce
struct Layer           // uno strato di unisono
{
    double p1 = 0, p2 = 0, op[4] {};
    float fb1 = 0, fb2 = 0;           // feedback dell'operatore 4
    float o1Prev = 0;
    float det = 0, gl = .707f, gr = .707f;
    float drift = 0, driftTarget = 0;
    int driftCount = 0;
};

struct Shared          // valori comuni a tutte le voci, aggiornati a ogni passo di controllo
{
    double sr = 96000;                 // frequenza interna (sovracampionata)
    float bendSemis = 0, wheel = 0, after = 0, lfo = 0, breath = 0;   // breath: respiro della SCENA (-1..1)
    float ratio[4] {};
};

class Voice
{
public:
    bool active = false, gate = false, sustained = false;
    int note = 60;
    float vel = 1;
    uint64_t age = 0;

    void start (int note, float vel, const Values&, const Shared&, float glideFrom, bool resetPhase, uint32_t seed);
    const Imprint* imprint = nullptr;     // impronta per lo strato SPECTRUM (letta solo all'inizio della nota)
    void legatoTo (int note, float vel);
    void release() noexcept { gate = false; aenv.gateOff(); fenv.gateOff(); menv.gateOff(); }
    void kill() noexcept;
    void beginSteal (int note, float vel) noexcept { stealNote = note; stealVel = vel; stealOff = false; fade = 1.f; stealing = true; }
    bool isStealing() const noexcept { return stealing; }
    void render (float* L, float* R, int n, const Values&, const Shared&) noexcept;   // somma in L e R
    float currentPitch() const noexcept { return pitch; }
    float level() const noexcept { return aenv.out; }

    // furto di voce in corso: la nota che partira' a dissolvenza finita
    int stealNote = -1;
    float stealVel = 0;
    bool stealOff = false;     // la nota in attesa e' gia' stata rilasciata

private:
    Layer layer[4];
    SpecVoice spec;
    dsp::Svf noiseBp;
    int layers = 1;
    dsp::Envelope aenv, fenv, menv;
    dsp::Ladder ladL, ladR;
    dsp::Svf hpL, hpR;
    dsp::Rng rng;
    double subPhase = 0;
    float pitch = 60, target = 60;
    float satU[2] {};
    double satF[2] {};
    float noiseLp = 0, voiceDrift = 0, voiceDriftTarget = 0;
    float lfoFade = 0, lfoFadeStep = 1;
    float fade = 1.f;
    bool stealing = false;
    int ctl = 0;
    // valori di controllo correnti
    double inc1[4] {}, inc2[4] {}, incOp[4][4] {}, incSub = 0;
    float gCut = .1f, kRes = 0, gHp = .001f, w1 = .5f, w2 = .5f, fmIdx = 0, fmIdxNext = 0, ampVel = 1;
    void control (const Values&, const Shared&) noexcept;
};

// ------------------------------------------------------------------------------------------------ effetti
class Chorus           // due linee modulate al contrario, banda limitata come un BBD; i bassi restano asciutti
{
public:
    void prepare (double sr);
    void reset() noexcept;
    void process (float* L, float* R, int n, int mode) noexcept;
private:
    double sr = 48000, ph1 = 0, ph2 = 0;
    dsp::DelayLine dl[2];
    float lp1[2] {}, lp2[2] {}, hpState[2] {}, mixSm = 0;
};

class Spazio           // riverbero a 8 linee con matrice di Householder
{
public:
    void prepare (double sr);
    void reset() noexcept;
    void process (float* L, float* R, int n, float mix, float size) noexcept;
private:
    double sr = 48000;
    dsp::DelayLine line[8], pre;
    float damp[8] {}, lenSm[8] {}, hpIn = 0, mixSm = 0, sizeSm = -1;
    double modPh[2] {};
};

// ------------------------------------------------------------------------------------------------ sintetizzatore
class Engine
{
public:
    static constexpr int numVoices = 10;
    static constexpr int maxChunk = 64;     // campioni dell'host per passo interno

    void prepare (double sampleRate, bool allowOversampling = true);   // false: piu' veloce (ricerca dell'IMITATOR)
    void setValues (const Values& v) noexcept { vals = v; }
    void setImprint (const Imprint* im) noexcept { imprint = im; }   // l'oggetto deve restare valido finche' il motore lo usa
    void noteOn (int note, float velocity) noexcept;
    void noteOff (int note) noexcept;
    void sustain (bool down) noexcept;
    void pitchBend (float v) noexcept { shared.bendSemis = v; }      // -1 .. 1
    void modWheel (float v) noexcept { shared.wheel = v; }
    void aftertouch (float v) noexcept { shared.after = v; }
    void setBreath (float b) noexcept { shared.breath = b; }
    void allNotesOff() noexcept;
    void panic() noexcept;              // voci spente subito, controller azzerati, effetti svuotati
    void render (float* L, float* R, int n) noexcept;   // scrive (non somma)
    int activeVoices() const noexcept;
    int oversampling() const noexcept { return os; }
    float lastVelocity = 0;           // dinamica dell'ultima nota, dopo la curva (per il pannello)

private:
    double sr = 48000;
    int os = 2;
    Values vals = defaultValues();
    const Imprint* imprint = nullptr;
    Shared shared;
    Voice voices[numVoices];
    uint64_t counter = 0;
    uint32_t seed = 1;
    bool pedal = false;
    std::vector<int> monoStack;         // note tenute in modo MONO, in ordine
    float lastPitch = -1;

    // LFO comune
    double lfoPh = 0;
    float lfoHeld = 0, lfoA = 0, lfoB = 0, lfoSmooth = 0;
    dsp::Rng lfoRng;

    // decimazione 2:1 a mezza banda
    std::vector<float> fir;
    float histL[256] {}, histR[256] {};      // memoria doppia: la convoluzione legge sempre di seguito
    int histPos = 0;
    float busL[maxChunk * 2] {}, busR[maxChunk * 2] {};

    Chorus chorus;
    Spazio spazio;
    dsp::Svf bassS, bassS2;
    float dcxL = 0, dcyL = 0, dcxR = 0, dcyR = 0, volSm = -1;

    Voice* findVoice (int note) noexcept;
    void startVoice (Voice&, int note, float vel) noexcept;
    float stepLfo (int n) noexcept;
};
}
