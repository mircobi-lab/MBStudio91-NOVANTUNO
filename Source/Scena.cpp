#include "Scena.h"
#include <algorithm>
#include <cmath>

namespace n91
{
namespace
{
struct ScaleDef { int size; int iv[7]; int voices[6]; };
// gradi delle voci del drone: tonica, quinta, ottava, terza, nona (o undicesima), settima (o sesta)
constexpr ScaleDef scales[12] = {
    { 7, { 0, 2, 4, 5, 7, 9, 11 }, { 0, 4, 7, 2, 8, 6 } },   // IONICO
    { 7, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 4, 7, 2, 8, 6 } },   // DORICO
    { 7, { 0, 1, 3, 5, 7, 8, 10 }, { 0, 4, 7, 2, 8, 6 } },   // FRIGIO
    { 7, { 0, 2, 4, 6, 7, 9, 11 }, { 0, 4, 7, 2, 8, 6 } },   // LIDIO
    { 7, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 4, 7, 2, 8, 6 } },   // MISOLIDIO
    { 7, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 4, 7, 2, 8, 6 } },   // EOLIO
    { 7, { 0, 1, 3, 5, 6, 8, 10 }, { 0, 4, 7, 2, 8, 6 } },   // LOCRIO
    { 7, { 0, 2, 3, 5, 7, 8, 11 }, { 0, 4, 7, 2, 8, 6 } },   // MINORE ARMONICA
    { 5, { 0, 3, 5, 7, 10 },       { 0, 3, 5, 1, 7, 4 } },   // PENTATONICA MINORE
    { 5, { 0, 2, 4, 7, 9 },        { 0, 3, 5, 2, 6, 4 } },   // PENTATONICA MAGGIORE
    { 7, { 0, 1, 4, 5, 7, 8, 10 }, { 0, 4, 7, 2, 8, 6 } },   // FRIGIO DOMINANTE
    { 6, { 0, 2, 4, 6, 8, 10 },    { 0, 4, 6, 2, 7, 3 } },   // ESATONALE
};
constexpr double rateBeats[6] = { 1.0, .5, 1.0 / 3.0, .25, 1.0 / 6.0, .125 };
constexpr int changeBars[6] = { 1, 2, 4, 8, 16, 32 };
inline int idx (float v, int hi) { return std::max (0, std::min (hi, (int) std::lround (v))); }
}

int Scena::scaleSize (int s) noexcept { return scales[std::max (0, std::min (11, s))].size; }

int Scena::degreeToSemis (int s, int d) noexcept
{
    const auto& sc = scales[std::max (0, std::min (11, s))];
    const int n = sc.size;
    const int o = d >= 0 ? d / n : -((-d + n - 1) / n);
    return 12 * o + sc.iv[d - o * n];
}

void Scena::prepare (double sampleRate)
{
    sr = sampleRate;
    offs.clear();
    offs.reserve (128);
    running = false;
    droneCount = 0;
    seqNote = -1;
    expected = -1;
    for (auto& v : viewChord) v = -1;
    for (auto& v : viewSeq) v = -1;
    viewStep = -1;
    genSeed = -1;
}

void Scena::generate (int seed)
{
    genSeed = seed;
    rng = (uint32_t) seed * 2654435761u + 12345u;
    if (rng == 0) rng = 1;
    evoRng = rng ^ 0x5bd1e995u;
    static constexpr int walk[9] = { -2, -1, -1, 0, 1, 1, 2, 3, -3 };
    for (int i = 0; i < maxSteps; ++i)
    {
        rOn[i] = uni (rng);
        rAcc[i] = uni (rng);
        rWalk[i] = walk[(int) (uni (rng) * 8.999f)];
    }
}

int Scena::seqNoteAt (int i, const Values& p) const noexcept
{
    const int mode = idx (p[SCMODE], 3);
    const bool drone = mode == 1 || mode == 3;
    if (i != 0 && rOn[i] >= p[SCDENS]) return -1;
    const int scale = idx (p[SCSCALE], 11);
    const int range = scaleSize (scale) * idx (p[SCOCT], 3);
    // passeggiata sui gradi, riflessa ai bordi dell'estensione
    int d = 0;
    for (int k = 1; k <= i; ++k)
    {
        d += rWalk[k];
        if (d < 0) d = -d;
        if (d >= range) d = std::max (0, 2 * (range - 1) - d);
    }
    const int base = keyRoot + (drone ? 12 : 0);
    int note = base + degreeToSemis (scale, (drone ? chordDeg : 0) + d);
    // mai sopra a una nota tenuta dal drone (lo stesso tasto si spegnerebbe insieme)
    for (int v = 0; v < droneCount; ++v) if (droneNotes[v] == note) note += 12;
    return std::max (0, std::min (127, note));
}

