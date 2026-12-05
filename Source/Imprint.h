// NOVANTUNO - IMPRONTA: il timbro misurato da una registrazione (o costruito a mano) che lo strato
// SPECTRUM risuona. Fino a 3 zone di tastiera; per ogni zona fino a 48 armoniche con frequenza
// (inarmonicita' compresa), ampiezza, attacco e doppio decadimento, piu' il rumore d'attacco.
// Struttura semplice (solo numeri): si salva cosi' com'e' nel progetto della DAW.
#pragma once
#include <cstdint>
#include <cstring>

namespace n91
{
constexpr int maxPartials = 48;
constexpr int maxZones = 3;

struct Zone
{
    float note = 60;                    // nota MIDI della registrazione (anche frazionaria: accordatura)
    int32_t count = 0;                  // armoniche valide
    float B = 0;                        // inarmonicita': f_k = k f0 sqrt (1 + B k^2)
    float ratio[maxPartials] {};        // correzione misurata per armonica (circa 1)
    float amp[maxPartials] {};          // ampiezza al picco, la piu' forte vale 1
    float att[maxPartials] {};          // tempo dall'attacco al picco (s)
    float t1[maxPartials] {};           // decadimento rapido (s, costante di tempo)
    float t2[maxPartials] {};           // decadimento lento (s); 100 = tenuto
    float w[maxPartials] {};            // peso del decadimento rapido (0..1)
    float beat[maxPartials] {};         // battimento (Hz) tra corde o lamelle quasi intonate, 0 = nessuno
    float beatDepth[maxPartials] {};    // ampiezza della seconda componente rispetto alla prima (0..1)
    float noiseLevel = 0;               // rumore d'attacco rispetto al suono armonico
    float noiseDecay = .02f;            // s
    float noiseFreq = 2000;             // Hz, centro della banda del rumore
    float breath = 0;                   // rumore continuo (fiato, archetto)
    float vibRate = 0, vibCents = 0;    // vibrato misurato
};

struct Imprint
{
    static constexpr uint32_t magic = 0x39314E49;   // "IN19"
    uint32_t tag = magic;
    uint32_t version = 2;
    char name[32] {};
    int32_t zones = 0;
    Zone z[maxZones];

    void setName (const char* s) { std::strncpy (name, s, sizeof name - 1); name[sizeof name - 1] = 0; }
    bool valid() const { return tag == magic && version == 2 && zones >= 1 && zones <= maxZones; }
};
}
