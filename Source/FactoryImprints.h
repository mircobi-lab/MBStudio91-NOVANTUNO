// NOVANTUNO - impronte di fabbrica costruite dalla fisica degli strumenti, senza campioni.
// Valori di riferimento (ordini di grandezza da letteratura di acustica musicale):
//  - pianoforte: corda battuta a circa 1/8 della lunghezza, inarmonicita' B da circa 1e-4 nei bassi a 1e-2
//    negli acuti, doppio decadimento (rapido e lento) piu' breve salendo, colpo del martelletto;
//  - piano elettrico a lamella (tine): fondamentale dominante, poche armoniche, componente a campana
//    inarmonica che si spegne in fretta;
//  - piano elettrico ad ancia: armoniche 2 e 3 forti (suono nasale), decadimento medio;
//  - campana di vetro: rapporti inarmonici fissi, decadimenti lunghi.
#pragma once
#include "Imprint.h"
#include <cmath>
#include <vector>

namespace n91
{
namespace factory
{
inline Zone pianoZone (float note)
{
    Zone z;
    z.note = note;
    const float oct = (note - 60.f) / 12.f;                         // ottave dal Do centrale
    z.B = 4.0e-4f * std::pow (2.f, oct * 1.6f) + 1.0e-4f;
    const float f0 = 440.f * std::exp2 ((note - 69.f) / 12.f);
    const float tFund = 9.f * std::pow (2.f, -oct * 1.1f);            // decadimento lento della fondamentale
    const float felt = 2600.f * std::pow (2.f, oct * .45f);          // il feltro taglia le armoniche alte
    z.count = 0;
    for (int k = 1; k <= maxPartials; ++k)
    {
        const float f = (float) k * f0 * std::sqrt (1.f + z.B * (float) (k * k));
        if (f > 18000.f) break;
        const float strike = std::fabs (std::sin (3.14159265f * (float) k / 8.3f)) + .08f;
        const float a = strike / std::pow ((float) k, .75f) * std::exp (-f / felt);
        const int i = z.count++;
        z.amp[i] = a;
        z.ratio[i] = 1.f;
        // corde gemelle leggermente scordate: battimenti lenti, diversi per armonica
        z.beat[i] = .25f + .9f * std::fabs (std::sin ((float) i * 1.7f + note * .13f)) * (1.f + oct * .3f);
        z.beatDepth[i] = .25f + .35f * std::fabs (std::cos ((float) i * 2.3f + note * .07f));
        z.att[i] = .0015f + .0004f * (float) i;
        z.t2[i] = tFund / (1.f + .35f * (float) i + .02f * (float) (i * i));
        z.t1[i] = z.t2[i] * .1f;
        z.w[i] = .72f;
    }
    float mx = 0; for (int i = 0; i < z.count; ++i) mx = std::max (mx, z.amp[i]);
    for (int i = 0; i < z.count; ++i) z.amp[i] /= mx;
    z.noiseLevel = .10f; z.noiseDecay = .025f; z.noiseFreq = 1500.f * std::pow (2.f, oct * .5f);
    return z;
}

inline Zone tineZone (float note)
{
    Zone z;
    z.note = note;
    const float oct = (note - 60.f) / 12.f;
    const float tF = 4.5f * std::pow (2.f, -oct * .9f);
    const float amps[10] = { 1.f, .32f, .14f, .09f, .05f, .03f, .22f, .02f, .015f, .01f };   // la 7a fa la campana
    z.B = 1.0e-5f;
    z.count = 10;
    for (int i = 0; i < 10; ++i)
    {
        z.amp[i] = amps[i];
        z.ratio[i] = i == 6 ? 1.012f : 1.f;          // componente a campana fuori dalla serie armonica
        z.att[i] = .001f;
        z.t2[i] = i == 0 ? tF : (i == 6 ? .25f : tF / (1.f + .9f * (float) i));
        z.t1[i] = i == 0 ? tF * .3f : z.t2[i] * .3f;
        z.w[i] = i == 0 ? .35f : .6f;
    }
    z.noiseLevel = .05f; z.noiseDecay = .012f; z.noiseFreq = 3000.f;
    return z;
}

inline Zone reedZone (float note)
{
    Zone z;
    z.note = note;
    const float oct = (note - 60.f) / 12.f;
    const float tF = 3.2f * std::pow (2.f, -oct * 1.f);
    const float amps[14] = { 1.f, .62f, .55f, .3f, .26f, .16f, .12f, .09f, .07f, .05f, .04f, .03f, .02f, .015f };
    z.B = 2.0e-5f;
    z.count = 14;
    for (int i = 0; i < 14; ++i)
    {
        z.amp[i] = amps[i];
        z.ratio[i] = 1.f;
        z.att[i] = .002f;
        z.t2[i] = tF / (1.f + .35f * (float) i);
        z.t1[i] = z.t2[i] * .2f;
        z.w[i] = .55f;
    }
    z.noiseLevel = .03f; z.noiseDecay = .01f; z.noiseFreq = 2200.f;
    return z;
}

inline Zone bellZone (float note)
{
    Zone z;
    z.note = note;
    const float r[9] = { .5f, 1.f, 1.19f, 1.56f, 2.f, 2.66f, 3.01f, 4.1f, 5.43f };   // rapporti di una campana ideale
    const float a[9] = { .5f, 1.f, .7f, .45f, .6f, .35f, .25f, .2f, .12f };
    z.B = 0;
    z.count = 9;
    for (int i = 0; i < 9; ++i)
    {
        // la sintesi usa (k+1): la correzione porta ogni armonica al rapporto voluto
        z.ratio[i] = r[i] / (float) (i + 1);
        z.amp[i] = a[i];
        z.att[i] = .001f;
        z.t2[i] = 6.f / (1.f + .5f * (float) i);
        z.t1[i] = z.t2[i] * .15f;
        z.w[i] = .4f;
    }
    z.noiseLevel = .04f; z.noiseDecay = .008f; z.noiseFreq = 5000.f;
    return z;
}

inline Imprint make (const char* name, Zone (*fn) (float))
{
    Imprint im;
    im.setName (name);
    im.zones = 3;
    im.z[0] = fn (36.f); im.z[1] = fn (60.f); im.z[2] = fn (84.f);
    return im;
}
}

// elenco delle impronte di fabbrica, nell'ordine usato da Preset::imprint
inline const std::vector<Imprint>& factoryImprints()
{
    static const std::vector<Imprint> list {
        factory::make ("PIANOFORTE", factory::pianoZone),
        factory::make ("LAMELLA", factory::tineZone),
        factory::make ("ANCIA", factory::reedZone),
        factory::make ("CAMPANA", factory::bellZone),
    };
    return list;
}
}
