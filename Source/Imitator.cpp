#include "Imitator.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <numeric>
#include <random>
#include <thread>
#include <cstdio>

namespace n91
{
namespace
{
using cf = std::complex<float>;
constexpr double twoPiD = 6.283185307179586;

// ------------------------------------------------------------------------------------------------ FFT
void fft (std::vector<cf>& a)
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
        const double ang = -twoPiD / (double) len;
        const cf wl ((float) std::cos (ang), (float) std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            cf w (1, 0);
            for (size_t j = 0; j < len / 2; ++j)
            {
                const cf u = a[i + j], b = a[i + j + len / 2];
                const cf v (b.real() * w.real() - b.imag() * w.imag(), b.real() * w.imag() + b.imag() * w.real());
                a[i + j] = u + v; a[i + j + len / 2] = u - v;
                w = cf (w.real() * wl.real() - w.imag() * wl.imag(), w.real() * wl.imag() + w.imag() * wl.real());
            }
        }
    }
}

size_t pow2 (size_t n) { size_t p = 1; while (p < n) p <<= 1; return p; }

double blackmanHarris (size_t i, size_t N)
{
    const double x = twoPiD * (double) i / (double) (N - 1);
    return .35875 - .48829 * std::cos (x) + .14128 * std::cos (2 * x) - .01168 * std::cos (3 * x);
}

// spettro di potenza di un tratto (finestra Blackman-Harris, zero padding)
std::vector<float> powerSpectrum (const float* x, size_t len, size_t N)
{
    std::vector<cf> a (N, cf (0, 0));
    for (size_t i = 0; i < len && i < N; ++i) a[i] = cf ((float) (x[i] * blackmanHarris (i, len)), 0);
    fft (a);
    std::vector<float> p (N / 2);
    for (size_t i = 0; i < N / 2; ++i) p[i] = (a[i].real() * a[i].real() + a[i].imag() * a[i].imag());
    return p;
}

// picco vicino a una frequenza: interpolazione parabolica sui dB; restituisce frequenza e ampiezza (lineare)
bool findPeak (const std::vector<float>& P, double binHz, double f, double tol, double& fOut, double& aOut)
{
    const int lo = std::max (1, (int) std::floor ((f - tol) / binHz)), hi = std::min ((int) P.size() - 2, (int) std::ceil ((f + tol) / binHz));
    if (hi <= lo) return false;
    int best = lo;
    for (int i = lo; i <= hi; ++i) if (P[(size_t) i] > P[(size_t) best]) best = i;
    if (best == lo || best == hi) return false;     // nessun massimo vero nella finestra
    const double a = 10 * std::log10 (P[(size_t) best - 1] + 1e-30), b = 10 * std::log10 (P[(size_t) best] + 1e-30), c = 10 * std::log10 (P[(size_t) best + 1] + 1e-30);
    const double den = a - 2 * b + c;
    const double d = std::fabs (den) > 1e-12 ? .5 * (a - c) / den : 0;
    fOut = ((double) best + d) * binHz;
    aOut = std::pow (10.0, (b - .25 * (a - c) * d) / 20.0);
    return true;
}

// YIN: frequenza fondamentale di un tratto (0 se non trovata)
double yin (const float* x, size_t len, double sr)
{
    const int minLag = std::max (2, (int) (sr / 2200.0)), maxLag = std::min ((int) (len / 2), (int) (sr / 25.0));
    if (maxLag <= minLag + 2) return 0;
    const int W = (int) len - maxLag;
    std::vector<double> d ((size_t) maxLag + 1, 0.0);
    for (int tau = 1; tau <= maxLag; ++tau)
    {
        double s = 0;
        for (int i = 0; i < W; ++i) { const double v = x[i] - x[i + tau]; s += v * v; }
        d[(size_t) tau] = s;
    }
    std::vector<double> cm ((size_t) maxLag + 1, 1.0);
    double run = 0;
    for (int tau = 1; tau <= maxLag; ++tau) { run += d[(size_t) tau]; cm[(size_t) tau] = run > 0 ? d[(size_t) tau] * tau / run : 1.0; }
    int best = -1;
    for (int tau = minLag; tau < maxLag; ++tau)
        if (cm[(size_t) tau] < .15)
        {
            while (tau + 1 < maxLag && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
            best = tau; break;
        }
    if (best < 0)
    {
        double mn = 1e9;
        for (int tau = minLag; tau < maxLag; ++tau) if (cm[(size_t) tau] < mn) { mn = cm[(size_t) tau]; best = tau; }
        if (mn > .45) return 0;      // troppo rumoroso: niente altezza
    }
    double t = best;
    if (best > 1 && best < maxLag)
    {
        const double a = cm[(size_t) best - 1], b = cm[(size_t) best], c = cm[(size_t) best + 1], den = a - 2 * b + c;
        if (std::fabs (den) > 1e-12) t += .5 * (a - c) / den;
    }
    return sr / t;
}

// regressione lineare: pendenza e intercetta di y su x
void linreg (const std::vector<double>& xs, const std::vector<double>& ys, double& slope, double& icpt)
{
    const size_t n = xs.size();
    if (n < 2) { slope = 0; icpt = n ? ys[0] : 0; return; }
    const double mx = std::accumulate (xs.begin(), xs.end(), 0.0) / (double) n, my = std::accumulate (ys.begin(), ys.end(), 0.0) / (double) n;
    double sxy = 0, sxx = 0;
    for (size_t i = 0; i < n; ++i) { sxy += (xs[i] - mx) * (ys[i] - my); sxx += (xs[i] - mx) * (xs[i] - mx); }
    slope = sxx > 0 ? sxy / sxx : 0;
    icpt = my - slope * mx;
}

float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
}

// ================================================================================================ confronto
namespace
{
// piano di calcolo dello spettrogramma mel, preparato una volta per filo e per frequenza
struct MelPlan
{
    size_t N = 0; double sr = 0;
    std::vector<cf> tw;
    std::vector<uint32_t> rev;
    std::vector<float> win;
    std::vector<std::vector<std::pair<int, float>>> bank;

    void build (size_t n, double rate)
    {
        N = n; sr = rate;
        tw.resize (N / 2);
        for (size_t i = 0; i < N / 2; ++i) tw[i] = cf ((float) std::cos (-twoPiD * (double) i / (double) N), (float) std::sin (-twoPiD * (double) i / (double) N));
        rev.resize (N);
        int bits = 0; while (((size_t) 1 << bits) < N) ++bits;
        for (size_t i = 0; i < N; ++i) { uint32_t r = 0; for (int b = 0; b < bits; ++b) if (i & ((size_t) 1 << b)) r |= 1u << (bits - 1 - b); rev[i] = r; }
        win.resize (N);
        for (size_t i = 0; i < N; ++i) win[i] = (float) (.5 - .5 * std::cos (twoPiD * (double) i / (double) N));
        constexpr int bands = 40;
        auto mel = [] (double f) { return 2595.0 * std::log10 (1.0 + f / 700.0); };
        auto imel = [] (double m) { return 700.0 * (std::pow (10.0, m / 2595.0) - 1.0); };
        const double fHi = std::min (16000.0, sr * .5), m0 = mel (30.0), m1 = mel (fHi);
        std::vector<double> edges (bands + 2);
        for (int i = 0; i < bands + 2; ++i) edges[(size_t) i] = imel (m0 + (m1 - m0) * i / (bands + 1)) * (double) N / sr;
        bank.assign (bands, {});
        for (int b = 0; b < bands; ++b)
        {
            const double lo = edges[(size_t) b], c = edges[(size_t) b + 1], hi = edges[(size_t) b + 2];
            for (int k = std::max (1, (int) std::ceil (lo)); k <= (int) hi && k < (int) N / 2; ++k)
            {
                const double wgt = k < c ? (k - lo) / std::max (1e-9, c - lo) : (hi - k) / std::max (1e-9, hi - c);
                if (wgt > 0) bank[(size_t) b].push_back ({ k, (float) wgt });
            }
            if (bank[(size_t) b].empty()) bank[(size_t) b].push_back ({ std::min ((int) N / 2 - 1, std::max (1, (int) std::lround (c))), 1.f });
        }
    }

