// NOVANTUNO - IMITATOR: ascolta una o piu' registrazioni dello stesso strumento e lo ricrea.
//
// 1. ANALISI di ogni registrazione (una nota tenuta e isolata): attacco, nota e accordatura,
//    inarmonicita', traiettoria di ogni armonica (demodulazione), doppio decadimento per armonica,
//    rumore d'attacco e di fiato, vibrato, apertura stereo, rilascio.
// 2. IMPRONTA: le analisi diventano le zone dello strato SPECTRUM (risintesi).
// 3. RICERCA: una strategia evolutiva (CMA-ES diagonale) regola VCO, FM, filtro e inviluppi di
//    NOVANTUNO finche' il suono somiglia alla registrazione, confrontando gli spettrogrammi mel.
// 4. CONFRONTO: somiglianza della versione SPECTRUM e della versione SYNTH, in percentuale.
// Nessuna dipendenza da JUCE: lo usano il plugin e gli strumenti di prova.
#pragma once
#include "Engine.h"
#include <atomic>
#include <cmath>
#include <string>
#include <vector>

namespace n91
{
struct Sound
{
    std::vector<float> L, R;     // R vuoto = mono
    double sr = 48000;
    std::string name;
};

struct Analysis
{
    bool ok = false;
    std::string message;         // perche' non e' andata, o cosa ha trovato
    Zone zone;
    float note = 60;             // nota misurata (frazionaria)
    float attack = .002f;        // s, inviluppo globale
    float decay = 1.f, sustain = 1.f;
    float release = -1;          // s, -1 = non c'e' rilascio nella registrazione
    float noteOff = -1;          // s dall'attacco in cui inizia il rilascio
    float length = 1;            // s analizzati
    float width = 0;             // apertura stereo 0..1
    float evenOdd = 1;           // energia armoniche pari / dispari
    float rolloff = 8000;        // Hz sotto cui sta il 95% dell'energia armonica
    std::vector<float> mono;     // segnale dall'attacco (per il confronto)
    double sr = 48000;
};

Analysis analyse (const Sound&);

struct Progress
{
    std::atomic<float> fraction { 0 };
    std::atomic<int> stage { 0 };          // 0 analisi, 1 spectrum, 2 ricerca synth, 3 finito
    std::atomic<float> best { 0 };         // migliore somiglianza trovata finora (%)
    std::atomic<bool> cancel { false };
};

struct ImitateResult
{
    bool ok = false;
    std::string message;
    std::vector<Analysis> analyses;
    Imprint imprint;
    Values spectrumPatch, synthPatch;
    float simSpectrum = 0, simSynth = 0;   // somiglianza in percentuale
    int evaluations = 0;                   // prove fatte dalla ricerca
};

// seconds = tempo massimo per la ricerca del synth; threads = 0: tutti i core meno uno
ImitateResult imitate (const std::vector<Sound>&, Progress&, double seconds = 25.0, int threads = 0);

// spettrogramma mel (dB) usato per il confronto, e distanza tra due spettrogrammi (dB medi)
std::vector<float> melFeatures (const float* x, int n, double sr, int& frames);
// minHz: le bande sotto (rombo, rumore della stanza) non contano
float melDistance (const std::vector<float>& target, int tFrames, const std::vector<float>& cand, int cFrames, float minHz = 0);
int melBandBelow (float hz);     // prima banda mel che sta sopra questa frequenza
// 0 dB = 100%, 2 dB (differenza piccola ma udibile, come il filtro spostato di 1/3 d'ottava) circa 85%
inline float similarity (float distDb) { return 100.f * std::exp (-distDb / 12.f); }

// suona una nota di NOVANTUNO senza effetti e restituisce il segnale mono a 48 kHz
std::vector<float> renderNote (const Values&, const Imprint*, int note, float seconds, float noteOff);
}
