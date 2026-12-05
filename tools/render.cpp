// NOVANTUNO - prova del motore senza JUCE.
// Per ogni preset suona un accordo (una nota per i preset MONO), poi rilascia e ascolta la coda.
// Stampa picco, RMS, continua, energia stereo sotto i 100 Hz, tempo di calcolo; con -w scrive i WAV.
// Uso: novantuno_render [-w] [-sr 44100|48000|96000]
#include "../Source/Engine.h"
#include "../Source/Presets.h"
#include "../Source/FactoryImprints.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    std::ofstream f (path, std::ios::binary);
    const uint32_t n = (uint32_t) L.size(), bytes = n * 2 * 4;
    auto w32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto w16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4); w32 (36 + bytes); f.write ("WAVEfmt ", 8); w32 (16); w16 (3); w16 (2); w32 ((uint32_t) sr);
    w32 ((uint32_t) sr * 8); w16 (8); w16 (32); f.write ("data", 4); w32 (bytes);
    for (uint32_t i = 0; i < n; ++i) { f.write ((const char*) &L[i], 4); f.write ((const char*) &R[i], 4); }
}

int main (int argc, char** argv)
{
    bool wav = false;
    int sr = 48000;
    for (int i = 1; i < argc; ++i)
    {
        if (! std::strcmp (argv[i], "-w")) wav = true;
        if (! std::strcmp (argv[i], "-sr") && i + 1 < argc) sr = std::atoi (argv[++i]);
    }
    const auto& presets = n91::factoryPresets();
    std::printf ("%-22s %8s %8s %8s %8s %9s %6s\n", "preset", "picco", "RMS", "DC", "lato<100", "CPU blk%", "voci");
    int bad = 0;
    for (size_t pi = 0; pi < presets.size(); ++pi)
    {
        n91::Engine e;
        e.prepare (sr);
        const auto v = n91::presetValues (presets[pi]);
        e.setValues (v);
        if (presets[pi].imprint >= 0) e.setImprint (&n91::factoryImprints()[(size_t) presets[pi].imprint]);
        const bool mono = v[n91::MODE] > .5f;
        const int block = 256;
        const int holdBlocks = (int) (4.0 * sr / block), tailBlocks = (int) (3.0 * sr / block);
        std::vector<float> L, R;
        std::vector<float> bl (block), br (block);
        double cpu = 0, peak = 0, sumSq = 0, dc = 0; long cnt = 0;
        double sideLow = 0, midLow = 0, lpS = 0, lpM = 0;
        const double lpc = 1 - std::exp (-2 * M_PI * 100.0 / sr);
        const int chord[4] = { 48, 55, 60, 64 };
        if (mono) e.noteOn (36, .8f);
        else for (int k : chord) e.noteOn (k, .8f);
        for (int b = 0; b < holdBlocks + tailBlocks; ++b)
        {
            if (b == holdBlocks) { if (mono) e.noteOff (36); else for (int k : chord) e.noteOff (k); }
            if (mono && b == holdBlocks / 2) { e.noteOn (43, .8f); e.noteOff (36); }    // legato
            const auto t0 = std::chrono::high_resolution_clock::now();
            e.render (bl.data(), br.data(), block);
            cpu += std::chrono::duration<double> (std::chrono::high_resolution_clock::now() - t0).count();
            for (int i = 0; i < block; ++i)
            {
                const float l = bl[(size_t) i], r = br[(size_t) i];
                if (! std::isfinite (l) || ! std::isfinite (r)) ++bad;
                peak = std::max (peak, (double) std::max (std::fabs (l), std::fabs (r)));
                if (b > holdBlocks / 4 && b < holdBlocks) { sumSq += .5 * (l * l + r * r); dc += .5 * (l + r); ++cnt; }
                lpS += ((l - r) * .5 - lpS) * lpc; lpM += ((l + r) * .5 - lpM) * lpc;
                sideLow += lpS * lpS; midLow += lpM * lpM;
                L.push_back (l); R.push_back (r);
            }
        }
        const double rms = std::sqrt (sumSq / std::max (1L, cnt));
        const double secs = (double) (holdBlocks + tailBlocks) * block / sr;
        std::printf ("%-22s %+7.1f %+7.1f %+8.1f %+8.1f %8.2f%% %5d\n", presets[pi].name,
                     20 * std::log10 (peak + 1e-12), 20 * std::log10 (rms + 1e-12), 20 * std::log10 (std::fabs (dc / std::max (1L, cnt)) + 1e-12),
                     10 * std::log10 ((sideLow + 1e-20) / (midLow + 1e-20)), 100.0 * cpu / secs, e.activeVoices());
        if (wav)
        {
            std::string name = std::to_string (pi + 1) + ".wav";
            writeWav ((pi < 9 ? "0" : "") + name, L, R, sr);
        }
    }
    std::printf ("valori non validi: %d\n", bad);
    return bad == 0 ? 0 : 1;
}