    void fftInPlace (std::vector<cf>& a) const
    {
        for (size_t i = 0; i < N; ++i) if (i < rev[i]) std::swap (a[i], a[rev[i]]);
        for (size_t len = 2; len <= N; len <<= 1)
        {
            const size_t step = N / len, half = len / 2;
            for (size_t i = 0; i < N; i += len)
                for (size_t j = 0; j < half; ++j)
                {
                    const cf u = a[i + j], b = a[i + j + half], w = tw[j * step];
                    const cf v (b.real() * w.real() - b.imag() * w.imag(), b.real() * w.imag() + b.imag() * w.real());   // senza i controlli lenti di std::complex
                    a[i + j] = u + v; a[i + j + half] = u - v;
                }
        }
    }
};
}

std::vector<float> melFeatures (const float* x, int n, double sr, int& frames)
{
    constexpr int bands = 40;
    thread_local MelPlan plan;
    const size_t N = pow2 ((size_t) (.032 * sr));     // 2048 punti a 44,1 e 48 kHz
    if (plan.N != N || plan.sr != sr) plan.build (N, sr);
    const int hop = (int) std::lround (.010 * sr);
    frames = std::max (0, (n - (int) N) / hop + 1);
    std::vector<float> out ((size_t) frames * bands, -100.f);
    std::vector<cf> a (N);
    std::vector<float> pw[2] { std::vector<float> (N / 2), std::vector<float> (N / 2) };
    // due finestre reali alla volta: una nella parte reale, l'altra nella immaginaria
    for (int f = 0; f < frames; f += 2)
    {
        const bool two = f + 1 < frames;
        const float* s0 = x + (size_t) f * (size_t) hop;
        const float* s1 = two ? s0 + hop : s0;
        for (size_t i = 0; i < N; ++i) a[i] = cf (s0[i] * plan.win[i], two ? s1[i] * plan.win[i] : 0.f);
        plan.fftInPlace (a);
        for (size_t k = 0; k < N / 2; ++k)
        {
            const cf X = a[k], Y = a[(N - k) & (N - 1)];
            const float ar = .5f * (X.real() + Y.real()), ai = .5f * (X.imag() - Y.imag());   // prima finestra
            const float br = .5f * (X.imag() + Y.imag()), bi = .5f * (Y.real() - X.real());   // seconda finestra
            pw[0][k] = ar * ar + ai * ai;
            pw[1][k] = br * br + bi * bi;
        }
        for (int q = 0; q < (two ? 2 : 1); ++q)
            for (int b = 0; b < bands; ++b)
            {
                double e = 0;
                for (auto& [k, wgt] : plan.bank[(size_t) b]) e += wgt * pw[q][(size_t) k];
                out[(size_t) (f + q) * bands + (size_t) b] = (float) (10.0 * std::log10 (e / (double) N + 1e-12));
            }
    }
    return out;
}

int melBandBelow (float hz)
{
    if (hz <= 30.f) return 0;
    auto mel = [] (double f) { return 2595.0 * std::log10 (1.0 + f / 700.0); };
    const double m0 = mel (30.0), m1 = mel (16000.0), step = (m1 - m0) / 41.0;
    // banda b copre [m0 + b*step, m0 + (b+2)*step]: la prima che parte da hz in su
    const int b = (int) std::ceil ((mel (hz) - m0) / step);
    return std::max (0, std::min (39, b));
}

float melDistance (const std::vector<float>& T, int tF, const std::vector<float>& Cand, int cF, float minHz)
{
    constexpr int bands = 40;
    const int F = std::min (tF, cF);
    if (F <= 0) return 99.f;
    const int b0 = melBandBelow (minHz);
    float tMax = -200;
    for (int f = 0; f < F; ++f) for (int b = b0; b < bands; ++b) tMax = std::max (tMax, T[(size_t) (f * bands + b)]);
    // fondo di ogni banda: -70 dB dal massimo, oppure il rumore stazionario della registrazione
    // (il valore piu' basso nel tempo, +3 dB), che non e' dello strumento e non va imitato
    float floorB[bands];
    for (int b = 0; b < bands; ++b)
    {
        float mn = 1e9f;
        for (int f = 0; f < F; ++f) mn = std::min (mn, T[(size_t) (f * bands + b)]);
        floorB[b] = std::max (tMax - 70.f, mn + 3.f);
    }
    // stesso volume: differenza media dove la registrazione e' ben sopra il suo fondo
    double off = 0; int cnt = 0;
    for (int f = 0; f < F; ++f) for (int b = b0; b < bands; ++b)
    {
        const size_t i = (size_t) (f * bands + b);
        if (T[i] > std::max (tMax - 60.f, floorB[b] + 6.f)) { off += T[i] - Cand[i]; ++cnt; }
    }
    off = cnt ? off / cnt : 0;
    double d = 0; int m = 0;
    for (int f = 0; f < F; ++f) for (int b = b0; b < bands; ++b)
    {
        const size_t i = (size_t) (f * bands + b);
        const float floorDb = floorB[b];
        const float t = std::max (T[i], floorDb), c = std::max (Cand[i] + (float) off, floorDb);
        if (t > floorDb || c > floorDb) { d += std::fabs (t - c); ++m; }
    }
    return m ? (float) (d / m) : 99.f;
}

namespace
{
void renderWith (Engine& e, const Values& v0, const Imprint* im, int note, float seconds, float noteOff, std::vector<float>& out)
{
    Values v = v0;
    v[CHORUS] = 0; v[SPAZIO] = 0; v[DERIVA] = 0;
    e.panic();
    e.setValues (v);
    e.setImprint (im);
    e.noteOn (note, 1.f);
    const int total = (int) (seconds * 48000.f), off = noteOff >= 0 ? (int) (noteOff * 48000.f) : -1;
    out.assign ((size_t) total, 0.f);
    float L[256], R[256];
    for (int done = 0; done < total; )
    {
        int n = std::min (256, total - done);
        if (off > done && off < done + n) n = off - done;
        if (done == off) e.noteOff (note);
        e.render (L, R, n);
        for (int i = 0; i < n; ++i) out[(size_t) (done + i)] = .5f * (L[i] + R[i]);
        done += n;
    }
}
}

std::vector<float> renderNote (const Values& v, const Imprint* im, int note, float seconds, float noteOff)
{
    Engine e; e.prepare (48000);
    std::vector<float> out;
    renderWith (e, v, im, note, seconds, noteOff, out);
    return out;
}

