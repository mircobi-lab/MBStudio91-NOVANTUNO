// NOVANTUNO - SCENA: drone e sequenza generativi per tappeti e colonne sonore.
//
// DRONE: un accordo del modo scelto (da 1 a 6 voci: tonica, quinta, ottava, terza, nona, settima),
//   che ogni N battute puo' spostarsi su un altro grado (MOVIMENTO) con il voice leading: le note
//   comuni restano, le altre si spostano sull'ottava piu' vicina e si incrociano per mezzo tempo.
//   RESPIRO muove piano filtro e volume di tutte le voci.
// SEQUENZA: un giro di 4-32 passi generato da un SEME (stesso seme = stesso giro), con densita',
//   estensione in ottave, accenti (che passano dal TOCCO), evoluzione (a ogni giro alcuni passi
//   cambiano) e gate. Se c'e' anche il drone, la sequenza segue i suoi cambi d'accordo.
// La tastiera sceglie la tonica (TRASPONE) oppure suona sopra (SUONA). Tempo della DAW quando suona,
// altrimenti il tempo interno. Nessuna dipendenza da JUCE.
#pragma once
#include "Patch.h"
#include <atomic>
#include <cstdint>
#include <vector>

namespace n91
{
struct ScenaEvent { int offset; int note; float vel; };     // vel 0 = nota spenta

class Scena
{
public:
    static constexpr int maxSteps = 32, maxVoices = 6;

    Scena() { for (auto& v : viewSeq) v = -1; for (auto& v : viewChord) v = -1; }

    void prepare (double sampleRate);
    void setKeyRoot (int note) noexcept { keyRoot = note; retarget = true; }
    int getKeyRoot() const noexcept { return keyRoot; }
    // run: PLAY acceso (o la DAW in riproduzione). Scrive in out gli eventi del blocco, in ordine.
    void process (int n, const Values&, double hostBpm, double ppq, bool hostPlaying, bool run, std::vector<ScenaEvent>& out);
    void stop (std::vector<ScenaEvent>& out, int offset);     // spegne tutte le note della scena
    float breath() const noexcept { return breathNow; }      // -1..1 per la profondita' scelta
    bool isRunning() const noexcept { return running; }

    // per il pannello (letture senza blocchi)
    std::atomic<int> viewStep { -1 }, viewSteps { 16 }, viewRoot { 50 };
    std::atomic<int> viewSeq[maxSteps] {};        // nota del passo, -1 = pausa; +1000 = accento
    std::atomic<int> viewChord[maxVoices] {};     // note del drone, -1 = nessuna

    static int degreeToSemis (int scale, int degree) noexcept;
    static int scaleSize (int scale) noexcept;

private:
    struct Off { double beat; int note; };
    double sr = 48000, pos = 0, expected = -1, nextStep = 0, nextChange = 0, breathPh = 0;
    bool running = false, retarget = false;
    int keyRoot = 50, chordDeg = 0, step = 0;
    int droneNotes[maxVoices] {}, droneCount = 0;
    int seqNote = -1;
    std::vector<Off> offs;
    float breathNow = 0;
    // sequenza: numeri casuali per passo, da cui densita' e ottave derivano il giro in tempo reale
    float rOn[maxSteps] {}, rAcc[maxSteps] {};
    int rWalk[maxSteps] {};
    int genSeed = -1;
    uint32_t rng = 1, evoRng = 7;

    float uni (uint32_t& s) noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s & 0xFFFFFF) / 16777216.f; }
    void generate (int seed);
    int seqNoteAt (int i, const Values&) const noexcept;
    void changeChord (bool moveDegree, double beat, const Values&, int offset, std::vector<ScenaEvent>& out);
    void scheduleOff (double beat, int note);
    void cancelOff (int note);
};
}
