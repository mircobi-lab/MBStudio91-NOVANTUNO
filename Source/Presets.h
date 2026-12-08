// MBStudio91 NOVANTUNO - suoni di fabbrica, tutti originali.
// Forma d'onda VCO: 0 triangolo, 0,33 dente di sega, 0,67 quadra, 1 impulso stretto.
// Rapporti FM (indice): 0=0.5 1=1 2=1.5 3=2 4=3 5=4 6=5 7=6 8=7 9=8 10=9 11=10 12=11 13=12 14=14 15=16.
// Algoritmi: 0 PILA 1 DOPPIO 2 RAMO 3 ALBERO 4 DUE COPPIE 5 UNO SU TRE 6 TRE + MOD 7 ADDITIVO.
#pragma once
#include "Patch.h"

namespace n91
{
inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list {
        { "VELLUTO 91", {
            { O1WAVE, .40f }, { O2WAVE, .52f }, { O2FINE, 7 }, { UNI, 3 }, { UDET, .3f }, { USPREAD, .8f },
            { FMALG, 4 }, { R1, 1 }, { R2, 1 }, { R3, 3 }, { R4, 4 }, { L1, .8f }, { L2, .3f }, { L3, .55f }, { L4, .25f },
            { MVCO1, .7f }, { MVCO2, .5f }, { MFM, .3f }, { MSUB, .25f },
            { CUT, 2300 }, { RES, .2f }, { FENV, .25f }, { FKEY, .4f },
            { AA, .6f }, { AD, 2 }, { AS, .85f }, { AR, 2.5f }, { FA, .9f }, { FD, 3 }, { FS, .5f }, { FR, 2 },
            { MA, .4f }, { MD, 3 }, { MS, .5f }, { MR, 2 },
            { LSHAPE, 1 }, { LRATE, .3f }, { LCUT, .1f }, { LWAVE, .2f },
            { CALORE, .4f }, { DERIVA, .35f }, { CHORUS, 1 }, { SPAZIO, .35f }, { SIZE, .65f }, { VFENV, .45f }, { VDRIVE, .3f }, { VATT, .2f }, { FVEL, 0.65f }, { VOLUME, 0.665f } } },

        { "NEBBIA SULLE LANGHE", {
            { O1WAVE, .30f }, { O2WAVE, .45f }, { O2FINE, -6 }, { UNI, 4 }, { UDET, .35f }, { USPREAD, 1 },
            { FMALG, 7 }, { R1, 1 }, { R2, 3 }, { R3, 4 }, { R4, 5 }, { L1, .8f }, { L2, .3f }, { L3, .15f }, { L4, .08f },
            { MVCO1, .6f }, { MVCO2, .5f }, { MFM, .3f }, { MSUB, .3f }, { MNOISE, .05f },
            { CUT, 850 }, { RES, .15f }, { FENV, .35f }, { FKEY, .3f },
            { AA, 2.5f }, { AD, 3 }, { AS, .9f }, { AR, 5 }, { FA, 3 }, { FD, 4 }, { FS, .4f }, { FR, 4 },
            { LSHAPE, 5 }, { LRATE, .2f }, { LCUT, .2f }, { LWAVE, .25f },
            { CALORE, .45f }, { DERIVA, .4f }, { CHORUS, 3 }, { SPAZIO, .55f }, { SIZE, .85f }, { VFENV, .35f }, { VDRIVE, .2f }, { FVEL, 0.5f }, { VOLUME, 0.645f } } },

        { "ALPI DI VETRO", {
            { O1WAVE, .10f }, { O2WAVE, .30f }, { O2OCT, 1 }, { O2FINE, 4 }, { UNI, 2 }, { UDET, .2f },
            { FMALG, 4 }, { R1, 1 }, { R2, 4 }, { R3, 3 }, { R4, 8 }, { L1, .8f }, { L2, .5f }, { L3, .5f }, { L4, .35f },
            { MVCO1, .35f }, { MVCO2, .2f }, { MFM, .75f }, { MSUB, .15f },
            { CUT, 5000 }, { RES, .1f }, { FENV, .1f }, { FKEY, .3f },
            { AA, .05f }, { AD, 3 }, { AS, .7f }, { AR, 3 }, { FA, .01f }, { FD, 2 }, { FS, .6f }, { FR, 2 },
            { MA, .002f }, { MD, 2.5f }, { MS, .25f }, { MR, 2 }, { MVEL, .6f },
            { LSHAPE, 1 }, { LRATE, .4f }, { LFM, .15f },
            { CALORE, .25f }, { DERIVA, .2f }, { CHORUS, 2 }, { SPAZIO, .45f }, { SIZE, .75f }, { VFENV, .3f }, { VDRIVE, .25f }, { VOLUME, 0.620f } } },

        { "BASSO PROFONDO", {
            { O1OCT, -1 }, { O1WAVE, .45f }, { O2OCT, -1 }, { O2WAVE, .62f }, { O2FINE, 5 }, { UNI, 1 },
            { FMALG, 0 }, { R1, 1 }, { R2, 1 }, { L1, .7f }, { L2, .45f }, { L3, 0 }, { L4, 0 },
            { MVCO1, .7f }, { MVCO2, .4f }, { MFM, .2f }, { MSUB, .7f },
            { CUT, 380 }, { RES, .25f }, { FENV, .45f }, { FKEY, .3f }, { FVEL, .4f },
            { AA, .002f }, { AD, .4f }, { AS, .9f }, { AR, .15f }, { AVEL, .3f },
            { FA, .002f }, { FD, .35f }, { FS, .15f }, { FR, .2f },
            { MA, .001f }, { MD, .15f }, { MS, 0 }, { MR, .1f },
            { LCUT, 0 }, { LWAVE, 0 }, { MODE, 1 }, { GLIDE, .05f },
            { CALORE, .55f }, { DERIVA, .1f }, { CHORUS, 0 }, { SPAZIO, 0 }, { BASSMONO, 3 }, { VFENV, .6f }, { VRES, .35f }, { VDRIVE, .55f }, { VATT, .3f }, { VOLUME, 0.923f } } },

        { "DUB DEL PO", {
            { O1OCT, -1 }, { O1WAVE, .05f }, { O2OCT, -1 }, { O2WAVE, .0f }, { UNI, 1 },
            { MVCO1, .25f }, { MVCO2, 0 }, { MFM, 0 }, { MSUB, .9f },
            { CUT, 260 }, { RES, .1f }, { FENV, .2f }, { FKEY, .2f },
            { AA, .004f }, { AD, .6f }, { AS, .85f }, { AR, .25f }, { AVEL, .25f },
            { FA, .002f }, { FD, .3f }, { FS, .2f },
            { LCUT, 0 }, { LWAVE, 0 }, { MODE, 1 }, { GLIDE, .08f },
            { CALORE, .3f }, { DERIVA, .05f }, { CHORUS, 0 }, { SPAZIO, 0 }, { BASSMONO, 3 }, { VFENV, .4f }, { VDRIVE, .45f }, { VOLUME, 0.781f } } },

        { "FUSION 86", {
            { O1WAVE, .05f }, { UNI, 1 },
            { FMALG, 4 }, { R1, 1 }, { R2, 14 }, { R3, 1 }, { R4, 1 }, { L1, .85f }, { L2, .25f }, { L3, .7f }, { L4, .45f },
            { MVCO1, .12f }, { MVCO2, 0 }, { MFM, .9f }, { MSUB, .1f },
            { CUT, 6000 }, { RES, 0 }, { FENV, 0 }, { FKEY, .3f }, { FVEL, .2f },
            { AA, .001f }, { AD, 3.5f }, { AS, 0 }, { AR, .6f }, { AVEL, .7f },
            { MA, .001f }, { MD, 1.2f }, { MS, .1f }, { MR, .5f }, { MVEL, .8f },
            { LSHAPE, 1 }, { LRATE, 4.5f }, { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .3f }, { DERIVA, .1f }, { CHORUS, 1 }, { SPAZIO, .2f }, { SIZE, .45f }, { VDRIVE, .55f }, { VOLUME, 0.550f } } },

        { "LOUNGE PIEDMONT", {
            { O1WAVE, .70f }, { O2WAVE, .34f }, { O2FINE, 3 }, { UNI, 1 },
            { MVCO1, .7f }, { MVCO2, .2f }, { MFM, .1f }, { MSUB, .35f },
            { CUT, 2600 }, { RES, .3f }, { FENV, .2f }, { FKEY, .5f },
            { AA, .3f }, { AD, 1.5f }, { AS, .8f }, { AR, 1.5f }, { FA, .3f }, { FD, 1.5f }, { FS, .5f },
            { LSHAPE, 0 }, { LRATE, .5f }, { LWAVE, .4f }, { LCUT, .05f },
            { CALORE, .35f }, { DERIVA, .25f }, { CHORUS, 3 }, { SPAZIO, .3f }, { SIZE, .55f }, { VFENV, .5f }, { VRES, .2f }, { VDRIVE, .3f }, { FVEL, 0.6f }, { VOLUME, 0.613f } } },

        { "ARCHI DI CUNEO", {
            { O1WAVE, .333f }, { O2WAVE, .333f }, { O2FINE, -8 }, { UNI, 4 }, { UDET, .45f }, { USPREAD, .9f },
            { MVCO1, .65f }, { MVCO2, .55f }, { MFM, 0 }, { MSUB, .1f }, { HPF, 90 },
            { CUT, 2500 }, { RES, .1f }, { FENV, .15f }, { FKEY, .5f },
            { AA, .7f }, { AD, 1 }, { AS, 1 }, { AR, 1.2f }, { FA, .8f }, { FD, 2 }, { FS, .7f },
            { LSHAPE, 1 }, { LRATE, 5 }, { LDELAY, .8f }, { LPITCH, .08f }, { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .3f }, { DERIVA, .3f }, { CHORUS, 1 }, { SPAZIO, .4f }, { SIZE, .7f }, { VFENV, .4f }, { VDRIVE, .2f }, { VATT, .5f }, { FVEL, 0.6f }, { VOLUME, 0.576f } } },

        { "CORO DI NEBBIA", {
            { O1WAVE, .05f }, { O2WAVE, .2f }, { O2FINE, 9 }, { UNI, 3 }, { UDET, .3f },
            { FMALG, 7 }, { R1, 1 }, { R2, 3 }, { R3, 4 }, { R4, 6 }, { L1, .6f }, { L2, .5f }, { L3, .35f }, { L4, .2f },
            { MVCO1, .4f }, { MVCO2, .3f }, { MFM, .55f }, { MSUB, .15f }, { MNOISE, .04f },
            { CUT, 2200 }, { RES, .45f }, { FENV, .1f }, { FKEY, .4f },
            { AA, 1.2f }, { AD, 2 }, { AS, .9f }, { AR, 3 }, { FA, 1 },
            { LSHAPE, 5 }, { LRATE, .25f }, { LCUT, .2f }, { LWAVE, .2f },
            { CALORE, .3f }, { DERIVA, .35f }, { CHORUS, 2 }, { SPAZIO, .6f }, { SIZE, .8f }, { VFENV, .3f }, { VATT, .3f }, { FVEL, 0.55f }, { VOLUME, 0.772f } } },

        { "MARE DI SAVONA", {
            { O1WAVE, .38f }, { O2WAVE, .2f }, { O2OCT, 1 }, { O2FINE, -5 }, { UNI, 3 }, { UDET, .25f },
            { FMALG, 2 }, { R1, 1 }, { R2, 3 }, { R3, 1 }, { R4, 4 }, { L1, .7f }, { L2, .35f }, { L3, .3f }, { L4, .3f },
            { MVCO1, .55f }, { MVCO2, .35f }, { MFM, .45f }, { MSUB, .25f },
            { CUT, 1700 }, { RES, .25f }, { FENV, .2f },
            { AA, 1.5f }, { AD, 3 }, { AS, .85f }, { AR, 4 }, { FA, 2 }, { FD, 3 }, { FS, .5f },
            { MA, 2 }, { MD, 4 }, { MS, .6f },
            { LSHAPE, 5 }, { LRATE, .15f }, { LCUT, .3f }, { LFM, .6f }, { LWAVE, .3f },
            { CALORE, .4f }, { DERIVA, .4f }, { CHORUS, 1 }, { SPAZIO, .5f }, { SIZE, .9f }, { VFENV, .4f }, { VDRIVE, .25f }, { FVEL, 0.5f }, { VOLUME, 0.657f } } },

        { "ORGANO 91", {
            { UNI, 1 },
            { FMALG, 7 }, { R1, 0 }, { R2, 1 }, { R3, 3 }, { R4, 4 }, { L1, .7f }, { L2, .8f }, { L3, .5f }, { L4, .3f },
            { MVCO1, 0 }, { MVCO2, 0 }, { MFM, .9f }, { MSUB, 0 }, { HPF, 40 },
            { CUT, 9000 }, { RES, 0 }, { FENV, 0 }, { FKEY, 0 }, { FVEL, 0 },
            { AA, .005f }, { AD, .5f }, { AS, 1 }, { AR, .08f }, { AVEL, 0 },
            { MA, .001f }, { MS, 1 }, { MVEL, 0 },
            { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .5f }, { DERIVA, .1f }, { CHORUS, 3 }, { SPAZIO, .25f }, { SIZE, .5f }, { VOLUME, 0.493f } } },

        { "PIOMBO CALDO", {
            { O1WAVE, .34f }, { O2WAVE, .36f }, { O2FINE, 6 }, { UNI, 2 }, { UDET, .2f },
            { MVCO1, .7f }, { MVCO2, .6f }, { MFM, .1f }, { MSUB, .25f },
            { CUT, 900 }, { RES, .2f }, { FENV, .55f }, { FKEY, .5f }, { FVEL, .4f },
            { AA, .05f }, { AD, 1 }, { AS, .85f }, { AR, .3f },
            { FA, .06f }, { FD, .5f }, { FS, .35f }, { FR, .3f },
            { LSHAPE, 1 }, { LRATE, 5 }, { LDELAY, .6f }, { LPITCH, .06f }, { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .6f }, { DERIVA, .25f }, { CHORUS, 1 }, { SPAZIO, .25f }, { SIZE, .5f }, { VFENV, .65f }, { VRES, .2f }, { VDRIVE, .55f }, { VATT, .45f }, { VOLUME, 0.669f } } },

        { "STELLE DI ORIONE", {
            { O1WAVE, .18f }, { O2WAVE, .3f }, { O2OCT, 1 }, { O2FINE, 6 }, { UNI, 3 }, { UDET, .3f }, { USPREAD, 1 },
            { FMALG, 5 }, { R1, 1 }, { R2, 3 }, { R3, 5 }, { R4, 8 }, { L1, .7f }, { L2, .4f }, { L3, .25f }, { L4, .25f },
            { MVCO1, .45f }, { MVCO2, .3f }, { MFM, .5f }, { MSUB, .15f }, { HPF, 120 },
            { CUT, 3500 }, { RES, .15f }, { FENV, .1f },
            { AA, 2 }, { AD, 3 }, { AS, .9f }, { AR, 6 }, { FA, 2 },
            { MA, 1.5f }, { MD, 4 }, { MS, .5f }, { MR, 4 },
            { LSHAPE, 1 }, { LRATE, .1f }, { LFM, .35f }, { LCUT, .1f }, { LWAVE, .2f },
            { CALORE, .3f }, { DERIVA, .3f }, { CHORUS, 2 }, { SPAZIO, .65f }, { SIZE, 1 }, { VFENV, .3f }, { VDRIVE, .2f }, { FVEL, 0.55f }, { VOLUME, 0.708f } } },

        { "LEAD MORBIDO", {
            { O1WAVE, .45f }, { O2WAVE, .7f }, { O2FINE, 9 }, { UNI, 1 },
            { MVCO1, .7f }, { MVCO2, .5f }, { MFM, .15f }, { MSUB, .2f },
            { CUT, 2200 }, { RES, .35f }, { FENV, .35f }, { FKEY, .6f },
            { AA, .01f }, { AD, .8f }, { AS, .8f }, { AR, .35f }, { FA, .02f }, { FD, .6f }, { FS, .4f },
            { LSHAPE, 1 }, { LRATE, 5.5f }, { LDELAY, .5f }, { LPITCH, .12f }, { LCUT, 0 }, { LWAVE, 0 },
            { MODE, 1 }, { GLIDE, .12f },
            { CALORE, .45f }, { DERIVA, .2f }, { CHORUS, 1 }, { SPAZIO, .25f }, { SIZE, .5f }, { VFENV, .55f }, { VRES, .3f }, { VDRIVE, .45f }, { VATT, .3f }, { VOLUME, 0.912f } } },

        { "PLUCK DI VETRO", {
            { O1WAVE, .2f }, { UNI, 2 }, { UDET, .15f },
            { FMALG, 0 }, { R1, 1 }, { R2, 3 }, { R3, 1 }, { R4, 4 }, { L1, .8f }, { L2, .5f }, { L3, .35f }, { L4, .25f },
            { MVCO1, .3f }, { MVCO2, 0 }, { MFM, .8f }, { MSUB, .15f },
            { CUT, 4000 }, { RES, .15f }, { FENV, .35f }, { FKEY, .4f },
            { AA, .001f }, { AD, .6f }, { AS, 0 }, { AR, .5f }, { AVEL, .6f },
            { FA, .001f }, { FD, .3f }, { FS, 0 }, { FR, .4f },
            { MA, .001f }, { MD, .25f }, { MS, 0 }, { MR, .3f }, { MVEL, .7f },
            { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .3f }, { DERIVA, .15f }, { CHORUS, 2 }, { SPAZIO, .35f }, { SIZE, .6f }, { VFENV, .5f }, { VDRIVE, .35f }, { FVEL, 0.5f }, { VOLUME, 0.582f } } },

        { "PIANOFORTE 91", {
            { UNI, 1 }, { USPREAD, .6f }, { MVCO1, 0 }, { MVCO2, 0 }, { MFM, 0 }, { MSUB, 0 }, { MSPEC, 1 },
            { HPF, 30 }, { CUT, 16000 }, { RES, 0 }, { FENV, 0 }, { FKEY, 0 }, { FVEL, 0 },
            { AA, .001f }, { AD, 10 }, { AS, 1 }, { AR, .35f }, { AVEL, .7f },
            { SPBRIGHT, .6f }, { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .12f }, { DERIVA, .05f }, { CHORUS, 0 }, { SPAZIO, .25f }, { SIZE, .55f }, { BASSMONO, 1 }, { VOLUME, 0.617f } }, 0 },

        { "LAMELLA ELETTRICA", {
            { UNI, 1 }, { USPREAD, .5f }, { MVCO1, 0 }, { MVCO2, 0 }, { MFM, 0 }, { MSUB, 0 }, { MSPEC, 1 },
            { CUT, 12000 }, { RES, 0 }, { FENV, 0 }, { FKEY, 0 }, { FVEL, 0 },
            { AA, .001f }, { AD, 10 }, { AS, 1 }, { AR, .25f }, { AVEL, .75f },
            { SPBRIGHT, .85f }, { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .45f }, { DERIVA, .08f }, { CHORUS, 1 }, { SPAZIO, .2f }, { SIZE, .5f }, { VDRIVE, .6f }, { VOLUME, 0.521f } }, 1 },

        { "ANCIA ELETTRICA", {
            { UNI, 1 }, { USPREAD, .3f }, { MVCO1, 0 }, { MVCO2, 0 }, { MFM, 0 }, { MSUB, 0 }, { MSPEC, 1 },
            { CUT, 9000 }, { RES, 0 }, { FENV, 0 }, { FKEY, 0 }, { FVEL, 0 },
            { AA, .001f }, { AD, 10 }, { AS, 1 }, { AR, .2f }, { AVEL, .7f },
            { SPBRIGHT, .7f }, { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .38f }, { DERIVA, .06f }, { CHORUS, 0 }, { SPAZIO, .2f }, { SIZE, .45f }, { VDRIVE, .55f }, { VOLUME, 0.586f } }, 2 },

        { "CAMPANA DI VETRO", {
            { UNI, 1 }, { USPREAD, .8f }, { MVCO1, 0 }, { MVCO2, 0 }, { MFM, 0 }, { MSUB, 0 }, { MSPEC, 1 },
            { CUT, 14000 }, { RES, 0 }, { FENV, 0 }, { FKEY, 0 },
            { AA, .001f }, { AD, 10 }, { AS, 1 }, { AR, 3 }, { AVEL, .6f },
            { SPBRIGHT, .5f }, { LCUT, 0 }, { LWAVE, 0 },
            { CALORE, .2f }, { DERIVA, .1f }, { CHORUS, 2 }, { SPAZIO, .5f }, { SIZE, .85f }, { VOLUME, 0.556f } }, 3 },

        { "DRONE DELLE LANGHE", {
            { O1WAVE, .30f }, { O2WAVE, .45f }, { O2FINE, -6 }, { UNI, 4 }, { UDET, .35f }, { USPREAD, 1 },
            { FMALG, 7 }, { R1, 1 }, { R2, 3 }, { R3, 4 }, { R4, 5 }, { L1, .8f }, { L2, .3f }, { L3, .15f }, { L4, .08f },
            { MVCO1, .6f }, { MVCO2, .5f }, { MFM, .3f }, { MSUB, .3f }, { MNOISE, .05f },
            { CUT, 900 }, { RES, .15f }, { FENV, .3f }, { FKEY, .3f },
            { AA, 2.5f }, { AD, 3 }, { AS, .9f }, { AR, 4 }, { FA, 3 }, { FD, 4 }, { FS, .4f }, { FR, 4 },
            { LSHAPE, 5 }, { LRATE, .2f }, { LCUT, .2f }, { LWAVE, .25f },
            { CALORE, .45f }, { DERIVA, .4f }, { CHORUS, 3 }, { SPAZIO, .6f }, { SIZE, .85f },
            { SCMODE, 1 }, { SCSCALE, 1 }, { SCDVOICES, 5 }, { SCDCHANGE, 3 }, { SCDMOVE, .45f }, { SCDOCT, -1 },
            { SCBREATH, .45f }, { SCBRATE, .05f }, { VOLUME, 0.669f } } },

        { "SEQUENZA 91", {
            { O1WAVE, .40f }, { O2WAVE, .62f }, { O2FINE, 6 }, { UNI, 1 },
            { MVCO1, .7f }, { MVCO2, .45f }, { MFM, .1f }, { MSUB, .3f },
            { CUT, 650 }, { RES, .45f }, { FENV, .6f }, { FKEY, .5f }, { FVEL, .4f },
            { AA, .001f }, { AD, .3f }, { AS, .5f }, { AR, .12f },
            { FA, .001f }, { FD, .2f }, { FS, 0 }, { FR, .15f },
            { VFENV, .6f }, { VRES, .45f }, { VDRIVE, .5f },
            { LCUT, 0 }, { LWAVE, 0 }, { CALORE, .45f }, { DERIVA, .15f }, { CHORUS, 1 }, { SPAZIO, .3f }, { SIZE, .6f },
            { SCMODE, 2 }, { SCSCALE, 5 }, { SCTEMPO, 110 }, { SCSTEPS, 16 }, { SCRATE, 3 }, { SCDENS, .8f }, { SCOCT, 2 },
            { SCACC, .65f }, { SCEVOL, .25f }, { SCGATE, .45f }, { SCSEED, 91 }, { VOLUME, 1.0f } } },

        { "COLONNA SONORA", {
            { O1WAVE, .40f }, { O2WAVE, .52f }, { O2FINE, 7 }, { UNI, 3 }, { UDET, .3f }, { USPREAD, .8f },
            { FMALG, 4 }, { R1, 1 }, { R2, 1 }, { R3, 3 }, { R4, 4 }, { L1, .8f }, { L2, .3f }, { L3, .55f }, { L4, .25f },
            { MVCO1, .7f }, { MVCO2, .5f }, { MFM, .3f }, { MSUB, .25f },
            { CUT, 1600 }, { RES, .25f }, { FENV, .35f }, { FKEY, .4f }, { FVEL, .55f },
            { AA, .03f }, { AD, 1.2f }, { AS, .6f }, { AR, 1.8f }, { FA, .05f }, { FD, 1.5f }, { FS, .4f }, { FR, 1.5f },
            { VFENV, .45f }, { VRES, .2f }, { VDRIVE, .3f },
            { LSHAPE, 1 }, { LRATE, .3f }, { LCUT, .1f }, { LWAVE, .2f },
            { CALORE, .4f }, { DERIVA, .35f }, { CHORUS, 1 }, { SPAZIO, .55f }, { SIZE, .9f },
            { SCMODE, 3 }, { SCSCALE, 5 }, { SCTEMPO, 84 }, { SCDVOICES, 4 }, { SCDCHANGE, 2 }, { SCDMOVE, .6f }, { SCDOCT, -1 },
            { SCBREATH, .3f }, { SCBRATE, .06f }, { SCSTEPS, 16 }, { SCRATE, 1 }, { SCDENS, .55f }, { SCOCT, 2 },
            { SCACC, .5f }, { SCEVOL, .3f }, { SCGATE, .7f }, { SCSEED, 386 }, { VOLUME, 0.819f } } },

        { "VUOTO COSMICO", {
            { O1WAVE, .18f }, { O2WAVE, .3f }, { O2OCT, 1 }, { O2FINE, 6 }, { UNI, 3 }, { UDET, .3f }, { USPREAD, 1 },
            { FMALG, 5 }, { R1, 1 }, { R2, 3 }, { R3, 5 }, { R4, 8 }, { L1, .7f }, { L2, .4f }, { L3, .25f }, { L4, .25f },
            { MVCO1, .45f }, { MVCO2, .3f }, { MFM, .5f }, { MSUB, .15f }, { HPF, 60 },
            { CUT, 3000 }, { RES, .15f }, { FENV, .1f },
            { AA, 3 }, { AD, 3 }, { AS, .9f }, { AR, 6 }, { FA, 2 },
            { MA, 1.5f }, { MD, 4 }, { MS, .5f }, { MR, 4 },
            { LSHAPE, 1 }, { LRATE, .1f }, { LFM, .35f }, { LCUT, .1f }, { LWAVE, .2f },
            { CALORE, .3f }, { DERIVA, .35f }, { CHORUS, 2 }, { SPAZIO, .75f }, { SIZE, 1 },
            { SCMODE, 1 }, { SCSCALE, 3 }, { SCDVOICES, 6 }, { SCDCHANGE, 4 }, { SCDMOVE, .3f }, { SCDOCT, -1 },
            { SCBREATH, .6f }, { SCBRATE, .03f }, { VOLUME, 0.769f } } },

        { "INIZIALE", { { FVEL, .5f }, { VFENV, .4f }, { VDRIVE, .25f }, { VOLUME, 0.665f } } },
    };
    return list;
}
}