// ================================================================================================ analisi
Analysis analyse (const Sound& snd)
{
    Analysis A;
    A.sr = snd.sr;
    const double sr = snd.sr;
    const size_t N0 = snd.L.size();
    if (N0 < (size_t) (.1 * sr)) { A.message = "SUONO TROPPO CORTO"; return A; }
    const bool stereo = snd.R.size() == N0;
    std::vector<float> x (N0);
    for (size_t i = 0; i < N0; ++i) x[i] = stereo ? .5f * (snd.L[i] + snd.R[i]) : snd.L[i];
    double dc = 0; for (float v : x) dc += v; dc /= (double) N0;
    for (auto& v : x) v -= (float) dc;

    // inviluppo a 1 ms e attacco
    const int hop1 = std::max (1, (int) (sr / 1000.0));
    const size_t nf = N0 / (size_t) hop1;
    std::vector<float> env (nf);
    for (size_t f = 0; f < nf; ++f)
    {
        double s = 0;
        for (int i = 0; i < hop1; ++i) { const double v = x[f * (size_t) hop1 + (size_t) i]; s += v * v; }
        env[f] = (float) std::sqrt (s / hop1);
    }
    const float peak = *std::max_element (env.begin(), env.end());
    if (peak < 1e-5f) { A.message = "SILENZIO"; return A; }
    size_t on = 0;
    while (on < nf && env[on] < peak * .05f) ++on;
    size_t back = on;
    while (back > 0 && on - back < 30 && env[back - 1] > peak * .005f) --back;
    const size_t s0 = back * (size_t) hop1;
    size_t endF = nf;
    while (endF > on + 50 && env[endF - 1] < peak * 1e-4f) --endF;
    const size_t len = std::min ((size_t) (8.0 * sr), endF * (size_t) hop1 - s0);
    A.length = (float) (len / sr);
    A.mono.assign (x.begin() + (long) s0, x.begin() + (long) (s0 + len));
    const float* s = A.mono.data();

    // picco globale e inviluppo a 10 ms in dB (per attacco, sostegno e rilascio)
    const int h10 = (int) (sr / 100.0);
    const int n10 = (int) (len / (size_t) h10);
    std::vector<float> e10 ((size_t) n10);
    for (int f = 0; f < n10; ++f)
    {
        double q = 0;
        for (int i = 0; i < h10; ++i) { const double v = s[(size_t) f * (size_t) h10 + (size_t) i]; q += v * v; }
        e10[(size_t) f] = (float) (10 * std::log10 (q / h10 + 1e-20));
    }
    int pk10 = (int) (std::max_element (e10.begin(), e10.begin() + std::min (n10, 300)) - e10.begin());
    A.attack = std::max (.002f, (float) pk10 * .01f);

    // rilascio: dopo un tratto stabile, una caduta ripida
    {
        for (int f = pk10 + 30; f + 5 < n10; ++f)
        {
            if (f + 10 >= n10) break;
            const float before = (e10[(size_t) f] - e10[(size_t) (f - 25)]) / .25f;   // dB/s nei 250 ms prima
            const float after = (e10[(size_t) (f + 10)] - e10[(size_t) f]) / .1f;     // dB/s nei 100 ms dopo
            // la caduta deve continuare: entro 1,5 s almeno 30 dB sotto, senza risalire (non un buco da battimento)
            bool keeps = false;
            for (int g = f + 10; g < std::min (n10, f + 150); ++g)
            {
                if (e10[(size_t) g] > e10[(size_t) f] - 3.f) break;
                if (e10[(size_t) g] < e10[(size_t) f] - 30.f) { keeps = true; break; }
            }
            if (keeps && before > -10.f && after < -25.f && after < before * 3.f && e10[(size_t) f] > e10[(size_t) pk10] - 45.f)
            {
                A.noteOff = (float) f * .01f;
                int g = f;
                while (g < n10 && e10[(size_t) g] > e10[(size_t) f] - 40.f) ++g;
                A.release = std::max (.02f, (float) (g - f) * .01f * 1.5f);
                break;
            }
        }
    }
    const float fitEnd = A.noteOff > 0 ? A.noteOff : A.length;

    // sostegno e decadimento dell'inviluppo globale
    {
        const int a = std::min (n10 - 1, (int) (fitEnd * 100.f * .6f)), b = std::max (a + 1, (int) (fitEnd * 100.f) - 2);
        double m = 0; int c = 0;
        for (int f = a; f < b && f < n10; ++f) { m += e10[(size_t) f]; ++c; }
        const float susDb = c ? (float) (m / c) - e10[(size_t) pk10] : 0.f;
        A.sustain = clampf (std::pow (10.f, susDb / 20.f), 0.f, 1.f);
        const float mid = e10[(size_t) pk10] + .5f * susDb;
        int g = pk10; while (g < n10 && e10[(size_t) g] > mid) ++g;
        A.decay = clampf ((float) (g - pk10) * .01f * 2.f, .02f, 10.f);
    }

    // altezza: YIN su un tratto dopo il picco, poi controllo delle ottave sullo spettro
    const size_t pitchStart = std::min (len - 1, (size_t) ((pk10 * .01 + .03) * sr));
    const size_t pitchLen = std::min (len - pitchStart, (size_t) (.2 * sr));
    double f0 = yin (s + pitchStart, pitchLen, sr);
    if (f0 <= 0) { A.message = "ALTEZZA NON RICONOSCIUTA: SERVE UNA NOTA TENUTA E ISOLATA"; return A; }

    // spettro stabile ad alta risoluzione
    const size_t specLen = std::min (len - pitchStart, std::max ((size_t) (8.0 * sr / f0), (size_t) (.12 * sr)));
    const size_t NF = pow2 (specLen * 4);
    const auto P = powerSpectrum (s + pitchStart, specLen, NF);
    const double binHz = sr / (double) NF;
    {
        // sottoottava: se a f0/2 c'e' un picco forte, la fondamentale vera e' quella
        double fa, aa, fb, ab;
        if (findPeak (P, binHz, f0 / 2, f0 * .08, fa, aa) && findPeak (P, binHz, f0, f0 * .08, fb, ab) && aa > ab * .3 && f0 / 2 > 25) f0 = fa;
    }

    // armoniche: ricerca, poi stima congiunta di f0 e inarmonicita' (f_k/k)^2 = f0^2 (1 + B k^2)
    double B = 0;
    const double nyq = std::min (19500.0, sr * .45);
    std::vector<double> pf (maxPartials + 1, 0), pa (maxPartials + 1, 0);
    std::vector<bool> found (maxPartials + 1, false);
    static const int kLimit[5] = { 6, 10, 16, 24, 24 };   // prima le armoniche basse, poi sempre piu' in alto
    for (int iter = 0; iter < 5; ++iter)
    {
        std::vector<double> xs, ys, wsum;
        double amax = 0;
        for (int k = 1; k <= maxPartials; ++k)
        {
            const double fk = k * f0 * std::sqrt (1 + B * k * k);
            found[(size_t) k] = false;
            if (fk >= nyq) break;
            double ff, aa;
            if (findPeak (P, binHz, fk, std::min (f0 * .3, fk * .015 + 2 * binHz), ff, aa))
            {
                pf[(size_t) k] = ff; pa[(size_t) k] = aa; found[(size_t) k] = true;
                amax = std::max (amax, aa);
            }
        }
        for (int k = 1; k <= kLimit[iter]; ++k)
            if (found[(size_t) k] && pa[(size_t) k] > amax * 3e-3)
            {
                xs.push_back ((double) k * k);
                ys.push_back ((pf[(size_t) k] / k) * (pf[(size_t) k] / k));
            }
        if (xs.size() >= 4)
        {
            double sl, ic; linreg (xs, ys, sl, ic);
            if (ic > 0)
            {
                const double nf0 = std::sqrt (ic);
                if (std::fabs (nf0 / f0 - 1) < .03) { f0 = nf0; B = clampf ((float) (sl / ic), 0.f, .05f); }
            }
        }
        else if (found[1]) f0 = pf[1];
    }
    A.note = (float) (69.0 + 12.0 * std::log2 (f0 / 440.0));
    Zone& z = A.zone;
    z.note = A.note;
    z.B = (float) std::max (B, 1e-9);

    int K = 0;
    while (K < maxPartials && (K + 1) * f0 * std::sqrt (1 + B * (K + 1) * (K + 1)) < nyq) ++K;
    z.count = K;

    // traiettoria di ogni armonica: demodulazione e doppio filtro a media mobile lungo un periodo
    const int P0 = std::max (2, (int) std::lround (sr / f0));
    const size_t nAn = (size_t) (fitEnd * sr);
    const int msHop = hop1;
    const size_t nMs = std::min (len, nAn) / (size_t) msHop;
    std::vector<std::vector<float>> traj ((size_t) K, std::vector<float> (nMs, 0.f));
    std::vector<cf> y1 (std::min (len, nAn));
    for (int k = 1; k <= K; ++k)
    {
        const double fk = found[(size_t) k] ? pf[(size_t) k] : k * f0 * std::sqrt (1 + B * k * k);
        z.ratio[k - 1] = found[(size_t) k] ? clampf ((float) (pf[(size_t) k] / (k * f0 * std::sqrt (1 + B * k * k))), .97f, 1.03f) : 1.f;
        const std::complex<double> rot (std::cos (-twoPiD * fk / sr), std::sin (-twoPiD * fk / sr));
        std::complex<double> osc (1, 0);
        const size_t n = y1.size();
        // primo filtro
        std::complex<double> acc (0, 0);
        std::vector<std::complex<double>> zbuf ((size_t) P0, { 0, 0 });
        for (size_t i = 0; i < n; ++i)
        {
            const std::complex<double> v = (double) s[i] * osc;
            osc *= rot;
            if ((i & 1023) == 0) osc /= std::abs (osc);
            acc += v - zbuf[i % (size_t) P0];
            zbuf[i % (size_t) P0] = v;
            y1[i] = cf ((float) acc.real(), (float) acc.imag());
        }
        // secondo filtro, uscita ogni ms (ritardo compensato di un periodo)
        std::fill (zbuf.begin(), zbuf.end(), std::complex<double> (0, 0));
        acc = 0;
        auto& tr = traj[(size_t) k - 1];
        for (size_t i = 0; i < n; ++i)
        {
            const std::complex<double> v (y1[i].real(), y1[i].imag());
            acc += v - zbuf[i % (size_t) P0];
            zbuf[i % (size_t) P0] = v;
            const long c = (long) i - P0;
            if (c >= 0 && (size_t) c % (size_t) msHop == 0 && (size_t) c / (size_t) msHop < nMs)
                tr[(size_t) c / (size_t) msHop] = (float) (2.0 * std::abs (acc) / ((double) P0 * P0));
        }
    }

    // il suono si spegne entro la registrazione? (coda oltre 30 dB sotto il picco)
    bool decaysOut = false;
    {
        const int a = std::max (0, (int) (fitEnd * 100.f) - 15), b = std::min (n10, (int) (fitEnd * 100.f));
        double m = 0; int c = 0;
        for (int f = a; f < b; ++f) { m += e10[(size_t) f]; ++c; }
        if (c && (float) (m / c) < e10[(size_t) pk10] - 30.f) decaysOut = true;
    }

    // attacco e doppio decadimento di ogni armonica
    float ampMax = 0;
    std::vector<float> peakA ((size_t) K, 0.f);
    for (int k = 0; k < K; ++k)
    {
        const auto& tr = traj[(size_t) k];
        const size_t lim = std::min (tr.size(), (size_t) 2000);
        size_t mp = 0;
        for (size_t i = 0; i < lim; ++i) if (tr[i] > tr[mp]) mp = i;
        peakA[(size_t) k] = tr.empty() ? 0.f : tr[mp];
        ampMax = std::max (ampMax, peakA[(size_t) k]);
        z.att[k] = std::max (.001f, (float) mp * .001f);
        // tratto utile: fino a -60 dB dal picco o fino al fondo di rumore
        size_t end = mp;
        float floorA = peakA[(size_t) k] * 1e-3f;
        // suono che si spegne: il fondo di rumore della registrazione e' la media dell'ultimo 10% della traiettoria
        if (decaysOut && tr.size() > 50)
        {
            double m = 0; size_t c = 0;
            for (size_t i = tr.size() * 9 / 10; i < tr.size(); ++i) { m += tr[i]; ++c; }
            floorA = std::max (floorA, (float) (m / std::max ((size_t) 1, c)) * 2.f);
        }
        while (end + 1 < tr.size() && tr[end + 1] > floorA) ++end;
        // doppio esponenziale a(t) = a1 e^(-t/t1) + a2 e^(-t/t2): griglia sui tempi, minimi quadrati
        // relativi (come in dB) per le ampiezze; punti ogni 10 ms
        // inviluppo superiore: massimi a blocchi di 10 ms, poi massimo scorrevole su +-120 ms.
        // Cosi' i buchi dei battimenti (corde gemelle, chorus) non trascinano giu' la stima
        std::vector<double> ts, ys;
        {
            std::vector<float> blk;
            for (size_t i = mp; i <= end; i += 10)
            {
                float m = 0;
                for (size_t j = i; j < std::min (end + 1, i + 10); ++j) m = std::max (m, tr[j]);
                blk.push_back (m);
            }
            const int W = 40;
            for (size_t b = 0; b < blk.size(); ++b)
            {
                float m = 0;
                // solo in avanti: un buco viene riempito dal valore che segue, una caduta resta com'e'
                const size_t a0 = b, a1 = std::min (blk.size() - 1, b + (size_t) W);
                for (size_t j = a0; j <= a1; ++j) m = std::max (m, blk[j]);
                ts.push_back ((double) b * .01);
                ys.push_back (std::max (1e-9f, m));
            }
        }
        const double region = (double) (end - mp) * .001;
        z.t1[k] = .3f; z.t2[k] = 1.f; z.w[k] = 0.f;
        if (ts.size() < 4) { z.t2[k] = std::max (.01f, (float) region * .5f); continue; }
        double bestErr = 1e300, bt1 = .3, bt2 = 1, bw = 0;
        auto tryFit = [&] (double t1, double t2, bool two)
        {
            double s11 = 0, s12 = 0, s22 = 0, b1 = 0, b2 = 0;
            for (size_t i = 0; i < ts.size(); ++i)
            {
                const double w = 1.0 / (ys[i] * ys[i]);
                const double e1 = two ? std::exp (-ts[i] / t1) : 0.0, e2 = std::exp (-ts[i] / t2);
                s11 += w * e1 * e1; s12 += w * e1 * e2; s22 += w * e2 * e2; b1 += w * e1 * ys[i]; b2 += w * e2 * ys[i];
            }
            double a1 = 0, a2 = 0;
            const double det = s11 * s22 - s12 * s12;
            if (two && det > 1e-30) { a1 = (b1 * s22 - b2 * s12) / det; a2 = (b2 * s11 - b1 * s12) / det; }
            if (! two || a1 < 0 || a2 < 0) { a1 = 0; a2 = s22 > 0 ? b2 / s22 : 0; }
            if (a2 <= 0) return;
            double err = 0;
            for (size_t i = 0; i < ts.size(); ++i)
            {
                const double m = a1 * (two ? std::exp (-ts[i] / t1) : 0.0) + a2 * std::exp (-ts[i] / t2);
                const double d = std::log (std::max (m, 1e-12)) - std::log (ys[i]);
                err += d * d;
            }
            if (err < bestErr) { bestErr = err; bt1 = t1; bt2 = t2; bw = a1 / (a1 + a2); }
        };
        // se lo strumento si spegne nella registrazione, niente code piu' lunghe del doppio di quanto si sente
        const double t2Max = decaysOut ? std::max (.1, region * 2.0) : 100.0;
        for (int j = 0; j < 28; ++j)
        {
            const double t2 = .03 * std::pow (100.0 / .03, j / 27.0);
            if (t2 > t2Max * 1.0001 && j > 0) break;
            tryFit (t2 * .2, t2, false);
            for (int i = 0; i < 20; ++i)
            {
                const double t1 = .004 * std::pow (3.0 / .004, i / 19.0);
                if (t1 < t2 * .6) tryFit (t1, t2, true);
            }
        }
        // battimento: primo buco profondo sotto la curva adattata, dopo il picco
        {
            const double a2 = 1.0 - bw, a1 = bw;
            const double scale = peakA[(size_t) k];
            float bestDip = 0; size_t dipAt = 0;
            for (size_t i = mp + 150; i <= end && i < mp + 6000; ++i)
            {
                const double tt = (double) (i - mp) * .001;
                const double model = scale * (a1 * std::exp (-tt / bt1) + a2 * std::exp (-tt / bt2));
                const float rel = (float) (20.0 * std::log10 (std::max (1e-9f, tr[i]) / std::max (1e-12, model)));
                if (rel < bestDip) { bestDip = rel; dipAt = i; }
                else if (bestDip < -8.f && rel > bestDip + 6.f) break;     // superato il primo buco
            }
            if (bestDip < -8.f && dipAt > mp)
            {
                const float tDip = (float) (dipAt - mp) * .001f;
                z.beat[k] = clampf (1.f / (2.f * tDip), .05f, 3.f);
                const float q = std::pow (10.f, bestDip / 20.f);
                z.beatDepth[k] = clampf ((1.f - q) / (1.f + q), 0.f, .95f);
            }
        }
        z.t1[k] = clampf ((float) bt1, .004f, 30.f);
        z.t2[k] = clampf ((float) bt2, .01f, 100.f);
        z.w[k] = clampf ((float) bw, 0.f, .97f);
    }
    if (ampMax <= 0) { A.message = "ARMONICHE NON TROVATE"; return A; }
    for (int k = 0; k < K; ++k) z.amp[k] = peakA[(size_t) k] / ampMax;
    // togli dalla coda le armoniche irrilevanti (sotto -70 dB)
    while (z.count > 1 && z.amp[z.count - 1] < 3e-4f) --z.count;

    // caratteristiche usate per la stima iniziale del synth
    {
        double ev = 0, od = 0, tot = 0;
        for (int k = 0; k < z.count; ++k) { const double e = (double) z.amp[k] * z.amp[k]; (k % 2 ? ev : od) += e; tot += e; }
        A.evenOdd = (float) (ev / std::max (1e-12, od));
        double cum = 0; A.rolloff = (float) f0;
        for (int k = 0; k < z.count; ++k) { cum += (double) z.amp[k] * z.amp[k]; if (cum >= .95 * tot) { A.rolloff = (float) ((k + 1) * f0); break; } }
    }

    // rumore: quello che resta togliendo le armoniche, all'attacco e piu' avanti
    auto residual = [&] (double t0, double dur, double& resid, double& harm, double& centroid)
    {
        const size_t a = (size_t) (t0 * sr), L = (size_t) (dur * sr);
        resid = harm = centroid = 0;
        if (a + L >= len) return;
        const size_t NN = pow2 (L);
        const auto Pw = powerSpectrum (s + a, L, NN);
        const double bh = sr / (double) NN;
        double cw = 0;
        for (size_t i = 1; i < Pw.size(); ++i)
        {
            const double f = (double) i * bh;
            if (f > nyq) break;
            const double kk = f / f0;
            const int kn = (int) std::lround (std::sqrt (std::max (0.0, kk * kk)));   // armonica vicina
            const double fk = kn * f0 * std::sqrt (1 + B * kn * kn);
            const bool nearH = kn >= 1 && std::fabs (f - fk) < f0 * .2 + 3 * bh;
            if (nearH) harm += Pw[i]; else { resid += Pw[i]; cw += Pw[i] * f; }
        }
        centroid = resid > 0 ? cw / resid : 2000;
    };
    {
        double r1, h1, c1, r2, h2, c2;
        const double win = std::max (.02, 3.0 / f0);
        double rfloor = 0, hfl, cfl;
        if (len > (size_t) ((win + .05) * sr)) residual ((double) len / sr - win - .02, win, rfloor, hfl, cfl);
        residual (0.0, win, r1, h1, c1);
        residual (win, win, r2, h2, c2);
        if (h1 > 0)
        {
            z.noiseLevel = clampf ((float) std::sqrt (std::max (0.0, r1 - rfloor) / h1), 0.f, 1.5f);
            z.noiseFreq = clampf ((float) c1, 100.f, 15000.f);
            const double a1 = std::sqrt (r1), a2 = std::sqrt (std::max (r2, 1e-20));
            z.noiseDecay = a2 < a1 ? clampf ((float) (win / std::log (a1 / a2)), .003f, .3f) : .05f;
        }
        double r3, h3, c3;
        const double tSteady = std::min ((double) fitEnd * .6, pk10 * .01 + .3);
        const double wS = std::max (.04, 4.0 / f0);
        residual (tSteady, wS, r3, h3, c3);
        // rumore di fondo della registrazione (stanza, fruscio): la coda del file, riportata alla stessa durata
        double rf = 0, hf, cf2;
        if (len > (size_t) ((wS + .05) * sr)) residual ((double) len / sr - wS - .02, wS, rf, hf, cf2);
        const double r3c = std::max (0.0, r3 - rf * 1.2);
        if (h3 > 0)
        {
            const float br = (float) std::sqrt (r3c / h3);
            z.breath = br > .05f ? clampf (br, 0.f, 1.f) : 0.f;
        }
        // l'attacco gia' contiene il fiato: non contarlo due volte
        z.noiseLevel = std::max (0.f, z.noiseLevel - z.breath);
    }

    // vibrato: deviazione della frequenza istantanea della prima armonica forte
    {
        int kv = 0; for (int k = 0; k < std::min (3, z.count); ++k) if (z.amp[k] > z.amp[kv]) kv = k;
        const double fk = (kv + 1) * f0 * std::sqrt (1 + B * (kv + 1) * (kv + 1));
        const size_t a = (size_t) ((pk10 * .01 + .15) * sr), b = std::min (len, (size_t) (fitEnd * sr));
        if (b > a + (size_t) (.6 * sr))
        {
            // fase per finestre di 5 ms
            const int w5 = (int) (.005 * sr);
            std::vector<double> ph;
            for (size_t p = a; p + (size_t) P0 * 2 < b; p += (size_t) w5)
            {
                std::complex<double> acc (0, 0);
                const size_t L = (size_t) P0 * 2;
                for (size_t i = 0; i < L; ++i)
                {
                    const double hw = .5 - .5 * std::cos (twoPiD * (double) i / (double) L);
                    acc += (double) s[p + i] * hw * std::polar (1.0, -twoPiD * fk * (double) (p + i) / sr);
                }
                ph.push_back (std::arg (acc));
            }
            std::vector<double> dev;
            for (size_t i = 1; i < ph.size(); ++i)
            {
                double d = ph[i] - ph[i - 1];
                while (d > M_PI) d -= twoPiD; while (d < -M_PI) d += twoPiD;
                const double fInst = fk + d / (twoPiD * .005);
                dev.push_back (1200.0 * std::log2 (std::max (1.0, fInst) / fk));
            }
            if (dev.size() > 40)
            {
                std::vector<double> ti (dev.size()); for (size_t i = 0; i < ti.size(); ++i) ti[i] = (double) i;
                double sl, ic; linreg (ti, dev, sl, ic);
                double var = 0; int cross = 0; double prev = 0;
                for (size_t i = 0; i < dev.size(); ++i)
                {
                    const double r = dev[i] - (sl * (double) i + ic);
                    var += r * r;
                    if (i > 0 && ((prev < 0) != (r < 0))) ++cross;
                    prev = r;
                }
                const double sd = std::sqrt (var / (double) dev.size());
                const double rate = cross / 2.0 / ((double) dev.size() * .005);
                if (sd > 3.0 && sd < 60.0 && rate > 2.5 && rate < 9.0) { z.vibRate = (float) rate; z.vibCents = (float) (sd * 1.414); }
            }
        }
    }

    // apertura stereo
    if (stereo)
    {
        double m = 0, sd = 0;
        for (size_t i = s0; i < s0 + len; ++i)
        {
            const double l = snd.L[i], r = snd.R[i];
            m += (l + r) * (l + r); sd += (l - r) * (l - r);
        }
        A.width = clampf ((float) std::sqrt (sd / std::max (1e-20, m)) * 2.f, 0.f, 1.f);
    }

    A.ok = true;
    char buf[160];
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int nn = (int) std::lround (A.note);
    std::snprintf (buf, sizeof buf, "%s%d %+.0f CENT, %d ARMONICHE", names[((nn % 12) + 12) % 12], nn / 12 - 1, (A.note - (float) nn) * 100.f, z.count);
    A.message = buf;
    return A;
}

