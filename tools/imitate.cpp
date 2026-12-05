// NOVANTUNO - IMITATOR da riga di comando.
// Uso: novantuno_imitate [-s secondi] [-o prefisso] suono1.wav [suono2.wav suono3.wav]
// Stampa l'analisi e la somiglianza, e scrive prefisso_spectrum.wav e prefisso_synth.wav (stessa nota).
#include "../Source/Imitator.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace n91;

static bool readWav (const std::string& path, Sound& s)
{
    std::ifstream f (path, std::ios::binary);
    if (! f) return false;
    std::vector<char> d ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    if (d.size() < 44 || std::memcmp (d.data(), "RIFF", 4) || std::memcmp (d.data() + 8, "WAVE", 4)) return false;
    int fmt = 0, ch = 0, bits = 0; uint32_t rate = 0;
    size_t p = 12;
    while (p + 8 <= d.size())
    {
        uint32_t sz; std::memcpy (&sz, d.data() + p + 4, 4);
        if (! std::memcmp (d.data() + p, "fmt ", 4))
        {
            uint16_t v; std::memcpy (&v, d.data() + p + 8, 2); fmt = v;
            std::memcpy (&v, d.data() + p + 10, 2); ch = v;
            std::memcpy (&rate, d.data() + p + 12, 4);
            std::memcpy (&v, d.data() + p + 22, 2); bits = v;
            if (fmt == 0xFFFE && sz >= 26) { std::memcpy (&v, d.data() + p + 32, 2); fmt = v; }
        }
        else if (! std::memcmp (d.data() + p, "data", 4))
        {
            const size_t bps = (size_t) bits / 8, frames = std::min ((size_t) sz, d.size() - p - 8) / (bps * (size_t) ch);
            s.sr = rate; s.L.resize (frames); if (ch > 1) s.R.resize (frames);
            const char* q = d.data() + p + 8;
            for (size_t i = 0; i < frames; ++i)
                for (int c = 0; c < std::min (ch, 2); ++c)
                {
                    const char* b = q + (i * (size_t) ch + (size_t) c) * bps;
                    float v = 0;
                    if (fmt == 3 && bits == 32) std::memcpy (&v, b, 4);
                    else if (bits == 16) { int16_t t; std::memcpy (&t, b, 2); v = t / 32768.f; }
                    else if (bits == 24) { int32_t t = (int32_t) ((uint32_t) (uint8_t) b[0] << 8 | (uint32_t) (uint8_t) b[1] << 16 | (uint32_t) (uint8_t) b[2] << 24); v = (float) t / 2147483648.f; }
                    else if (bits == 32) { int32_t t; std::memcpy (&t, b, 4); v = (float) t / 2147483648.f; }
                    (c == 0 ? s.L : s.R)[i] = v;
                }
            return true;
        }
        p += 8 + sz + (sz & 1);
    }
    return false;
}

static void writeWav (const std::string& path, const std::vector<float>& x)
{
    std::ofstream f (path, std::ios::binary);
    const uint32_t n = (uint32_t) x.size(), bytes = n * 4;
    auto w32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto w16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4); w32 (36 + bytes); f.write ("WAVEfmt ", 8); w32 (16); w16 (3); w16 (1); w32 (48000); w32 (48000 * 4); w16 (4); w16 (32);
    f.write ("data", 4); w32 (bytes); f.write ((const char*) x.data(), bytes);
}

int main (int argc, char** argv)
{
    double secs = 20; std::string out = "imitato";
    std::vector<Sound> sounds;
    for (int i = 1; i < argc; ++i)
    {
        if (! std::strcmp (argv[i], "-s") && i + 1 < argc) { secs = std::atof (argv[++i]); continue; }
        if (! std::strcmp (argv[i], "-o") && i + 1 < argc) { out = argv[++i]; continue; }
        Sound s; s.name = argv[i];
        if (! readWav (argv[i], s)) { std::printf ("non leggo %s\n", argv[i]); return 2; }
        sounds.push_back (std::move (s));
    }
    if (sounds.empty()) { std::printf ("uso: novantuno_imitate [-s secondi] [-o prefisso] suono.wav ...\n"); return 2; }
    Progress prog;
    const auto r = imitate (sounds, prog, secs);
    for (auto& a : r.analyses)
    {
        const auto& z = a.zone;
        std::printf ("analisi: %s | attacco %.3f s, sostegno %.2f, rilascio %.2f s, B %.2e, rumore %.2f a %.0f Hz (%.0f ms), fiato %.2f, vibrato %.1f Hz %.0f ct, stereo %.2f\n",
                     a.message.c_str(), a.attack, a.sustain, a.release, z.B, z.noiseLevel, z.noiseFreq, z.noiseDecay * 1000, z.breath, z.vibRate, z.vibCents, a.width);
        std::printf ("  armonica:  amp     att    t1     t2     w\n");
        for (int k = 0; k < std::min (8, z.count); ++k)
            std::printf ("  %2d       %6.3f %6.3f %6.3f %6.2f %5.2f\n", k + 1, z.amp[k], z.att[k], z.t1[k], z.t2[k], z.w[k]);
    }
    std::printf ("%s\n", r.ok ? r.message.c_str() : ("ERRORE: " + r.message).c_str());
    if (! r.ok) return 1;
    const int note = (int) std::lround (r.analyses[r.analyses.size() / 2].note);
    const float len = std::min (6.f, r.analyses[r.analyses.size() / 2].length + .5f);
    const float off = r.analyses[r.analyses.size() / 2].noteOff;
    writeWav (out + "_spectrum.wav", renderNote (r.spectrumPatch, &r.imprint, note, len, off));
    writeWav (out + "_synth.wav", renderNote (r.synthPatch, nullptr, note, len, off));
    std::printf ("scritti %s_spectrum.wav e %s_synth.wav (nota %d)\n", out.c_str(), out.c_str(), note);
    return 0;
}