void Scena::scheduleOff (double beat, int note)
{
    offs.push_back ({ beat, note });
}

void Scena::cancelOff (int note)
{
    offs.erase (std::remove_if (offs.begin(), offs.end(), [note] (const Off& o) { return o.note == note; }), offs.end());
}

void Scena::changeChord (bool moveDegree, double beat, const Values& p, int offset, std::vector<ScenaEvent>& out)
{
    const int scale = idx (p[SCSCALE], 11);
    const int size = scaleSize (scale);
    if (moveDegree)
    {
        static constexpr int cands[6] = { 3, 4, 5, 1, 6, 2 };    // IV, V, vi, ii, VII, iii: i primi piu' probabili
        const float r = uni (rng), m = p[SCDMOVE];
        const float q = uni (rng);
        const int pick = cands[(int) (q * q * 5.999f)] % size;
        if (chordDeg != 0) chordDeg = r < 1.f - m * .5f ? 0 : pick;
        else if (r < m) chordDeg = pick;
    }
    const int root = keyRoot + 12 * idx (p[SCDOCT] + 2.f, 3) - 24;
    const int nv = idx (p[SCDVOICES], maxVoices);
    int fresh[maxVoices] {};
    for (int v = 0; v < nv; ++v)
    {
        int n = root + degreeToSemis (scale, chordDeg + scales[scale].voices[v]);
        // voice leading: l'ottava piu' vicina alla nota che la voce suonava prima
        if (v < droneCount)
        {
            int best = n, bd = 1000;
            for (int k = -2; k <= 2; ++k)
            {
                const int c = n + 12 * k;
                if (c < root - 5 || c > root + 26) continue;
                if (std::abs (c - droneNotes[v]) < bd) { bd = std::abs (c - droneNotes[v]); best = c; }
            }
            n = best;
        }
        for (int w = 0; w < v; ++w) if (fresh[w] == n) { n += 12; w = -1; }   // niente doppioni
        fresh[v] = std::max (0, std::min (127, n));
    }
    auto has = [] (const int* a, int cnt, int note) { for (int i = 0; i < cnt; ++i) if (a[i] == note) return true; return false; };
    // le note nuove partono subito (se una stava per spegnersi, resta accesa), le vecchie si spengono mezzo tempo dopo
    for (int v = 0; v < nv; ++v)
        if (! has (droneNotes, droneCount, fresh[v]))
        {
            bool pending = false;
            for (auto& o : offs) if (o.note == fresh[v]) pending = true;
            if (pending) cancelOff (fresh[v]);
            else out.push_back ({ offset, fresh[v], .5f + .1f * uni (rng) });
        }
    for (int v = 0; v < droneCount; ++v)
        if (! has (fresh, nv, droneNotes[v])) scheduleOff (beat + .5, droneNotes[v]);
    droneCount = nv;
    for (int v = 0; v < maxVoices; ++v) { droneNotes[v] = v < nv ? fresh[v] : 0; viewChord[v] = v < nv ? fresh[v] : -1; }
}

void Scena::stop (std::vector<ScenaEvent>& out, int offset)
{
    for (int v = 0; v < droneCount; ++v) out.push_back ({ offset, droneNotes[v], 0.f });
    for (auto& o : offs) out.push_back ({ offset, o.note, 0.f });
    offs.clear();
    droneCount = 0;
    seqNote = -1;
    running = false;
    expected = -1;
    viewStep = -1;
    for (auto& v : viewChord) v = -1;
    for (auto& v : viewSeq) v = -1;
}