// ================================================================================================ ricerca
namespace
{
struct Dim { P p; float lo, hi; bool logScale, integer; };

const std::vector<Dim>& dims()
{
    static const std::vector<Dim> d {
        { O1WAVE, 0, 1, false, false }, { O2WAVE, 0, 1, false, false }, { O2FINE, -30, 30, false, false }, { O2OCT, -1, 1, false, true },
        { MVCO1, 0, 1, false, false }, { MVCO2, 0, 1, false, false }, { MFM, 0, 1, false, false }, { MSUB, 0, 1, false, false }, { MNOISE, 0, .5f, false, false },
        { FMALG, 0, 7, false, true }, { R1, 0, 15, false, true }, { R2, 0, 15, false, true }, { R3, 0, 15, false, true }, { R4, 0, 15, false, true },
        { L1, 0, 1, false, false }, { L2, 0, 1, false, false }, { L3, 0, 1, false, false }, { L4, 0, 1, false, false }, { FMFB, 0, 1, false, false },
        { CUT, 60, 18000, true, false }, { RES, 0, .9f, false, false }, { FENV, -1, 1, false, false }, { HPF, 20, 1000, true, false },
        { AA, .001f, 3, true, false }, { AD, .01f, 10, true, false }, { AS, 0, 1, false, false },
        { FA, .001f, 3, true, false }, { FD, .01f, 10, true, false }, { FS, 0, 1, false, false },
        { MA, .001f, 3, true, false }, { MD, .01f, 10, true, false }, { MS, 0, 1, false, false },
        { CALORE, 0, 1, false, false },
        { LRATE, .05f, 10, true, false }, { LCUT, 0, 1, false, false }, { LWAVE, 0, 1, false, false }, { LFM, 0, 1, false, false },
        { UNI, 1, 3, false, true }, { UDET, 0, .8f, false, false },
    };
    return d;
}

float toNorm (const Dim& d, float v)
{
    if (d.logScale) return (std::log (v) - std::log (d.lo)) / (std::log (d.hi) - std::log (d.lo));
    return (v - d.lo) / (d.hi - d.lo);
}

float fromNorm (const Dim& d, double x)
{
    const float u = clampf ((float) x, 0.f, 1.f);
    float v = d.logScale ? std::exp (std::log (d.lo) + u * (std::log (d.hi) - std::log (d.lo))) : d.lo + u * (d.hi - d.lo);
    if (d.integer) v = std::round (v);
    return v;
}

Values decode (const Values& base, const std::vector<double>& x)
{
    Values v = base;
    const auto& D = dims();
    for (size_t i = 0; i < D.size(); ++i) v[(size_t) D[i].p] = fromNorm (D[i], x[i]);
    return v;
}

struct Target
{
    std::vector<float> feat;
    int frames = 0;
    int note = 60;
    float seconds = 1, noteOff = -1;
    float minHz = 0;      // sotto la fondamentale c'e' solo il rumore della registrazione
};

float levelDbOf (const std::vector<float>& x)
{
    double q = 0; size_t n = std::min (x.size(), (size_t) 48000);
    for (size_t i = 0; i < n; ++i) q += (double) x[i] * x[i];
    return (float) (10 * std::log10 (q / std::max ((size_t) 1, n) + 1e-20));
}

// porta il volume del suono a circa -20 dBFS RMS su una nota
void setVolume (Values& v, const Imprint* im, int note)
{
    const auto y = renderNote (v, im, note, 1.2f, -1);
    const float db = levelDbOf (y);
    const float gain = v[VOLUME] * v[VOLUME] * 2.f * std::pow (10.f, (-20.f - db) / 20.f);
    v[VOLUME] = clampf (std::sqrt (gain / 2.f), .05f, 1.f);
}
}

