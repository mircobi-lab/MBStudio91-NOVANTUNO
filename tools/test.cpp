// NOVANTUNO - prove automatiche del motore (girano su GitHub a ogni aggiornamento).
// Esce con 1 se una prova non passa.
#include "../Source/Engine.h"
#include "../Source/Presets.h"
#include "../Source/FactoryImprints.h"
#include "../Source/Imitator.h"
#include "../Source/Scena.h"
#include <map>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace n91;
static int failures = 0;
static void check (bool ok, const char* what, double value)
{
    std::printf ("%s  %-58s %9.2f\n", ok ? "ok  " : "NO  ", what, value);
    if (! ok) ++failures;
}

static double bh (int i, int N) { const double x = 2 * M_PI * i / N; return .35875 - .48829 * std::cos (x) + .14128 * std::cos (2 * x) - .01168 * std::cos (3 * x); }

// energia fuori dalle armoniche rispetto alle armoniche, in dB (nota tenuta)
static double aliasing (Values v, int note, int sr)
{
    Engine e; e.prepare (sr); e.setValues (v); e.noteOn (note, 1.f);
    const int N = 1 << 15; std::vector<float> L (N), R (N);
    for (int i = 0; i < 8; ++i) e.render (L.data(), R.data(), 4096);
    e.render (L.data(), R.data(), N);
    const double f0 = 440.0 * std::pow (2.0, (note - 69) / 12.0);
    double tot = 0; for (int i = 0; i < N; ++i) { const double x = L[i] * bh (i, N); tot += x * x; }
    double harm = 0;
    for (int h = 1; h * f0 < sr / 2.0; ++h)
        for (int d = -6; d <= 6; ++d)
        {
            const double k = std::round (h * f0 * N / sr) + d; double re = 0, im = 0;
            for (int i = 0; i < N; ++i) { const double x = L[i] * bh (i, N); re += x * std::cos (2 * M_PI * k * i / N); im -= x * std::sin (2 * M_PI * k * i / N); }
            harm += (re * re + im * im) * 2.0 / N;
        }
    return 10 * std::log10 (std::max (1e-20, (tot - harm) / harm));
}