void Scena::process (int n, const Values& p, double hostBpm, double ppq, bool hostPlaying, bool run, std::vector<ScenaEvent>& out)
{
    const int mode = idx (p[SCMODE], 3);
    viewRoot = keyRoot;
    if (mode == 0 || ! run)
    {
        if (running) stop (out, 0);
        breathNow *= .9f;
        return;
    }
    const bool drone = mode == 1 || mode == 3, seq = mode == 2 || mode == 3;
    const double bpm = hostPlaying && hostBpm > 0 ? hostBpm : (double) p[SCTEMPO];
    const double spb = 60.0 / bpm * sr;
    double beat = hostPlaying ? ppq : pos;
    // la DAW ha saltato (loop, riavvolgimento): si riparte puliti dal punto nuovo
    if (running && hostPlaying && std::fabs (ppq - expected) > .02) stop (out, 0);
    const double L = rateBeats[idx (p[SCRATE], 5)];
    const double changeBeats = 4.0 * changeBars[idx (p[SCDCHANGE], 5)];
    const int steps = idx (p[SCSTEPS], maxSteps);
    if (genSeed != idx (p[SCSEED], 999)) generate (idx (p[SCSEED], 999));

    if (! running)
    {
        running = true;
        nextStep = std::ceil (beat / L - 1e-9) * L;
        step = (int) std::llround (nextStep / L);
        nextChange = (std::floor (beat / changeBeats) + 1.0) * changeBeats;
        chordDeg = 0;
        if (drone) changeChord (false, beat, p, 0, out);
        retarget = false;
    }
    if (retarget)
    {
        retarget = false;
        if (drone) changeChord (false, beat, p, 0, out);
    }
    if (! drone && droneCount > 0)
    {
        for (int v = 0; v < droneCount; ++v) out.push_back ({ 0, droneNotes[v], 0.f });
        droneCount = 0;
        for (auto& v : viewChord) v = -1;
    }
    if (drone && droneCount != idx (p[SCDVOICES], maxVoices)) changeChord (false, beat, p, 0, out);
    viewSteps = steps;

    const double end = beat + n / spb;
    for (;;)
    {
        double t = end; int kind = -1; size_t oi = 0;
        for (size_t i = 0; i < offs.size(); ++i) if (offs[i].beat < t) { t = offs[i].beat; kind = 0; oi = i; }
        if (seq && nextStep < t) { t = nextStep; kind = 1; }
        if (drone && nextChange < t) { t = nextChange; kind = 2; }
        if (kind < 0) break;
        const int offset = std::max (0, std::min (n - 1, (int) ((t - beat) * spb)));
        if (kind == 0)
        {
            out.push_back ({ offset, offs[oi].note, 0.f });
            offs.erase (offs.begin() + (long) oi);
        }
        else if (kind == 1)
        {
            const int i = ((step % steps) + steps) % steps;
            // a ogni giro alcuni passi cambiano (EVOLUZIONE); il primo resta l'appoggio
            if (i == 0 && step > 0)
                for (int k = 1; k < steps; ++k)
                    if (uni (evoRng) < p[SCEVOL] * .5f)
                    {
                        static constexpr int walk[7] = { -2, -1, -1, 0, 1, 1, 2 };
                        rOn[k] = uni (evoRng); rAcc[k] = uni (evoRng); rWalk[k] = walk[(int) (uni (evoRng) * 6.999f)];
                    }
            const int note = seqNoteAt (i, p);
            if (note >= 0)
            {
                const bool acc = rAcc[i] < .3f;
                const float a = p[SCACC];
                out.push_back ({ offset, note, acc ? .62f + .38f * a : .62f - .25f * a });
                scheduleOff (t + L * std::min (.95, (double) p[SCGATE]), note);
            }
            viewStep = i;
            for (int k = 0; k < maxSteps; ++k)
            {
                const int sn = k < steps ? seqNoteAt (k, p) : -1;
                viewSeq[k] = sn < 0 ? -1 : sn + (rAcc[k] < .3f ? 1000 : 0);
            }
            ++step;
            nextStep += L;
        }
        else
        {
            changeChord (true, t, p, offset, out);
            nextChange += changeBeats;
        }
    }
    pos = end;
    expected = end;
    breathPh += (double) p[SCBRATE] * n / sr;
    if (breathPh > 1.0) breathPh -= std::floor (breathPh);
    breathNow = drone ? p[SCBREATH] * (float) std::sin (6.283185307 * breathPh) : breathNow * .9f;
    std::stable_sort (out.begin(), out.end(), [] (const ScenaEvent& a, const ScenaEvent& b) { return a.offset < b.offset; });
}
}
