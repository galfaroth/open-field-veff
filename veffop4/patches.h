// patches.h: veffop4's own patches. Each is the defaults (an Operator just opened: oscillator A alone) and a
// list of changes. A patch sets the 96 kept values and the eight knobs. Turning PATCH (shift, 4th knob) loads one.
#pragma once
#include "operator_core.h"

namespace fm4 {

struct Change { unsigned char at; short value; };
enum { KNOB = 200 };    // at >= KNOB: a knob (at - KNOB)
struct Patch { const char* name; const Change* changes; unsigned char count; };

static inline void defaults(int* x, int* k) {
    for (int o = 0; o < OPS; ++o) {
        int* p = x + o * PER_OP;
        p[O_WAVE] = W_SIN; p[O_COARSE] = 1; p[O_FINE] = 0; p[O_LEVEL] = o == 0 ? 100 : 0; p[O_FIXED] = 0; p[O_FB] = 0;
        p[O_VEL] = 0; p[O_KEY] = 0;
        p[E_ATT] = 0; p[E_DEC] = 60; p[E_SUS] = 100; p[E_REL] = 50; p[E_INIT] = 0; p[E_PEAK] = 100; p[E_LOOP] = LOOP_NONE; p[E_PHASE] = 0;
    }
    x[F_TYPE] = FT_OFF; x[F_SLOPE] = 1; x[F_DRIVE] = 0; x[F_KEY] = 0; x[F_ENV] = 0; x[F_VEL] = 0; x[F_LFO] = 0; x[F_SPARE] = 0;
    x[FE_ATT] = 0; x[FE_DEC] = 60; x[FE_SUS] = 0; x[FE_REL] = 50; x[FE_INIT] = 0; x[FE_PEAK] = 100; x[FE_LOOP] = LOOP_NONE; x[FE_SPARE] = 0;
    x[L_WAVE] = LW_SIN; x[L_RATE] = 70; x[L_SYNC] = 0; x[L_RETRIG] = 0; x[L_PITCH] = 0; x[L_FILT] = 0; x[L_AMP] = 0; x[L_DEST] = D_ALL;
    x[P_AMT] = 0; x[P_ATT] = 0; x[P_DEC] = 50; x[P_INIT] = 0; x[P_END] = 0; x[P_DEST] = D_ALL; x[G_TRANS] = 0; x[G_FINE] = 0;
    if (k) { k[K_ALGO] = 0; k[K_FM] = 50; k[K_CUT] = 120; k[K_RES] = 0; k[K_TIME] = 0; k[K_TONE] = 100; k[K_VOLUME] = 80; k[K_PATCH] = 0; }
}

#define OPA(f) (0 * PER_OP + (f))
#define OPB(f) (1 * PER_OP + (f))
#define OPC(f) (2 * PER_OP + (f))
#define OPD(f) (3 * PER_OP + (f))
#define KN(f) (KNOB + (f))

static const Change C_INIT[] = { { KN(K_PATCH), 0 } };
static const Change C_EPIANO[] = {
    { KN(K_ALGO), 4 }, { KN(K_PATCH), 1 },
    { OPA(E_DEC), 100 }, { OPA(E_SUS), 0 }, { OPA(E_REL), 72 },
    { OPB(O_LEVEL), 72 }, { OPB(O_VEL), 70 }, { OPB(E_DEC), 88 }, { OPB(E_SUS), 15 }, { OPB(E_REL), 70 },
    { OPC(O_LEVEL), 80 }, { OPC(E_DEC), 94 }, { OPC(E_SUS), 0 }, { OPC(E_REL), 70 },
    { OPD(O_COARSE), 14 }, { OPD(O_LEVEL), 60 }, { OPD(O_VEL), 80 }, { OPD(E_DEC), 66 }, { OPD(E_SUS), 0 },
};
static const Change C_BELL[] = {
    { KN(K_ALGO), 4 }, { KN(K_PATCH), 2 },
    { OPA(E_DEC), 108 }, { OPA(E_SUS), 0 }, { OPA(E_REL), 100 },
    { OPB(O_COARSE), 3 }, { OPB(O_FINE), 500 }, { OPB(O_LEVEL), 74 }, { OPB(E_DEC), 100 }, { OPB(E_SUS), 0 }, { OPB(E_REL), 96 },
    { OPC(O_LEVEL), 62 }, { OPC(O_FINE), 3 }, { OPC(E_DEC), 104 }, { OPC(E_SUS), 0 }, { OPC(E_REL), 100 },
    { OPD(O_COARSE), 7 }, { OPD(O_LEVEL), 58 }, { OPD(E_DEC), 92 }, { OPD(E_SUS), 0 }, { OPD(E_REL), 92 },
};
static const Change C_BASS[] = {
    { KN(K_ALGO), 0 }, { KN(K_PATCH), 3 }, { KN(K_CUT), 84 }, { KN(K_RES), 25 },
    { OPA(E_DEC), 80 }, { OPA(E_SUS), 60 }, { OPA(E_REL), 30 },
    { OPB(O_LEVEL), 74 }, { OPB(O_FB), 45 }, { OPB(O_VEL), 50 }, { OPB(E_DEC), 70 }, { OPB(E_SUS), 25 }, { OPB(E_REL), 30 },
    { F_TYPE, FT_LP }, { F_ENV, 45 }, { FE_DEC, 72 },
};
static const Change C_BRASS[] = {
    { KN(K_ALGO), 0 }, { KN(K_PATCH), 4 }, { KN(K_TONE), 85 },
    { OPA(E_ATT), 45 }, { OPA(E_SUS), 85 }, { OPA(E_REL), 55 },
    { OPB(O_LEVEL), 78 }, { OPB(O_FB), 35 }, { OPB(E_ATT), 55 }, { OPB(E_DEC), 82 }, { OPB(E_SUS), 65 }, { OPB(E_REL), 55 },
    { L_RATE, 72 }, { L_PITCH, 3 }, { L_RETRIG, 1 },
};
static const Change C_PAD[] = {
    { KN(K_ALGO), 10 }, { KN(K_PATCH), 5 }, { KN(K_CUT), 92 }, { KN(K_RES), 20 }, { KN(K_TONE), 80 },
    { OPA(O_WAVE), W_SAW3 + 4 }, { OPA(E_ATT), 86 }, { OPA(E_REL), 96 },
    { OPB(O_WAVE), W_SAW3 + 4 }, { OPB(O_FINE), 6 }, { OPB(O_LEVEL), 95 }, { OPB(E_ATT), 88 }, { OPB(E_REL), 96 },
    { OPC(O_WAVE), W_SQR3 + 3 }, { OPC(O_COARSE), 2 }, { OPC(O_LEVEL), 76 }, { OPC(E_ATT), 92 }, { OPC(E_REL), 96 },
    { OPD(O_COARSE), 0 }, { OPD(O_LEVEL), 84 }, { OPD(E_ATT), 80 }, { OPD(E_REL), 96 },
    { F_TYPE, FT_LP }, { L_WAVE, LW_TRI }, { L_RATE, 40 }, { L_FILT, 18 },
};
static const Change C_PLUCK[] = {
    { KN(K_ALGO), 0 }, { KN(K_PATCH), 6 },
    { OPA(E_DEC), 82 }, { OPA(E_SUS), 0 }, { OPA(E_REL), 62 },
    { OPB(O_COARSE), 2 }, { OPB(O_LEVEL), 80 }, { OPB(O_VEL), 60 }, { OPB(E_DEC), 60 }, { OPB(E_SUS), 0 },
};
static const Change C_METAL[] = {
    { KN(K_ALGO), 2 }, { KN(K_PATCH), 7 },
    { OPA(E_DEC), 96 }, { OPA(E_SUS), 0 }, { OPA(E_REL), 88 },
    { OPB(O_COARSE), 1 }, { OPB(O_FINE), 414 }, { OPB(O_LEVEL), 76 }, { OPB(E_DEC), 90 }, { OPB(E_SUS), 0 },
    { OPC(O_COARSE), 3 }, { OPC(O_FINE), 500 }, { OPC(O_LEVEL), 70 }, { OPC(O_FB), 30 }, { OPC(E_DEC), 84 }, { OPC(E_SUS), 0 },
    { OPD(O_COARSE), 5 }, { OPD(O_FINE), 190 }, { OPD(O_LEVEL), 64 }, { OPD(E_DEC), 80 }, { OPD(E_SUS), 0 },
};
static const Change C_ORGAN[] = {
    { KN(K_ALGO), 10 }, { KN(K_PATCH), 8 },
    { OPA(O_COARSE), 0 }, { OPA(O_LEVEL), 92 }, { OPA(E_REL), 30 },
    { OPB(O_LEVEL), 96 }, { OPB(E_REL), 30 },
    { OPC(O_COARSE), 2 }, { OPC(O_LEVEL), 86 }, { OPC(E_REL), 30 },
    { OPD(O_COARSE), 4 }, { OPD(O_LEVEL), 74 }, { OPD(E_REL), 30 },
    { L_RATE, 84 }, { L_AMP, 15 },
};
static const Change C_GROWL[] = {
    { KN(K_ALGO), 0 }, { KN(K_PATCH), 9 }, { KN(K_CUT), 96 },
    { OPA(E_SUS), 90 },
    { OPB(O_LEVEL), 80 }, { OPB(O_FB), 70 },
    { OPC(O_COARSE), 2 }, { OPC(O_LEVEL), 66 },
    { F_TYPE, FT_LP }, { F_DRIVE, 40 },
    { L_RATE, 50 }, { L_SYNC, 3 }, { L_AMP, 80 }, { L_DEST, D_MOD }, { L_WAVE, LW_TRI },
};
static const Change C_KICK[] = {
    { KN(K_ALGO), 0 }, { KN(K_PATCH), 10 },
    { OPA(E_DEC), 72 }, { OPA(E_SUS), 0 }, { OPA(E_REL), 50 }, { OPA(E_PHASE), 25 },
    { P_AMT, 36 }, { P_ATT, 0 }, { P_DEC, 56 }, { P_INIT, 100 }, { P_END, 0 }, { P_DEST, D_ALL },
};
static const Change C_LEAD[] = {
    { KN(K_ALGO), 0 }, { KN(K_PATCH), 11 }, { KN(K_TONE), 90 },
    { OPA(O_WAVE), W_SQR3 + 2 }, { OPA(E_SUS), 90 },
    { OPB(O_COARSE), 2 }, { OPB(O_LEVEL), 66 }, { OPB(E_DEC), 76 }, { OPB(E_SUS), 50 },
    { L_RATE, 76 }, { L_PITCH, 4 },
};

static const Patch PATCHES[] = {
    { "INIT", C_INIT, sizeof C_INIT / sizeof C_INIT[0] },
    { "E PIANO", C_EPIANO, sizeof C_EPIANO / sizeof C_EPIANO[0] },
    { "BELL", C_BELL, sizeof C_BELL / sizeof C_BELL[0] },
    { "BASS", C_BASS, sizeof C_BASS / sizeof C_BASS[0] },
    { "BRASS", C_BRASS, sizeof C_BRASS / sizeof C_BRASS[0] },
    { "PAD", C_PAD, sizeof C_PAD / sizeof C_PAD[0] },
    { "PLUCK", C_PLUCK, sizeof C_PLUCK / sizeof C_PLUCK[0] },
    { "METAL", C_METAL, sizeof C_METAL / sizeof C_METAL[0] },
    { "ORGAN", C_ORGAN, sizeof C_ORGAN / sizeof C_ORGAN[0] },
    { "GROWL", C_GROWL, sizeof C_GROWL / sizeof C_GROWL[0] },
    { "KICK", C_KICK, sizeof C_KICK / sizeof C_KICK[0] },
    { "LEAD", C_LEAD, sizeof C_LEAD / sizeof C_LEAD[0] },
};
enum { PATCH_COUNT = sizeof PATCHES / sizeof PATCHES[0] };

// sets x (96) and k (8, or 0 to leave the knobs) to patch n
static inline void patch_load(int n, int* x, int* k) {
    if (n < 0 || n >= (int)PATCH_COUNT) n = 0;
    int kk[KNOBS];
    defaults(x, kk);
    const Patch& p = PATCHES[n];
    for (int i = 0; i < p.count; ++i) {
        const Change& c = p.changes[i];
        if (c.at >= KNOB) kk[c.at - KNOB] = c.value; else x[c.at] = c.value;
    }
    kk[K_PATCH] = n;
    if (k) for (int i = 0; i < KNOBS; ++i) k[i] = kk[i];
}

}  // namespace fm4
