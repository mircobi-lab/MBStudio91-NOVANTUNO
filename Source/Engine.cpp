#include "Engine.h"
#include <algorithm>
#include <cmath>

namespace n91
{
namespace
{
constexpr float twoPi = 6.28318530718f;
constexpr int controlStep = 16;             // campioni interni tra due aggiornamenti di controllo

inline float clampf (float x, float a, float b) noexcept { return x < a ? a : (x > b ? b : x); }

inline float fastTanh (float x) noexcept    // approssimazione razionale, errore < 0,3% e uscita limitata a +-1
{
    if (x > 4.97f) return 1.f;
    if (x < -4.97f) return -1.f;
    const float x2 = x * x;
    const float a = x * (135135.f + x2 * (17325.f + x2 * (378.f + x2)));
    const float b = 135135.f + x2 * (62370.f + x2 * (3150.f + x2 * 28.f));
    return clampf (a / b, -1.f, 1.f);
}

// tanh con anti-aliasing per antiderivata del primo ordine (ADAA): F(u) = log cosh u
inline double logCosh (double u) noexcept { const double a = std::fabs (u); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718056; }
inline float tanhAdaa (float u, float& uPrev, double& fPrev) noexcept
{
    const double F = logCosh (u);
    const double du = (double) u - (double) uPrev;
    const float y = std::fabs (du) > 1.0e-5 ? (float) ((F - fPrev) / du) : fastTanh (.5f * (u + uPrev));
    uPrev = u; fPrev = F;
    return y;
}

inline float polyBlep (float t, float dt) noexcept
{
    if (dt <= 0.f) return 0.f;
    if (t < dt)       { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

// VCO a forma d'onda continua: triangolo > dente di sega > quadra > impulso stretto (ramo MuMU)
inline float vco (double& phase, double inc, float w) noexcept
{
    const float t = (float) phase, dt = (float) inc;
    auto saw = [&] { return 2.f * t - 1.f - polyBlep (t, dt); };
    auto pulse = [&] (float pw)
    {
        float v = t < pw ? 1.f : -1.f;
        v += polyBlep (t, dt);
        float t2 = t - pw; if (t2 < 0.f) t2 += 1.f;
        return v - polyBlep (t2, dt);
    };
    float out;
    if (w < 1.f / 3.f)
    {
        const float a = w * 3.f, tri = 1.f - 4.f * std::abs (t - .5f);
        out = tri + (saw() - tri) * a;
    }
    else if (w < 2.f / 3.f)
    {
        const float a = (w - 1.f / 3.f) * 3.f, s = saw();
        out = s + (pulse (.5f) - s) * a;
    }
    else
        out = pulse (.5f - .4f * (w - 2.f / 3.f) * 3.f);
    phase += inc;
    if (phase >= 1.0) phase -= 1.0;
    return out;
}

// tabella del seno per gli operatori FM
struct SineTable
{
    static constexpr int size = 4096;
    float t[size + 1];
    SineTable() { for (int i = 0; i <= size; ++i) t[i] = std::sin (twoPi * (float) i / (float) size); }
    float operator() (double phase) const noexcept
    {
        const double p = phase - std::floor (phase);
        const float x = (float) p * (float) size;
        const int i = (int) x;
        const float f = x - (float) i;
        return t[i] + (t[i + 1] - t[i]) * f;
    }
};
const SineTable& sine() { static const SineTable s; return s; }

// algoritmi a 4 operatori: per ogni operatore, quali operatori lo modulano (bit j = OPj+1); portanti
struct Alg { uint8_t mod[4]; uint8_t car; };
constexpr Alg algs[8] = {
    { { 1 << 1, 1 << 2, 1 << 3, 0 }, 1 },                   // PILA: 4 > 3 > 2 > 1
    { { 1 << 1, (1 << 2) | (1 << 3), 0, 0 }, 1 },           // DOPPIO: (3 + 4) > 2 > 1
    { { (1 << 1) | (1 << 3), 1 << 2, 0, 0 }, 1 },           // RAMO: 3 > 2 > 1 e 4 > 1
    { { (1 << 1) | (1 << 2), 0, 1 << 3, 0 }, 1 },           // ALBERO: 2 > 1 e 4 > 3 > 1
    { { 1 << 1, 0, 1 << 3, 0 }, 1 | 4 },                    // DUE COPPIE: 2 > 1, 4 > 3
    { { 1 << 3, 1 << 3, 1 << 3, 0 }, 1 | 2 | 4 },           // UNO SU TRE: 4 > 1, 2, 3
    { { 0, 0, 1 << 3, 0 }, 1 | 2 | 4 },                     // TRE + MOD: 1, 2 e 4 > 3
    { { 0, 0, 0, 0 }, 15 },                                 // ADDITIVO
};
constexpr float ratios[16] = { .5f, 1, 1.5f, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16 };

inline double semisToHz (float semis) noexcept { return 440.0 * std::exp2 ((semis - 69.0) / 12.0); }

double besselI0 (double x)
{
    double sum = 1, term = 1;
    for (int k = 1; k < 30; ++k) { term *= (x / (2 * k)) * (x / (2 * k)); sum += term; }
    return sum;
}
}

namespace dsp
{
void Envelope::set (float a, float d, float s, float r, double sr) noexcept
{
    const double ta = std::max (0.0005, (double) a) / 1.466;      // 1,466 tau per arrivare a 1 puntando a 1,3
    aC = (float) std::exp (-1.0 / (ta * sr));
    dC = (float) std::exp (-3.0 / (std::max (0.002, (double) d) * sr));
    rC = (float) std::exp (-6.9 / (std::max (0.002, (double) r) * sr));   // -60 dB al tempo indicato
    sus = s;
}

float Envelope::tick() noexcept
{
    switch (stage)
    {
        case attack:
            out = 1.3f + (out - 1.3f) * aC;
            if (out >= 1.f) { out = 1.f; stage = decay; }
            break;
        case decay:
        case sustain:
            out = sus + (out - sus) * dC;
            break;
        case release:
            out *= rC;
            if (out < 1.0e-5f) { out = 0; stage = idle; }
            break;
        case idle: break;
    }
    return out;
}

float Ladder::process (float x, float g, float k) noexcept
{
    const float G = g / (1.f + g), b = 1.f / (1.f + g);
    const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
    const float sigma = b * (G3 * s[0] + G2 * s[1] + G * s[2] + s[3]);
    const float xin = x * (1.f + .5f * k);                     // la risonanza toglie bassi: ne rende meta'
    const float y4lin = (G4 * xin + sigma) / (1.f + k * G4);
    const float u = fastTanh (xin - k * y4lin);
    const float y1 = G * u + b * s[0];  s[0] = 2.f * y1 - s[0];
    const float y2 = G * y1 + b * s[1]; s[1] = 2.f * y2 - s[1];
    const float y3 = G * y2 + b * s[2]; s[2] = 2.f * y3 - s[2];
    const float y4 = G * y3 + b * s[3]; s[3] = 2.f * y4 - s[3];
    return y4;
}

void DelayLine::init (int minSize)
{
    int n = 1;
    while (n < minSize + 4) n <<= 1;
    buf.assign ((size_t) n, 0.f);
    mask = n - 1;
    w = 0;
}

void DelayLine::clear() noexcept { std::fill (buf.begin(), buf.end(), 0.f); }

float DelayLine::read (float delay) const noexcept
{
    // delay 1 = ultimo campione scritto; tra due campioni interpolazione lineare
    const float pos = (float) w - delay;
    const float fl = std::floor (pos);
    const int i0 = (int) fl & mask;
    const float f = pos - fl;
    const float a = buf[(size_t) i0], b = buf[(size_t) ((i0 + 1) & mask)];
    return a + (b - a) * f;
}
}


// ================================================================================================ SPECTRUM
namespace
{
inline float lerpf (float a, float b, float t) noexcept { return a + (b - a) * t; }

// ampiezza di una zona a un indice d'armonica frazionario (per le formanti), in modo lineare sui dB
float ampAt (const Zone& z, float j) noexcept
{
    if (j < 0.f || j > (float) (z.count - 1)) return 0.f;
    const int i = (int) j; const float f = j - (float) i;
    const float a = z.amp[i], b = i + 1 < z.count ? z.amp[i + 1] : 0.f;
    const float la = std::log (std::max (a, 1.0e-6f)), lb = std::log (std::max (b, 1.0e-6f));
    return std::exp (lerpf (la, lb, f));
}
}

void SpecVoice::prepare (const Imprint& im, int note, float vel, const Values& p, double sr, uint32_t seed) noexcept
{
    // zone vicine: interpolazione tra due, oppure la piu' vicina con l'andamento tipico sulla tastiera
    int za = 0, zb = 0; float t = 0, dz = 0;
    const int nz = std::max (1, std::min ((int) maxZones, (int) im.zones));
    if ((float) note <= im.z[0].note) { za = zb = 0; dz = (float) note - im.z[0].note; }
    else if ((float) note >= im.z[nz - 1].note) { za = zb = nz - 1; dz = (float) note - im.z[nz - 1].note; }
    else
        for (int i = 0; i + 1 < nz; ++i)
            if ((float) note >= im.z[i].note && (float) note <= im.z[i + 1].note)
            {
                za = i; zb = i + 1;
                t = ((float) note - im.z[i].note) / std::max (.01f, im.z[i + 1].note - im.z[i].note);
            }
    const Zone& A = im.z[za];
    const Zone& Bz = im.z[zb];
    const float decayScale = p[SPDECAY] * std::exp2 (-dz / 12.f * .5f);     // piu' acuto, piu' breve
    const float inhScale = p[SPINH] * std::exp2 (dz / 12.f * .8f);           // piu' acuto, piu' inarmonico
    const float form = p[SPFORM];
    const float fNote = (float) (440.0 * std::exp2 ((note - 69) / 12.0));
    const float fA = (float) (440.0 * std::exp2 ((A.note - 69) / 12.0)), fB = (float) (440.0 * std::exp2 ((Bz.note - 69) / 12.0));
    const int count = std::max (A.count, Bz.count);
    const float B = std::exp (lerpf (std::log (std::max (A.B, 1e-9f)), std::log (std::max (Bz.B, 1e-9f)), t)) * inhScale;
    const float nyq = (float) std::min (19500.0, .45 * sr);
    const float bright = p[SPBRIGHT];
    const float spread = p[USPREAD] * .45f;

    dsp::Rng r; r.s = seed * 747796405u + 2891336453u; if (r.s == 0) r.s = 7;
    n = 0;
    float energy = 0;
    for (int k = 0; k < count && k < maxPartials; ++k)
    {
        const float h = (float) (k + 1);
        // ampiezza: per indice d'armonica (come un pianoforte) o per frequenza (formanti fisse)
        auto zoneAmp = [&] (const Zone& z, float fz)
        {
            const float byIndex = k < z.count ? z.amp[k] : 0.f;
            if (form <= 0.001f) return byIndex;
            const float byFreq = ampAt (z, h * fNote / fz - 1.f);
            return std::exp (lerpf (std::log (std::max (byIndex, 1e-6f)), std::log (std::max (byFreq, 1e-6f)), form));
        };
        float a = lerpf (zoneAmp (A, fA), zoneAmp (Bz, fB), t);
        auto pick = [&] (const float* xa, const float* xb, float def)
        {
            const float va = k < A.count ? xa[k] : def, vb = k < Bz.count ? xb[k] : def;
            return std::exp (lerpf (std::log (std::max (va, 1e-6f)), std::log (std::max (vb, 1e-6f)), t));
        };
        const float resid = pick (A.ratio, Bz.ratio, 1.f);
        const float rat = h * std::sqrt (1.f + B * h * h) * resid;
        if (rat * fNote >= nyq) break;
        float t1 = pick (A.t1, Bz.t1, .3f), t2 = pick (A.t2, Bz.t2, 1.f);
        const float wv = lerpf (k < A.count ? A.w[k] : .5f, k < Bz.count ? Bz.w[k] : .5f, t);
        const float at = pick (A.att, Bz.att, .002f);
        const float bt = lerpf (k < A.count ? A.beat[k] : 0.f, k < Bz.count ? Bz.beat[k] : 0.f, t);
        bR[n] = clampf (lerpf (k < A.count ? A.beatDepth[k] : 0.f, k < Bz.count ? Bz.beatDepth[k] : 0.f, t), 0.f, .95f);
        bInc[n] = bt * std::exp2 (dz / 12.f * .5f);    // Hz per ora, convertito sotto
        bPh[n] = 0;
        if (t2 < 90.f) t2 *= decayScale;
        t1 *= decayScale;
        // dinamica: piu' piano, armoniche alte piu' deboli (come un martelletto o un plettro)
        a *= std::pow (std::max (vel, .05f), bright * 1.4f * std::log2 (h));
        ratio[n] = rat;
        amp[n] = a;
        w[n] = wv;
        ramp[n] = 0;
        rampInc[n] = 1.f;      // fissato sotto, con il passo di controllo
        e1[n] = e2[n] = 1.f;
        d1[n] = t1; d2[n] = t2;    // provvisori: tempi in secondi, convertiti in control()
        rampInc[n] = at;
        const float ph = r.uni() * 6.2831853f;
        c[n] = std::cos (ph); s[n] = std::sin (ph);
        g[n] = 0; gStep[n] = 0;
        const float pan = (k % 2 == 0 ? -1.f : 1.f) * spread * std::min (1.f, h / 6.f);   // le basse al centro
        pl[n] = std::sqrt (.5f * (1.f - pan)) * 1.41421356f;
        pr[n] = std::sqrt (.5f * (1.f + pan)) * 1.41421356f;
        energy += a * a;
        ++n;
    }
    const float norm = energy > 0 ? .55f / std::sqrt (energy) : 0.f;
    ampSum = 0;
    for (int k = 0; k < n; ++k) { amp[k] *= norm; ampSum += amp[k]; }
    ampSum = std::max (ampSum, 1e-6f);
    level = 0;

    noiseLevel = lerpf (A.noiseLevel, Bz.noiseLevel, t) * p[SPNOISE] * .9f;
    breath = lerpf (A.breath, Bz.breath, t) * p[SPNOISE] * .5f;
    noiseEnv = 1.f;
    const float nd = std::max (.002f, lerpf (A.noiseDecay, Bz.noiseDecay, t));
    noiseMul = std::exp (-1.f / (float) (nd * sr));
    const float nf = clampf (lerpf (A.noiseFreq, Bz.noiseFreq, t) * std::exp2 (dz / 12.f * .5f), 80.f, 16000.f);
    noiseG = std::tan (3.14159265f * std::min (nf, (float) (.4 * sr)) / (float) sr);
    vibRate = lerpf (A.vibRate, Bz.vibRate, t);
    vibCents = lerpf (A.vibCents, Bz.vibCents, t);
    vibPh = 0;
    lastPitch = -1000;
    // tempi -> moltiplicatori per passo di controllo (fatto qui una volta)
    for (int k = 0; k < n; ++k)
    {
        const float step = 16.f;
        rampInc[k] = step / (float) (std::max (.0005f, rampInc[k]) * sr);
        bInc[k] = (float) (6.283185307 * bInc[k] * step / sr);
        d1[k] = std::exp (-step / (float) (std::max (.003f, d1[k]) * sr));
        d2[k] = d2[k] >= 90.f ? 1.f : std::exp (-step / (float) (std::max (.003f, d2[k]) * sr));
    }
}

void SpecVoice::control (float pitchSemis, double sr, int step) noexcept
{
    if (vibCents > 0.5f)
    {
        vibPh += vibRate * step / sr; if (vibPh >= 1) vibPh -= 1;
        pitchSemis += vibCents * .01f * std::sin (6.2831853f * (float) vibPh);
    }
    const bool retune = std::fabs (pitchSemis - lastPitch) > 1.0e-4f;
    const double f0 = retune ? 440.0 * std::exp2 ((pitchSemis - 69.0) / 12.0) : 0.0;
    if (retune) lastPitch = pitchSemis;
    const float inv = 1.f / (float) step;
    float sum = 0;
    for (int k = 0; k < n; ++k) sum += g[k];
    level = sum / ampSum;
    for (int k = 0; k < n; ++k)
    {
        if (retune)
        {
            const double wv = 6.283185307 * f0 * ratio[k] / sr;
            if (wv < 2.83) { cw[k] = (float) std::cos (wv); sw[k] = (float) std::sin (wv); }
            else { cw[k] = 1; sw[k] = 0; }
        }
        ramp[k] = std::min (1.f, ramp[k] + rampInc[k]);
        float beatGain = 1.f;
        if (bR[k] > 0.f)
        {
            const float r = bR[k];
            beatGain = std::sqrt (std::max (0.f, 1.f + r * r + 2.f * r * std::cos (bPh[k]))) / (1.f + r);
            bPh[k] += bInc[k]; if (bPh[k] > 6.2831853f) bPh[k] -= 6.2831853f;
        }
        const float target = sw[k] == 0.f && cw[k] == 1.f ? 0.f : amp[k] * ramp[k] * (w[k] * e1[k] + (1.f - w[k]) * e2[k]) * beatGain;
        e1[k] *= d1[k]; e2[k] *= d2[k];
        gStep[k] = (target - g[k]) * inv;
        const float m = 1.5f - .5f * (c[k] * c[k] + s[k] * s[k]);     // rotatore: ampiezza riportata a 1
        c[k] *= m; s[k] *= m;
    }
}

// ================================================================================================ voce
void Voice::kill() noexcept
{
    active = gate = sustained = stealing = false;
    stealNote = -1;
    aenv.kill(); fenv.kill(); menv.kill();
    ladL.reset(); ladR.reset(); hpL.reset(); hpR.reset();
    fade = 1.f;
}

void Voice::start (int n, float v, const Values& p, const Shared& sh, float glideFrom, bool fromZero, uint32_t seed)
{
    const bool wasActive = active;
    active = gate = true;
    sustained = stealing = false;
    stealNote = -1;
    note = n;
    vel = v;
    target = (float) n;
    pitch = (p[GLIDE] > 0.001f && glideFrom >= 0) ? glideFrom : (float) n;
    rng.s = seed * 2654435761u + 12345u;
    if (rng.s == 0) rng.s = 1;

    layers = std::max (1, std::min (4, (int) std::lround (p[UNI])));
    const bool randomPhase = layers > 1 || p[DERIVA] > 0.001f;
    for (int i = 0; i < layers; ++i)
    {
        auto& L = layer[i];
        if (fromZero || ! wasActive)
        {
            L.p1 = randomPhase ? rng.uni() : 0.0;
            L.p2 = randomPhase ? rng.uni() : 0.0;
            for (auto& o : L.op) o = 0;
            L.fb1 = L.fb2 = 0;
            L.drift = L.driftTarget = rng.next();
        }
        const float pos = layers == 1 ? 0.f : -1.f + 2.f * (float) i / (float) (layers - 1);
        L.det = pos;                                    // in unita' di UDET (vedi control)
        const float pan = pos * p[USPREAD];
        const float ang = (pan + 1.f) * .78539816f;
        L.gl = std::cos (ang) * 1.41421356f;
        L.gr = std::sin (ang) * 1.41421356f;
        L.driftCount = 0;
    }
    if (fromZero || ! wasActive)
    {
        subPhase = 0;
        aenv.out = fenv.out = menv.out = 0;
        ladL.reset(); ladR.reset(); hpL.reset(); hpR.reset();
        voiceDrift = voiceDriftTarget = rng.next();
        noiseLp = 0;
        satU[0] = satU[1] = 0; satF[0] = satF[1] = 0;
    }
    const float attScale = 1.f - p[VATT] * vel * .9f;      // tasto forte: attacco piu' rapido
    aenv.set (p[AA] * attScale, p[AD], p[AS], p[AR], sh.sr); aenv.gateOn();
    fenv.set (p[FA] * attScale, p[FD], p[FS], p[FR], sh.sr); fenv.gateOn();
    menv.set (p[MA], p[MD], p[MS], p[MR], sh.sr); menv.gateOn();
    spec.n = 0;
    if (imprint != nullptr && imprint->valid() && p[MSPEC] > 0.001f)
    {
        spec.prepare (*imprint, n, v, p, sh.sr, seed);
        noiseBp.reset();
    }
    if (p[LDELAY] > 0.005f) { lfoFade = 0; lfoFadeStep = (float) controlStep / (float) (p[LDELAY] * sh.sr); }
    else { lfoFade = 1; lfoFadeStep = 1; }
    fade = 1.f;
    ctl = 0;
    fmIdx = -1;     // al primo passo di controllo prende subito il valore, senza rampa
}

void Voice::legatoTo (int n, float v)
{
    note = n;
    vel = v;
    target = (float) n;
    gate = true;
    sustained = false;
}

void Voice::control (const Values& p, const Shared& sh) noexcept
{
    const double sr = sh.sr;
    // glide
    if (p[GLIDE] > 0.001f)
    {
        const float c = std::exp (-(float) controlStep / (p[GLIDE] * .4f * (float) sr));
        pitch = target + (pitch - target) * c;
    }
    else pitch = target;

    // inviluppi: i tempi seguono le manopole anche durante la nota
    const float attScale = 1.f - p[VATT] * vel * .9f;
    aenv.set (p[AA] * attScale, p[AD], p[AS], p[AR], sr);
    fenv.set (p[FA] * attScale, p[FD], p[FS], p[FR], sr);
    menv.set (p[MA], p[MD], p[MS], p[MR], sr);

    lfoFade = std::min (1.f, lfoFade + lfoFadeStep);
    const float lfo = sh.lfo * lfoFade;
    const float deriva = p[DERIVA];

    // deriva lenta della voce (filtro) e degli strati (intonazione)
    voiceDrift += (voiceDriftTarget - voiceDrift) * .002f;
    if (rng.uni() < .004f) voiceDriftTarget = rng.next();

    const float vib = lfo * (p[LPITCH] * p[LPITCH] * 2.f) + sh.lfo * sh.wheel * .45f;
    const float base = pitch + sh.bendSemis * p[BEND] + vib;
    const float n1 = base + 12.f * p[O1OCT];
    const float n2 = base + 12.f * p[O2OCT] + p[O2SEMI] + p[O2FINE] * .01f;
    const float nf = base + 12.f * p[FMOCT];
    const double nyq = .45 * sr;

    for (int i = 0; i < layers; ++i)
    {
        auto& L = layer[i];
        L.drift += (L.driftTarget - L.drift) * .003f;
        if (++L.driftCount > 600) { L.driftCount = 0; L.driftTarget = rng.next(); }
        const float off = L.det * p[UDET] * .28f + L.drift * deriva * .09f;   // semitoni: unisono fino a 28 cent, deriva fino a 9
        inc1[i] = std::min (semisToHz (n1 + off) / sr, .45);
        inc2[i] = std::min (semisToHz (n2 + off * 1.1f) / sr, .45);
        const double ff = semisToHz (nf + off);
        for (int k = 0; k < 4; ++k)
        {
            const double f = ff * sh.ratio[k];
            incOp[i][k] = f < nyq ? f / sr : -1.0;     // oltre Nyquist l'operatore tace
        }
    }
    incSub = semisToHz (base + 12.f * p[O1OCT] - 12.f) / sr;

    w1 = clampf (p[O1WAVE] + p[LWAVE] * lfo * .5f, 0.f, 1.f);
    w2 = clampf (p[O2WAVE] - p[LWAVE] * lfo * .5f, 0.f, 1.f);

    // indice FM: inviluppo FM, dinamica, LFO, e meno brillante salendo (come un pianoforte elettrico)
    const float keyScale = clampf (std::exp2 (-((float) note - 60.f) / 40.f), .35f, 1.5f);
    const float next = menv.out * (1.f - p[MVEL] + p[MVEL] * vel) * (1.f + p[LFM] * lfo) * keyScale;
    fmIdxNext = std::max (0.f, next);
    if (fmIdx < 0) fmIdx = fmIdxNext;

    // filtro
    // TOCCO: piano chiude l'inviluppo del filtro, forte lo apre fino al doppio
    const float fenvAmt = p[FENV] * (1.f + p[VFENV] * (2.f * vel - 1.f));
    float oct = std::log2 (p[CUT]) + fenvAmt * fenv.out * 7.f + p[FKEY] * ((float) note - 60.f) / 12.f
              + p[LCUT] * lfo * 3.f + p[FVEL] * (vel - .55f) * 4.f + sh.after * 1.5f + voiceDrift * deriva * .2f + sh.breath * 1.2f;
    const float fc = clampf (std::exp2 (oct), 20.f, std::min (20000.f, (float) (.42 * sr)));
    gCut = std::tan (3.14159265f * fc / (float) sr);
    kRes = std::min (4.1f, std::pow (p[RES], .85f) * 4.1f + p[VRES] * vel * vel * 2.6f);   // forte: piu' acido
    gHp = std::tan (3.14159265f * clampf (p[HPF], 10.f, 4000.f) / (float) sr);

    ampVel = (1.f - p[AVEL] + p[AVEL] * vel) * (1.f + .25f * sh.breath);
    if (spec.n > 0) spec.control (base, sr, controlStep);
}

void Voice::render (float* outL, float* outR, int n, const Values& p, const Shared& sh) noexcept
{
    const auto& S = sine();
    const Alg& alg = algs[std::max (0, std::min (7, (int) std::lround (p[FMALG])))];
    int nCar = 0;
    for (int k = 0; k < 4; ++k) if (alg.car & (1 << k)) ++nCar;
    const float carNorm = 1.f / std::sqrt ((float) nCar);
    const float lv[4] = { p[L1], p[L2], p[L3], p[L4] };
    const float fbAmt = p[FMFB] * p[FMFB] * .3f;
    const float mv1 = p[MVCO1], mv2 = p[MVCO2], mfm = p[MFM] * 1.2f, msub = p[MSUB], mnoise = p[MNOISE] * .6f, mspec = p[MSPEC] * 1.6f;
    const float c = p[CALORE];
    // CALORE, piu' spinto dal tocco: forte satura di piu' e prende corpo (armoniche pari dalla polarizzazione)
    const float vd = p[VDRIVE] * vel * vel;
    const float base = 1.f + 3.5f * c * c, drive = base + 5.f * vd;
    const float bias = .22f * c + .12f * vd, tb = fastTanh (bias);
    const float dNorm = 1.f / std::sqrt (base) * std::pow (base / drive, .35f);   // compensa solo in parte: il colpo forte e' anche piu' pieno
    const bool hpOn = p[HPF] > 21.f;
    const float fadeStep = 1.f / (float) (.003 * sh.sr);
    const float layerNorm = 1.f / std::sqrt ((float) layers);

    for (int s = 0; s < n; ++s)
    {
        if (ctl == 0)
        {
            control (p, sh);
            fmIdx = fmIdxNext;     // valore di partenza della rampa sotto
        }
        const float idxNow = fmIdx + (fmIdxNext - fmIdx) * (float) ctl / (float) controlStep;
        if (++ctl >= controlStep) ctl = 0;
        float modLvl[4];
        for (int k = 0; k < 4; ++k) modLvl[k] = lv[k] * lv[k] * 2.f * idxNow;

        float L = 0, R = 0;
        for (int i = 0; i < layers; ++i)
        {
            auto& ly = layer[i];
            const float o1 = vco (ly.p1, inc1[i], w1);
            const float o2 = vco (ly.p2, inc2[i], w2);
            float out[4] = { 0, 0, 0, 0 };
            float fm = 0;
            for (int k = 3; k >= 0; --k)
            {
                if (incOp[i][k] < 0) { out[k] = 0; continue; }
                float mod = 0;
                const uint8_t m = alg.mod[k];
                for (int j = k + 1; j < 4; ++j) if (m & (1 << j)) mod += out[j] * modLvl[j];
                if (k == 3) mod += fbAmt * (ly.fb1 + ly.fb2);
                out[k] = S (ly.op[k] + (double) mod);
                ly.op[k] += incOp[i][k];
                if (ly.op[k] >= 1.0) ly.op[k] -= 1.0;
                if (alg.car & (1 << k)) fm += out[k] * lv[k];
            }
            ly.fb2 = ly.fb1; ly.fb1 = out[3];
            const float v = mv1 * o1 + mv2 * o2 + mfm * fm * carNorm;
            L += v * ly.gl;
            R += v * ly.gr;
        }
        L *= layerNorm; R *= layerNorm;

        // sub (seno arrotondato un'ottava sotto il VCO1) e rumore: al centro, mono
        const float sub = fastTanh (2.2f * S (subPhase)) * 1.025f;
        subPhase += incSub; if (subPhase >= 1.0) subPhase -= 1.0;
        noiseLp += (rng.next() - noiseLp) * .35f;
        const float centre = msub * sub + mnoise * noiseLp;
        L += centre; R += centre;

        // SPECTRUM: armoniche dell'impronta, rumore d'attacco e fiato in banda
        if (spec.n > 0)
        {
            float sl = 0, sr2 = 0;
            const int np = spec.n;
            for (int k = 0; k < np; ++k)
            {
                const float cc = spec.c[k], ss = spec.s[k];
                spec.c[k] = cc * spec.cw[k] - ss * spec.sw[k];
                spec.s[k] = cc * spec.sw[k] + ss * spec.cw[k];
                spec.g[k] += spec.gStep[k];
                const float o = spec.s[k] * spec.g[k];
                sl += o * spec.pl[k]; sr2 += o * spec.pr[k];
            }
            float nz = 0;
            if (spec.noiseLevel > 0 || spec.breath > 0)
            {
                spec.noiseEnv *= spec.noiseMul;
                const float amt = spec.noiseLevel * spec.noiseEnv + spec.breath * spec.level;   // il fiato segue le armoniche
                nz = noiseBp.lp (rng.next(), spec.noiseG, 1.2f) * amt;   // passa-basso morbido intorno al centro misurato
            }
            L += (sl + nz) * mspec; R += (sr2 + nz) * mspec;
        }

        // CALORE: saturazione morbida e un po' asimmetrica (armoniche pari)
        L = (tanhAdaa (drive * L * .8f + bias, satU[0], satF[0]) - tb) * dNorm;
        R = (tanhAdaa (drive * R * .8f + bias, satU[1], satF[1]) - tb) * dNorm;

        if (hpOn) { L = hpL.hp (L, gHp, 1.4142f); R = hpR.hp (R, gHp, 1.4142f); }
        L = ladL.process (L, gCut, kRes);
        R = ladR.process (R, gCut, kRes);

        const float a = aenv.tick() * ampVel;
        fenv.tick(); menv.tick();
        float g = a * .28f;
        if (stealing)
        {
            fade -= fadeStep;
            if (fade <= 0.f)
            {
                const int nn = stealNote; const float vv = stealVel; const bool off = stealOff;
                start (nn, vv, p, sh, pitch, true, rng.s);
                if (off) release();
                g = 0;
            }
            else g *= fade;
        }
        outL[s] += L * g;
        outR[s] += R * g;
        if (! aenv.active() && ! stealing) { kill(); return; }
    }
}

// ================================================================================================ chorus
void Chorus::prepare (double s)
{
    sr = s;
    for (auto& d : dl) d.init ((int) (0.02 * sr));
    reset();
}

void Chorus::reset() noexcept
{
    for (auto& d : dl) d.clear();
    lp1[0] = lp1[1] = lp2[0] = lp2[1] = hpState[0] = hpState[1] = 0;
    ph1 = ph2 = 0; mixSm = 0;
}

void Chorus::process (float* L, float* R, int n, int mode) noexcept
{
    const float target = mode > 0 ? 1.f : 0.f;
    if (target == 0.f && mixSm < 1.0e-4f) { mixSm = 0; return; }
    const float bbd = 1.f - std::exp (-twoPi * 9000.f / (float) sr);
    const float hpC = 1.f - std::exp (-twoPi * 160.f / (float) sr);
    const float centre = .0035f * (float) sr;
    float depth = .0016f;
    if (mode == 2) depth = .0021f; else if (mode == 3) depth = .0026f;
    depth *= (float) sr;
    auto tri = [] (double ph) { return (float) (ph < .5 ? 4 * ph - 1 : 3 - 4 * ph); };
    float* ch[2] = { L, R };
    for (int i = 0; i < n; ++i)
    {
        mixSm += (target - mixSm) * .002f;
        ph1 += .4 / sr; if (ph1 >= 1) ph1 -= 1;     // I: 0,4 Hz
        ph2 += .6 / sr; if (ph2 >= 1) ph2 -= 1;     // II: 0,6 Hz
        float m;
        if (mode == 1) m = tri (ph1);
        else if (mode == 2) m = tri (ph2);
        else m = .55f * tri (ph1) + .45f * tri (ph2);
        for (int c = 0; c < 2; ++c)
        {
            const float x = ch[c][i];
            hpState[c] += (x - hpState[c]) * hpC;      // i bassi non entrano nel chorus
            dl[c].write (x - hpState[c]);
            const float d = centre + depth * (c == 0 ? m : -m);
            float w = dl[c].read (d);
            lp1[c] += (w - lp1[c]) * bbd; lp2[c] += (lp1[c] - lp2[c]) * bbd;
            ch[c][i] = x + lp2[c] * .75f * mixSm;
        }
    }
}

// ================================================================================================ spazio
namespace { constexpr float lineMs[8] = { 29.7f, 34.1f, 38.9f, 43.3f, 47.9f, 53.3f, 59.1f, 66.7f }; }

void Spazio::prepare (double s)
{
    sr = s;
    for (int i = 0; i < 8; ++i) line[i].init ((int) (lineMs[i] * .001 * 1.8 * sr) + 32);
    pre.init ((int) (.05 * sr));
    reset();
}

void Spazio::reset() noexcept
{
    for (auto& l : line) l.clear();
    pre.clear();
    for (auto& d : damp) d = 0;
    hpIn = 0; mixSm = 0; sizeSm = -1;
}

void Spazio::process (float* L, float* R, int n, float mix, float size) noexcept
{
    if (mix < 1.0e-4f && mixSm < 1.0e-4f)
    {
        if (mixSm > 0.f) reset();       // svuota la coda per non farla ricomparire alla riaccensione
        return;
    }
    if (sizeSm < 0) sizeSm = size;
    sizeSm += (size - sizeSm) * std::min (1.f, (float) n / (float) (.08 * sr));
    const float factor = .45f + 1.3f * sizeSm;
    const float t60 = .8f + 7.5f * std::pow (sizeSm, 1.5f);
    float len[8], g[8];
    for (int i = 0; i < 8; ++i)
    {
        len[i] = lineMs[i] * .001f * factor * (float) sr;
        g[i] = std::pow (10.f, -3.f * len[i] / (t60 * (float) sr));
    }
    const float dc = 1.f - std::exp (-twoPi * (9000.f - 5000.f * sizeSm) / (float) sr);
    const float hpC = 1.f - std::exp (-twoPi * 180.f / (float) sr);
    const float preLen = .018f * (float) sr;
    static constexpr float sign[8] = { 1, -1, 1, -1, -1, 1, -1, 1 };
    for (int i = 0; i < n; ++i)
    {
        mixSm += (mix - mixSm) * .001f;
        const float in = (L[i] + R[i]) * .5f;
        hpIn += (in - hpIn) * hpC;                  // sotto i 180 Hz niente riverbero: bassi puliti
        pre.write (in - hpIn);
        const float xd = pre.read (preLen);
        modPh[0] += .31 / sr; if (modPh[0] >= 1) modPh[0] -= 1;
        modPh[1] += .47 / sr; if (modPh[1] >= 1) modPh[1] -= 1;
        float d[8], sum = 0;
        for (int k = 0; k < 8; ++k)
        {
            float l = len[k];
            if (k == 0) l += 6.f * std::sin (twoPi * (float) modPh[0]);
            if (k == 5) l += 6.f * std::sin (twoPi * (float) modPh[1]);
            const float y = line[k].read (l);
            damp[k] += (y - damp[k]) * dc;
            d[k] = damp[k] * g[k];
            sum += d[k];
        }
        sum *= .25f;
        for (int k = 0; k < 8; ++k) line[k].write (d[k] - sum + xd * sign[k] * .35f);
        const float oL = (d[0] - d[2] + d[4] - d[6]) * .6f;
        const float oR = (d[1] - d[3] + d[5] - d[7]) * .6f;
        L[i] += oL * mixSm;
        R[i] += oR * mixSm;
    }
}

// ================================================================================================ motore
void Engine::prepare (double sampleRate, bool allowOversampling)
{
    sr = sampleRate;
    os = allowOversampling && sr < 60000 ? 2 : 1;
    shared.sr = sr * os;
    // filtro di decimazione: 95 coefficienti, finestra di Kaiser (beta 8), taglio a 0,225 della frequenza interna
    fir.clear();
    if (os == 2)
    {
        const int N = 95;
        const double fc = .225, beta = 8.0, i0b = besselI0 (beta);
        double sum = 0;
        for (int i = 0; i < N; ++i)
        {
            const double m = i - (N - 1) / 2.0;
            const double sinc = m == 0 ? 2 * fc : std::sin (2 * M_PI * fc * m) / (M_PI * m);
            const double r = 2.0 * i / (N - 1) - 1.0;
            const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / i0b;
            fir.push_back ((float) (sinc * w));
            sum += sinc * w;
        }
        for (auto& f : fir) f = (float) (f / sum);
    }
    chorus.prepare (sr);
    spazio.prepare (sr);
    panic();
}

int Engine::activeVoices() const noexcept
{
    int c = 0;
    for (auto& v : voices) if (v.active) ++c;
    return c;
}

void Engine::startVoice (Voice& v, int note, float vel) noexcept
{
    v.imprint = imprint;
    seed = seed * 1664525u + 1013904223u;
    v.age = ++counter;
    if (v.active && v.note != note)
    {
        v.beginSteal (note, vel);       // dissolvenza di 3 ms, poi parte la nuova nota: niente clic
        return;
    }
    v.start (note, vel, vals, shared, lastPitch, ! v.active, seed);
}

void Engine::noteOn (int note, float velocity) noexcept
{
    // CURVA: a sinistra basta un tocco leggero, a destra bisogna picchiare (0,5 = curva di sempre)
    const float vel = std::pow (clampf (velocity, 0.f, 1.f), .8f * std::exp2 ((vals[VCURVE] - .5f) * 3.f));
    lastVelocity = vel;
    if (vals[MODE] > .5f)       // MONO: legato con glide, ultima nota
    {
        monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
        monoStack.push_back (note);
        auto& v = voices[0];
        for (int i = 1; i < numVoices; ++i) if (voices[i].active && voices[i].gate) voices[i].release();
        if (v.active && v.gate && ! v.isStealing()) v.legatoTo (note, vel);
        else { v.imprint = imprint; v.age = ++counter; seed = seed * 1664525u + 1013904223u; v.start (note, vel, vals, shared, lastPitch, ! v.active, seed); }
        lastPitch = (float) note;
        return;
    }
    Voice* chosen = nullptr;
    for (auto& v : voices) if (v.active && v.note == note && ! v.isStealing()) { chosen = &v; break; }   // stessa nota: riparte da dove e'
    if (chosen == nullptr) for (auto& v : voices) if (! v.active) { chosen = &v; break; }
    if (chosen == nullptr)
    {
        // la piu' debole tra quelle rilasciate, altrimenti la piu' vecchia
        float best = 1e9f;
        for (auto& v : voices) if (! v.gate && ! v.isStealing() && v.level() < best) { best = v.level(); chosen = &v; }
        if (chosen == nullptr)
        {
            uint64_t oldest = UINT64_MAX;
            for (auto& v : voices) if (! v.isStealing() && v.age < oldest) { oldest = v.age; chosen = &v; }
        }
        if (chosen == nullptr) chosen = &voices[0];
    }
    startVoice (*chosen, note, vel);
    lastPitch = (float) note;
}

void Engine::noteOff (int note) noexcept
{
    if (vals[MODE] > .5f)
    {
        monoStack.erase (std::remove (monoStack.begin(), monoStack.end(), note), monoStack.end());
        auto& v = voices[0];
        if (! v.active || v.note != note) return;
        if (! monoStack.empty()) { v.legatoTo (monoStack.back(), v.vel); lastPitch = (float) monoStack.back(); }
        else if (pedal) v.sustained = true;
        else v.release();
        return;
    }
    for (auto& v : voices)
    {
        if (v.isStealing() && v.stealNote == note) { v.stealOff = true; continue; }
        if (v.active && v.gate && v.note == note && ! v.isStealing())
        {
            if (pedal) v.sustained = true;
            else v.release();
        }
    }
}

void Engine::sustain (bool down) noexcept
{
    pedal = down;
    if (! down)
        for (auto& v : voices)
            if (v.sustained) { v.sustained = false; v.release(); }
}

void Engine::allNotesOff() noexcept
{
    pedal = false;
    monoStack.clear();
    for (auto& v : voices) { v.sustained = false; if (v.active) v.release(); if (v.isStealing()) v.stealOff = true; }
}

void Engine::panic() noexcept
{
    for (auto& v : voices) v.kill();
    monoStack.clear();
    pedal = false;
    shared.bendSemis = shared.wheel = shared.after = shared.breath = 0;
    lfoPh = 0; lfoHeld = lfoA = lfoB = lfoSmooth = 0;
    std::fill (std::begin (histL), std::end (histL), 0.f);
    std::fill (std::begin (histR), std::end (histR), 0.f);
    histPos = 0;
    chorus.reset();
    spazio.reset();
    bassS.reset(); bassS2.reset();
    dcxL = dcyL = dcxR = dcyR = 0;
    lastPitch = -1;
    seed = 1; counter = 0; lfoRng.s = 0x9e3779b9u;   // dopo un PANIC il motore riparte sempre uguale
}

float Engine::stepLfo (int n) noexcept
{
    const double inc = (double) vals[LRATE] * n / sr;
    lfoPh += inc;
    bool wrapped = false;
    if (lfoPh >= 1.0) { lfoPh -= std::floor (lfoPh); wrapped = true; }
    const float t = (float) lfoPh;
    float v = 0;
    switch ((int) std::lround (vals[LSHAPE]))
    {
        case 0: v = 1.f - 4.f * std::abs (t - .5f); break;
        case 1: v = std::sin (twoPi * t); break;
        case 2: v = 1.f - 2.f * t; break;
        case 3: v = t < .5f ? 1.f : -1.f; break;
        case 4: if (wrapped) lfoHeld = lfoRng.next(); v = lfoHeld; break;
        default:                                    // DERIVA: casuale liscio
            if (wrapped) { lfoA = lfoB; lfoB = lfoRng.next(); }
            v = lfoA + (lfoB - lfoA) * (.5f - .5f * std::cos (3.14159265f * t));
            break;
    }
    // quadra e S&H arrotondate di poco: niente scatti udibili sul filtro
    lfoSmooth += (v - lfoSmooth) * std::min (1.f, (float) n / (float) (.002 * sr));
    return lfoSmooth;
}

void Engine::render (float* outL, float* outR, int n) noexcept
{
    for (int k = 0; k < 4; ++k)
        shared.ratio[k] = ratios[std::max (0, std::min (15, (int) std::lround (vals[(size_t) (R1 + k)])))];

    int done = 0;
    while (done < n)
    {
        const int chunk = std::min (maxChunk, n - done);
        const int m = chunk * os;
        std::fill (busL, busL + m, 0.f);
        std::fill (busR, busR + m, 0.f);
        shared.lfo = stepLfo (chunk);
        for (auto& v : voices)
            if (v.active) v.render (busL, busR, m, vals, shared);

        float* L = outL + done;
        float* R = outR + done;
        if (os == 2)
        {
            const int N = (int) fir.size();
            for (int i = 0; i < chunk; ++i)
            {
                for (int j = 0; j < 2; ++j)
                {
                    histPos = (histPos + 127) & 127;      // all'indietro: hist[histPos] e' il piu' recente
                    histL[histPos] = histL[histPos + 128] = busL[2 * i + j];
                    histR[histPos] = histR[histPos + 128] = busR[2 * i + j];
                }
                float aL = 0, aR = 0;
                const float* hl = histL + histPos;
                const float* hr = histR + histPos;
                for (int k = 0; k < N; ++k) { aL += fir[(size_t) k] * hl[k]; aR += fir[(size_t) k] * hr[k]; }
                L[i] = aL; R[i] = aR;
            }
        }
        else
        {
            std::copy (busL, busL + chunk, L);
            std::copy (busR, busR + chunk, R);
        }

        chorus.process (L, R, chunk, (int) std::lround (vals[CHORUS]));
        spazio.process (L, R, chunk, vals[SPAZIO] * .8f, vals[SIZE]);

        // bassi in mono: il lato (L - R) passa da un passa-alto, il centro resta intatto
        static constexpr float bassHz[5] = { 0, 60, 100, 150, 200 };
        const float bf = bassHz[std::max (0, std::min (4, (int) std::lround (vals[BASSMONO])))];
        const float gB = bf > 0 ? std::tan (3.14159265f * bf / (float) sr) : 0.f;
        const float rDc = 1.f - twoPi * 4.f / (float) sr;
        const float volT = vals[VOLUME] * vals[VOLUME] * 2.f;
        if (volSm < 0) volSm = volT;
        for (int i = 0; i < chunk; ++i)
        {
            float l = L[i], r = R[i];
            if (bf > 0)
            {
                const float mid = (l + r) * .5f;
                const float side = bassS2.hp (bassS.hp ((l - r) * .5f, gB, 1.4142f), gB, 1.4142f);   // 24 dB/ottava
                l = mid + side; r = mid - side;
            }
            const float yl = l - dcxL + rDc * dcyL; dcxL = l; dcyL = yl;
            const float yr = r - dcxR + rDc * dcyR; dcxR = r; dcyR = yr;
            volSm += (volT - volSm) * .001f;
            L[i] = yl * volSm;
            R[i] = yr * volSm;
        }
        done += chunk;
    }
}
}