ImitateResult imitate (const std::vector<Sound>& sounds, Progress& prog, double seconds, int threads)
{
    ImitateResult R;
    prog.stage = 0; prog.fraction = 0; prog.best = 0;

    // 1. analisi
    for (auto& snd : sounds)
    {
        auto a = analyse (snd);
        if (a.ok) R.analyses.push_back (std::move (a));
        else R.message = snd.name + ": " + a.message;
        if (prog.cancel) return R;
    }
    if (R.analyses.empty()) { if (R.message.empty()) R.message = "NESSUN SUONO UTILE"; return R; }
    std::sort (R.analyses.begin(), R.analyses.end(), [] (const Analysis& a, const Analysis& b) { return a.note < b.note; });
    // al massimo 3 zone, ben distanziate
    std::vector<Analysis> zs;
    for (auto& a : R.analyses)
        if (zs.empty() || a.note - zs.back().note > 2.5f) zs.push_back (a);
    while (zs.size() > (size_t) maxZones) zs.erase (zs.begin() + 1);
    R.analyses = zs;

    Imprint& im = R.imprint;
    im.setName (sounds.front().name.substr (0, 31).c_str());
    im.zones = (int32_t) zs.size();
    for (size_t i = 0; i < zs.size(); ++i) im.z[i] = zs[i].zone;

    // bersagli del confronto: i primi 2 secondi di ogni registrazione
    std::vector<Target> targets;
    for (auto& a : zs)
    {
        Target t;
        t.note = (int) std::lround (a.note);
        t.minHz = (float) (.7 * 440.0 * std::exp2 ((a.note - 69.0) / 12.0));
        t.seconds = std::min (2.f, a.length);
        t.noteOff = a.noteOff > 0 && a.noteOff < t.seconds ? a.noteOff : -1;
        const int n = std::min ((int) a.mono.size(), (int) (t.seconds * a.sr));
        t.feat = melFeatures (a.mono.data(), n, a.sr, t.frames);
        targets.push_back (std::move (t));
    }
    const Analysis& ref = zs[zs.size() / 2];
    const float width = ref.width;
    float release = -1;
    for (auto& a : zs) if (a.release > 0) release = std::max (release, a.release);

    // 2. versione SPECTRUM
    prog.stage = 1;
    Values sp = defaultValues();
    sp[MVCO1] = 0; sp[MVCO2] = 0; sp[MFM] = 0; sp[MSUB] = 0; sp[MNOISE] = 0; sp[MSPEC] = 1;
    sp[CUT] = 18000; sp[RES] = 0; sp[FENV] = 0; sp[FKEY] = 0; sp[FVEL] = 0; sp[HPF] = 20;
    sp[AA] = .001f; sp[AD] = 10; sp[AS] = 1; sp[AVEL] = .6f; sp[SPBRIGHT] = .5f;
    bool decaying = false;
    for (int k = 0; k < std::min (4, ref.zone.count); ++k) if (ref.zone.t2[k] < 30.f) decaying = true;
    sp[AR] = release > 0 ? release : (decaying ? .35f : .6f);
    sp[CALORE] = 0; sp[DERIVA] = .05f; sp[UNI] = 1; sp[USPREAD] = width;
    sp[LCUT] = 0; sp[LWAVE] = 0; sp[LPITCH] = 0;
    sp[CHORUS] = 0; sp[SPAZIO] = .15f; sp[SIZE] = .5f;     // l'apertura viene da USPREAD sulle armoniche
    float dSpec = 0;
    {
        Engine e; e.prepare (48000);
        std::vector<float> y;
        for (auto& t : targets)
        {
            renderWith (e, sp, &im, t.note, t.seconds, t.noteOff, y);
            int fr; auto f = melFeatures (y.data(), (int) y.size(), 48000, fr);
            dSpec += melDistance (t.feat, t.frames, f, fr, t.minHz);
        }
        dSpec /= (float) targets.size();
    }
    R.simSpectrum = similarity (dSpec);
    prog.best = R.simSpectrum;

    // 3. ricerca del synth (CMA-ES diagonale)
    prog.stage = 2;
    Values base = defaultValues();
    base[MSPEC] = 0; base[UNI] = 1; base[DERIVA] = .1f; base[FKEY] = .5f; base[FVEL] = 0; base[AVEL] = .3f; base[MVEL] = .3f;
    base[AR] = release > 0 ? release : (decaying ? .4f : .6f);
    base[FR] = base[AR]; base[MR] = base[AR];
    base[LSHAPE] = 0; base[LDELAY] = 0;
    if (ref.zone.vibCents > 0) { base[LPITCH] = std::sqrt (ref.zone.vibCents * .01f / 2.f); base[LRATE] = ref.zone.vibRate; base[LDELAY] = .2f; base[LSHAPE] = 1; }
    else base[LPITCH] = 0;
    base[UNI] = width > .3f ? 2.f : 1.f; base[USPREAD] = width; base[UDET] = .15f;
    base[CHORUS] = width > .45f ? 1.f : 0.f; base[SPAZIO] = .15f;

    const auto& D = dims();
    const int dim = (int) D.size();
    std::vector<double> mean ((size_t) dim);
    {
        Values g = base;
        const float eo = ref.evenOdd;
        const float f0 = (float) (440.0 * std::exp2 ((ref.note - 69.0) / 12.0));
        g[O1WAVE] = ref.rolloff < 2.5f * f0 ? .05f : (eo < .25f ? .67f : .34f);
        g[O2WAVE] = g[O1WAVE]; g[O2FINE] = 4; g[O2OCT] = 0;
        g[MVCO1] = .7f; g[MVCO2] = .35f; g[MFM] = .12f; g[MSUB] = .1f; g[MNOISE] = clampf (ref.zone.noiseLevel * .3f, 0.f, .3f);
        g[FMALG] = 4; g[R1] = 1; g[R2] = 1; g[R3] = 3; g[R4] = 4; g[L1] = .8f; g[L2] = .3f; g[L3] = .5f; g[L4] = .2f; g[FMFB] = 0;
        g[CUT] = clampf (ref.rolloff * 1.3f, 100.f, 18000.f); g[RES] = .1f; g[FENV] = .2f; g[HPF] = 20;
        g[AA] = clampf (ref.attack, .001f, 3.f); g[AD] = clampf (ref.decay, .01f, 10.f); g[AS] = clampf (ref.sustain, 0.f, 1.f);
        g[FA] = g[AA]; g[FD] = g[AD]; g[FS] = .5f; g[MA] = .01f; g[MD] = 1; g[MS] = .5f; g[CALORE] = .2f;
        g[LRATE] = .5f; g[LCUT] = 0; g[LWAVE] = 0; g[LFM] = 0; g[UNI] = 1; g[UDET] = .2f;
        for (int i = 0; i < dim; ++i) mean[(size_t) i] = clampf (toNorm (D[(size_t) i], g[(size_t) D[(size_t) i].p]), 0.f, 1.f);
    }

    const int lambda = 4 + (int) (3 * std::log ((double) dim));
    const int mu = lambda / 2;
    std::vector<double> wts ((size_t) mu);
    for (int i = 0; i < mu; ++i) wts[(size_t) i] = std::log (mu + .5) - std::log (i + 1.0);
    const double wsum = std::accumulate (wts.begin(), wts.end(), 0.0);
    for (auto& w : wts) w /= wsum;
    double mueff = 0; for (auto w : wts) mueff += w * w; mueff = 1.0 / mueff;
    const double cs = (mueff + 2) / (dim + mueff + 5);
    const double ds = 1 + 2 * std::max (0.0, std::sqrt ((mueff - 1) / (dim + 1)) - 1) + cs;
    const double cc = (4 + mueff / dim) / (dim + 4 + 2 * mueff / dim);
    const double c1 = 2 / ((dim + 1.3) * (dim + 1.3) + mueff) * (dim + 2) / 3.0;
    const double cmu = std::min (1 - c1, 2 * (mueff - 2 + 1 / mueff) / ((dim + 2) * (dim + 2) + mueff) * (dim + 2) / 3.0);
    const double chiN = std::sqrt ((double) dim) * (1 - 1.0 / (4 * dim) + 1.0 / (21.0 * dim * dim));
    double sigma = .2;
    std::vector<double> C ((size_t) dim, 1.0), ps ((size_t) dim, 0.0), pc ((size_t) dim, 0.0);

    int nThreads = threads > 0 ? threads : std::max (1, (int) std::thread::hardware_concurrency() - 1);
    nThreads = std::min (nThreads, lambda);
    std::vector<Engine> engines ((size_t) nThreads);
    for (auto& e : engines) e.prepare (48000, false);

    auto fitness = [&] (Engine& e, const std::vector<double>& x, std::vector<float>& buf)
    {
        const Values v = decode (base, x);
        float d = 0;
        for (auto& t : targets)
        {
            renderWith (e, v, nullptr, t.note, t.seconds, t.noteOff, buf);
            int fr; auto f = melFeatures (buf.data(), (int) buf.size(), 48000, fr);
            d += melDistance (t.feat, t.frames, f, fr, t.minHz);
        }
        double pen = 0;
        for (double xi : x) { if (xi < 0) pen += xi * xi; if (xi > 1) pen += (xi - 1) * (xi - 1); }
        return d / (float) targets.size() + (float) (pen * 20.0);
    };

    std::mt19937 rng (91);
    std::normal_distribution<double> nd (0, 1);
    // partenze diverse: la stima dall'analisi e alcuni archetipi; l'evoluzione parte dalla migliore
    std::vector<std::vector<double>> starts { mean };
    {
        auto variant = [&] (std::initializer_list<std::pair<P, float>> ch)
        {
            Values g = decode (base, mean);
            for (auto& c : ch) g[(size_t) c.first] = c.second;
            std::vector<double> x ((size_t) dim);
            for (int i = 0; i < dim; ++i) x[(size_t) i] = clampf (toNorm (D[(size_t) i], g[(size_t) D[(size_t) i].p]), 0.f, 1.f);
            starts.push_back (x);
        };
        variant ({ { O1WAVE, .34f }, { O2WAVE, .34f }, { MFM, 0 } });                                   // seghe
        variant ({ { O1WAVE, .67f }, { O2WAVE, .7f }, { MFM, 0 } });                                    // quadre
        variant ({ { O1WAVE, .02f }, { O2WAVE, .02f }, { MFM, 0 }, { MSUB, .3f } });                    // triangoli
        variant ({ { MVCO1, .05f }, { MVCO2, 0 }, { MFM, .9f }, { FMALG, 4 }, { R1, 1 }, { R2, 14 }, { R3, 1 }, { R4, 1 },
                   { L1, .85f }, { L2, .25f }, { L3, .7f }, { L4, .45f }, { MA, .001f }, { MD, 1.2f }, { MS, .1f }, { CUT, 8000 } });   // EP FM
        variant ({ { MVCO1, 0 }, { MVCO2, 0 }, { MFM, .9f }, { FMALG, 4 }, { R1, 1 }, { R2, 4 }, { R3, 3 }, { R4, 8 },
                   { L2, .5f }, { L4, .35f }, { MD, 2.5f }, { MS, .25f }, { CUT, 10000 } });                                         // campana FM
        variant ({ { MVCO1, 0 }, { MVCO2, 0 }, { MFM, .9f }, { FMALG, 7 }, { R1, 0 }, { R2, 1 }, { R3, 3 }, { R4, 4 },
                   { L1, .7f }, { L2, .8f }, { L3, .5f }, { L4, .3f }, { MS, 1 }, { CUT, 12000 } });                                 // organo additivo
    }
    std::vector<float> startFit (starts.size());
    {
        std::vector<std::thread> pool;
        for (int t = 0; t < nThreads; ++t)
            pool.emplace_back ([&, t] { std::vector<float> buf; for (size_t k = (size_t) t; k < starts.size(); k += (size_t) nThreads) startFit[k] = fitness (engines[(size_t) t], starts[k], buf); });
        for (auto& th : pool) th.join();
    }
    const size_t bs = (size_t) (std::min_element (startFit.begin(), startFit.end()) - startFit.begin());
    mean = starts[bs];
    std::vector<double> bestX = mean;
    float bestF = startFit[bs];
    R.evaluations = (int) starts.size();
    const auto t0 = std::chrono::steady_clock::now();
    int gen = 0;
    while (! prog.cancel)
    {
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        prog.fraction = (float) std::min (1.0, el / seconds);
        if (el > seconds || sigma < 1e-4) break;
        std::vector<std::vector<double>> zs2 ((size_t) lambda, std::vector<double> ((size_t) dim)), xs ((size_t) lambda, std::vector<double> ((size_t) dim));
        for (int k = 0; k < lambda; ++k)
            for (int i = 0; i < dim; ++i)
            {
                zs2[(size_t) k][(size_t) i] = nd (rng);
                xs[(size_t) k][(size_t) i] = mean[(size_t) i] + sigma * std::sqrt (C[(size_t) i]) * zs2[(size_t) k][(size_t) i];
            }
        std::vector<float> fit ((size_t) lambda);
        std::vector<std::thread> pool;
        for (int t = 0; t < nThreads; ++t)
            pool.emplace_back ([&, t]
            {
                std::vector<float> buf;
                for (int k = t; k < lambda; k += nThreads) fit[(size_t) k] = fitness (engines[(size_t) t], xs[(size_t) k], buf);
            });
        for (auto& th : pool) th.join();
        R.evaluations += lambda;
        std::vector<int> idx ((size_t) lambda); std::iota (idx.begin(), idx.end(), 0);
        std::sort (idx.begin(), idx.end(), [&] (int a, int b) { return fit[(size_t) a] < fit[(size_t) b]; });
        if (fit[(size_t) idx[0]] < bestF) { bestF = fit[(size_t) idx[0]]; bestX = xs[(size_t) idx[0]]; }
        prog.best = std::max (R.simSpectrum, similarity (bestF));

        std::vector<double> oldMean = mean, zmean ((size_t) dim, 0.0);
        for (int i = 0; i < dim; ++i)
        {
            double m = 0, zm = 0;
            for (int j = 0; j < mu; ++j) { m += wts[(size_t) j] * xs[(size_t) idx[(size_t) j]][(size_t) i]; zm += wts[(size_t) j] * zs2[(size_t) idx[(size_t) j]][(size_t) i]; }
            mean[(size_t) i] = m; zmean[(size_t) i] = zm;
        }
        double psNorm = 0;
        for (int i = 0; i < dim; ++i)
        {
            ps[(size_t) i] = (1 - cs) * ps[(size_t) i] + std::sqrt (cs * (2 - cs) * mueff) * zmean[(size_t) i];
            psNorm += ps[(size_t) i] * ps[(size_t) i];
        }
        psNorm = std::sqrt (psNorm);
        ++gen;
        const bool hsig = psNorm / std::sqrt (1 - std::pow (1 - cs, 2.0 * gen)) / chiN < 1.4 + 2.0 / (dim + 1);
        for (int i = 0; i < dim; ++i)
        {
            const double y = (mean[(size_t) i] - oldMean[(size_t) i]) / sigma;
            pc[(size_t) i] = (1 - cc) * pc[(size_t) i] + (hsig ? std::sqrt (cc * (2 - cc) * mueff) * y : 0.0);
            double rankMu = 0;
            for (int j = 0; j < mu; ++j)
            {
                const double yj = (xs[(size_t) idx[(size_t) j]][(size_t) i] - oldMean[(size_t) i]) / sigma;
                rankMu += wts[(size_t) j] * yj * yj;
            }
            C[(size_t) i] = (1 - c1 - cmu) * C[(size_t) i] + c1 * pc[(size_t) i] * pc[(size_t) i] + cmu * rankMu;
            C[(size_t) i] = std::max (1e-8, std::min (4.0, C[(size_t) i]));
        }
        sigma *= std::exp ((cs / ds) * (psNorm / chiN - 1));
        sigma = std::min (sigma, .5);
    }
    R.synthPatch = decode (base, bestX);
    R.simSynth = similarity (bestF);

    // volumi a circa -20 dBFS su una nota
    prog.stage = 3;
    const int refNote = (int) std::lround (ref.note);
    R.spectrumPatch = sp;
    setVolume (R.spectrumPatch, &im, refNote);
    setVolume (R.synthPatch, nullptr, refNote);
    prog.fraction = 1;
    R.ok = true;
    char buf[120];
    std::snprintf (buf, sizeof buf, "SPECTRUM %.0f%%  SYNTH %.0f%%  (%d PROVE)", R.simSpectrum, R.simSynth, R.evaluations);
    R.message = buf;
    return R;
}
}