int main()
{
    const auto& presets = factoryPresets();

    // 1. tutti i preset a tre frequenze: niente valori non validi, picco sotto 0 dBFS, livello vicino al riferimento
    for (int sr : { 44100, 48000, 96000 })
    {
        int bad = 0; double worstPeak = 0, worstLevel = 0;
        for (auto& p : presets)
        {
            Engine e; e.prepare (sr);
            const auto v = presetValues (p);
            e.setValues (v);
            if (p.imprint >= 0) e.setImprint (&factoryImprints()[(size_t) p.imprint]);
            const bool mono = v[MODE] > .5f;
            const int chord[4] = { 48, 55, 60, 64 };
            if (mono) e.noteOn (36, .8f); else for (int k : chord) e.noteOn (k, .8f);
            std::vector<float> L (256), R (256);
            double pk = 0, sq = 0; long cnt = 0;
            const int blocks = (int) (4.0 * sr / 256);
            for (int b = 0; b < blocks + (int) (3.0 * sr / 256); ++b)
            {
                if (b == blocks) { if (mono) e.noteOff (36); else for (int k : chord) e.noteOff (k); }
                e.render (L.data(), R.data(), 256);
                for (int i = 0; i < 256; ++i)
                {
                    if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) ++bad;
                    pk = std::max (pk, (double) std::max (std::fabs (L[i]), std::fabs (R[i])));
                    if (b > blocks / 4 && b < blocks) { sq += .5 * (L[i] * L[i] + R[i] * R[i]); ++cnt; }
                }
            }
            worstPeak = std::max (worstPeak, pk);
            const double rms = 10 * std::log10 (sq / std::max (1L, cnt) + 1e-20);
            const bool percussive = v[AS] < .05f || p.imprint >= 0;     // i suoni SPECTRUM decadono da soli
            if (! percussive) worstLevel = std::max (worstLevel, std::fabs (rms + 18.0));
        }
        char t[120];
        std::snprintf (t, sizeof t, "%d Hz: valori non validi", sr);                       check (bad == 0, t, bad);
        std::snprintf (t, sizeof t, "%d Hz: picco massimo dei preset (dBFS, sotto -1)", sr); check (20 * std::log10 (worstPeak) < -1.0, t, 20 * std::log10 (worstPeak));
        if (sr == 48000) { std::snprintf (t, sizeof t, "%d Hz: scarto massimo da -18 dBFS RMS (dB, entro 1)", sr); check (worstLevel < 1.0, t, worstLevel); }
    }

    // 2. aliasing: sega singola, filtro aperto
    {
        Values v = defaultValues();
        v[UNI] = 1; v[DERIVA] = 0; v[CHORUS] = 0; v[SPAZIO] = 0; v[CUT] = 18000; v[FENV] = 0; v[FKEY] = 0; v[LCUT] = 0; v[LWAVE] = 0;
        v[MVCO2] = 0; v[MSUB] = 0; v[MFM] = 0; v[MVCO1] = .8f; v[O1WAVE] = .34f; v[RES] = 0; v[AS] = 1; v[AA] = .001f; v[CALORE] = .4f;
        check (aliasing (v, 72, 48000) < -55, "aliasing sega C5, CALORE 40% (dB, sotto -55)", aliasing (v, 72, 48000));
        check (aliasing (v, 96, 48000) < -48, "aliasing sega C7, CALORE 40% (dB, sotto -48)", aliasing (v, 96, 48000));
        check (aliasing (v, 72, 44100) < -55, "aliasing sega C5 a 44,1 kHz (dB, sotto -55)", aliasing (v, 72, 44100));
    }

    // 3. furto di voce: 16 note su 10 voci con 4 strati, niente salti bruschi
    {
        Engine e; e.prepare (48000);
        auto v = presetValues (presets[1]); v[UNI] = 4; e.setValues (v);
        std::vector<float> L (128), R (128); float prev = 0; double jump = 0;
        for (int b = 0; b < 48000 * 6 / 128; ++b)
        {
            if (b % 40 == 0) e.noteOn (40 + (b / 40 * 7) % 40, .9f);
            if (b % 40 == 30) e.noteOff (40 + ((b / 40 - 3) * 7) % 40);
            e.render (L.data(), R.data(), 128);
            for (float x : L) { jump = std::max (jump, (double) std::fabs (x - prev)); prev = x; }
        }
        check (jump < .05, "furto di voce: salto massimo tra due campioni (sotto 0,05)", jump);
        e.panic(); e.render (L.data(), R.data(), 128);
        float m = 0; for (float x : L) m = std::max (m, std::fabs (x));
        check (m == 0.f && e.activeVoices() == 0, "PANIC: silenzio immediato e nessuna voce", m);
    }

    // 4. bassi mono: sotto i 60 Hz il lato stereo deve sparire con BASSI MONO a 150 Hz
    {
        Engine e; e.prepare (48000);
        auto v = presetValues (presets[0]); v[BASSMONO] = 3; v[SPAZIO] = 0; v[CHORUS] = 0; e.setValues (v);
        e.noteOn (24, 1.f); e.noteOn (36, 1.f);
        std::vector<float> L (256), R (256); double s = 0, m = 0, lS = 0, lM = 0;
        const double c = 1 - std::exp (-2 * M_PI * 60.0 / 48000);
        for (int b = 0; b < 48000 * 3 / 256; ++b)
        {
            e.render (L.data(), R.data(), 256);
            for (int i = 0; i < 256; ++i)
            {
                lS += ((L[i] - R[i]) * .5 - lS) * c; lM += ((L[i] + R[i]) * .5 - lM) * c;
                if (b > 50) { s += lS * lS; m += lM * lM; }
            }
        }
        check (10 * std::log10 (s / m) < -25, "bassi mono 150 Hz: lato/centro sotto 60 Hz (dB, sotto -25)", 10 * std::log10 (s / m));
    }

    // 5. modo MONO: legato senza nuove voci, rilascio pulito
    {
        Engine e; e.prepare (48000);
        e.setValues (presetValues (presets[3]));
        std::vector<float> L (256), R (256);
        e.noteOn (36, .8f); e.render (L.data(), R.data(), 256);
        e.noteOn (43, .8f); e.render (L.data(), R.data(), 256);
        e.noteOff (43); e.noteOff (36);
        for (int b = 0; b < 200; ++b) e.render (L.data(), R.data(), 256);
        check (e.activeVoices() == 0, "MONO: nessuna voce appesa dopo il rilascio", e.activeVoices());
    }

    // 6. TOCCO: suonando forte gli alti crescono piu' del volume (il suono si apre e si inasprisce)
    {
        auto bright = [&] (const char* name, float vel)
        {
            Values v; for (auto& p : presets) if (std::string (p.name) == name) v = presetValues (p);
            v[CHORUS] = 0; v[SPAZIO] = 0;
            Engine e; e.prepare (48000); e.setValues (v);
            e.noteOn (v[MODE] > .5f ? 36 : 57, vel);
            std::vector<float> L (48128), R (48128);
            for (int b = 0; b < 48000; b += 256) e.render (L.data() + b, R.data() + b, 256);
            int fr; auto f = melFeatures (L.data() + 2400, 24000, 48000, fr);
            const int hb = melBandBelow (1500.f);
            double lo = 0, hi = 0;
            for (int k = 0; k < fr; ++k) for (int b = 0; b < 40; ++b) { const double e2 = std::pow (10.0, f[(size_t) (k * 40 + b)] / 10.0); (b >= hb ? hi : lo) += e2; }
            return 10 * std::log10 (hi / lo);
        };
        const double bass = bright ("BASSO PROFONDO", 1.f) - bright ("BASSO PROFONDO", .25f);
        const double pad = bright ("VELLUTO 91", 1.f) - bright ("VELLUTO 91", .25f);
        check (bass > 10.0, "TOCCO: BASSO PROFONDO, alti forte meno piano (dB, sopra 10)", bass);
        check (pad > 1.5, "TOCCO: VELLUTO 91, alti forte meno piano (dB, sopra 1,5)", pad);
    }

    // 7. IMITATOR: il pianoforte di fabbrica suonato in C4 torna indietro con l'inarmonicita' giusta
    {
        Values v; for (auto& p : presets) if (p.imprint == 0) v = presetValues (p);
        auto y = renderNote (v, &factoryImprints()[0], 60, 3.5f, 3.f);
        y.insert (y.begin(), 4800, 0.f);
        Sound snd; snd.L = y; snd.sr = 48000; snd.name = "prova";
        Progress pr;
        const auto r = imitate ({ snd }, pr, 1.0, 2);
        const float trueB = factoryImprints()[0].z[1].B;
        check (r.ok && std::fabs (r.analyses[0].note - 60.f) < .1f, "IMITATOR: nota misurata del pianoforte (scarto in semitoni)", r.ok ? std::fabs (r.analyses[0].note - 60.f) : 99.f);
        check (r.ok && std::fabs (r.imprint.z[0].B / trueB - 1.f) < .25f, "IMITATOR: inarmonicita' misurata / vera (entro 25%)", r.ok ? r.imprint.z[0].B / trueB : 0.f);
        check (r.ok && r.simSpectrum > 75.f, "IMITATOR: somiglianza SPECTRUM del pianoforte (%, sopra 75)", r.simSpectrum);
        Sound silent; silent.L.assign (48000, 0.f); silent.sr = 48000; silent.name = "silenzio";
        const auto r2 = imitate ({ silent }, pr, .2, 1);
        check (! r2.ok, "IMITATOR: un file muto viene rifiutato con un messaggio", r2.ok ? 1 : 0);
    }

    // 8. SCENA
    {
        struct Abs { long t; int note; float vel; };
        auto runScena = [] (Values v, double seconds, int block, std::vector<Abs>& ev, bool hostJump = false)
        {
            Scena sc; sc.prepare (48000);
            std::vector<ScenaEvent> out; out.reserve (256);
            long t = 0;
            const int blocks = (int) (seconds * 48000 / block);
            double ppq = 0;
            for (int b = 0; b < blocks; ++b)
            {
                out.clear();
                if (hostJump && b == blocks / 2) ppq = 2.0;                 // la DAW torna indietro
                sc.process (block, v, 120.0, ppq, hostJump, true, out);
                for (auto& e : out) ev.push_back ({ t + e.offset, e.note, e.vel });
                t += block; ppq += block / 48000.0 * 2.0;
            }
            out.clear();
            sc.stop (out, 0);
            for (auto& e : out) ev.push_back ({ t, e.note, e.vel });
        };
        auto balanced = [] (const std::vector<Abs>& ev)
        {
            std::map<int, int> on;
            for (auto& e : ev) on[e.note] += e.vel > 0 ? 1 : -1;
            for (auto& [n, c] : on) if (c > 0) return false;
            return true;
        };
        // drone in Re dorico: tutte le note nella scala, nessuna appesa dopo lo stop
        Values v = defaultValues();
        v[SCMODE] = 1; v[SCSCALE] = 1; v[SCTEMPO] = 120; v[SCDCHANGE] = 0; v[SCDMOVE] = .8f;
        std::vector<Abs> ev;
        runScena (v, 40, 256, ev);
        int outside = 0, ons = 0;
        for (auto& e : ev) if (e.vel > 0)
        {
            ++ons;
            const int pc = ((e.note - 50) % 12 + 12) % 12;
            bool in = false; for (int d = 0; d < 7; ++d) if (Scena::degreeToSemis (1, d) == pc) in = true;
            if (! in) ++outside;
        }
        check (ons > 8 && outside == 0, "SCENA drone: note fuori dal modo dorico", outside);
        check (balanced (ev), "SCENA drone: note rimaste accese dopo lo stop", balanced (ev) ? 0 : 1);
        // sequenza a 1/16 e 120 BPM: ogni nota cade esattamente su un multiplo di 6000 campioni
        v[SCMODE] = 2; v[SCRATE] = 3; v[SCDENS] = 1; v[SCEVOL] = .5f;
        std::vector<Abs> ev2, ev3;
        runScena (v, 20, 333, ev2);
        long worst = 0; int nOn = 0;
        for (auto& e : ev2) if (e.vel > 0) { ++nOn; worst = std::max (worst, std::labs (e.t - std::lround ((double) e.t / 6000.0) * 6000)); }
        check (nOn > 150 && worst <= 1, "SCENA sequenza: scarto massimo dal passo (campioni)", (double) worst);
        check (balanced (ev2), "SCENA sequenza: note rimaste accese dopo lo stop", balanced (ev2) ? 0 : 1);
        // stesso seme e stessi blocchi: stessa musica
        runScena (v, 20, 333, ev3);
        bool same = ev2.size() == ev3.size();
        for (size_t i = 0; same && i < ev2.size(); ++i) same = ev2[i].t == ev3[i].t && ev2[i].note == ev3[i].note;
        check (same, "SCENA: stesso seme, stessa sequenza", same ? 0 : 1);
        // la DAW salta indietro a meta': ripartenza pulita, niente note appese
        v[SCMODE] = 3;
        std::vector<Abs> ev4;
        runScena (v, 16, 512, ev4, true);
        check (balanced (ev4), "SCENA con salto della DAW: note rimaste accese", balanced (ev4) ? 0 : 1);
    }

    std::printf ("%s\n", failures == 0 ? "tutte le prove superate" : "PROVE NON SUPERATE");
    return failures == 0 ? 0 : 1;
}
