// veffeq_dsp.h: the four bands' filters (RBJ biquads: a low shelf, two peaks, a high shelf), in fixed point.
// Shared by the pack (Blackfin builtins) and the host test (veffeq_test.cpp, plain C++). No division, no float,
// no 64-bit multiply on the unit. Coefficients are Q28 (|c| < 8), samples Q31.
#pragma once
#include "veffeq_tables.h"

typedef unsigned int u32;
typedef int i32;

#ifdef OP1F_HOST
static inline i32 mulq(i32 a, i32 b) {
    long long p = ((long long)a * b) >> 31;
    return p > 0x7fffffffLL ? 0x7fffffff : p < -0x7fffffffLL - 1 ? (i32)0x80000000 : (i32)p;
}
static inline i32 addq(i32 a, i32 b) {
    long long s = (long long)a + b;
    return s > 0x7fffffffLL ? 0x7fffffff : s < -0x7fffffffLL - 1 ? (i32)0x80000000 : (i32)s;
}
static inline i32 subq(i32 a, i32 b) {
    long long s = (long long)a - b;
    return s > 0x7fffffffLL ? 0x7fffffff : s < -0x7fffffffLL - 1 ? (i32)0x80000000 : (i32)s;
}
#else
static inline i32 mulq(i32 a, i32 b) { return __builtin_bfin_mult_fr1x32x32(a, b); }
static inline i32 addq(i32 a, i32 b) { return __builtin_bfin_add_fr1x32(a, b); }
static inline i32 subq(i32 a, i32 b) { return __builtin_bfin_sub_fr1x32(a, b); }
#endif

static inline int held(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

enum { BAND_LOW = 0, BAND_MID1 = 1, BAND_MID2 = 2, BAND_HIGH = 3, BANDS = 4, QS = 5, GAIN_FLAT = 50 };
static const int BAND_G0[BANDS] = { 0, 40, 80, 100 };                  // a band's knob 0..100 is g = G0 + knob

static inline i32 m28(i32 a, i32 b) {                                  // Q28 x Q28 -> Q28, held
    const i32 p = mulq(a, b);                                          // Q25
    return p >= (1 << 28) ? 0x7fffffff : p < -(1 << 28) ? (i32)0x80000000 : p << 3;
}
static inline i32 m28_30(i32 a, i32 b30) { return mulq(a, b30) << 1; }  // Q28 x Q30 -> Q28 (|b30| <= 1)

// 1/a in Q28, for a in Q28 within (1/16, 8): normalised to m in [0.5, 1), then Newton's x (2 - m x), three turns.
static inline i32 recip28(i32 a) {
    if (a <= (1 << 24)) return 0x7fffffff;
    int l = 0;
    u32 m = (u32)a;
    while (m < 0x40000000u) { m <<= 1; ++l; }                         // a = m 2^(-l) in Q28 terms: a = (m/2^31) 2^(3-l)
    const i32 mq = (i32)m;                                             // Q31, 0.5 .. 1
    i32 r = 1515870810 - mulq(mq, 1010580540);                         // 48/17 - 32/17 m, Q29
    for (int k = 0; k < 3; ++k) {
        const i32 e = (1 << 30) - mulq(mq, r);                         // 2 - m r, Q29
        r = mulq(r, e) << 2;                                           // Q29
    }
    // 1/a = (1/m) 2^(l-3); r is 1/m in Q29, so 1/a in Q28 is r 2^(l-3) / 2 = r 2^(l-4)
    const int s = l - 4;
    if (s >= 0) { const i32 lim = 0x7fffffff >> s; return r > lim ? 0x7fffffff : r << s; }
    return r >> -s;
}

struct Band { i32 c[5]; i32 key; i32 z[2][4]; };                       // b0 b1 b2 -a1 -a2; key; per channel x1 x2 y1 y2

// The band's coefficients for gain knob v (0..100), axis g (0..200), width q (0..4). Unity when v is 50.
static void band_coef(i32* c, int band, int v, int g, int qi) {
    v = held(v, 0, 100); g = held(g, 0, 200); qi = held(qi, 0, QS - 1);
    const i32 one = 1 << 28;
    const i32 cw = COS_G[g] >> 2, sw = SIN_G[g];                       // cos in Q28, sin in Q30
    const i32 A = A_Q28[v];
    i32 b0, b1, b2, a0, a1, a2;
    if (band == BAND_MID1 || band == BAND_MID2) {
        const i32 alpha = mulq(sw, HALF_INV_Q[qi]) >> 1;               // Q30 x Q30 -> Q29 -> Q28
        const i32 aa = m28(alpha, A), ab = m28(alpha, IA_Q28[v]);
        b0 = one + aa; b1 = -2 * cw; b2 = one - aa;
        a0 = one + ab; a1 = -2 * cw; a2 = one - ab;
    } else {
        // RBJ with S = 1: alpha = sin / sqrt(2), so 2 sqrt(A) alpha = sqrt(2A) sin. The b's carry a factor A, put on
        // after the division (each sum here stays under 6, the b's under 8 once divided).
        const i32 k2 = m28_30(SA2_Q28[v], sw);
        const i32 ap = A + one, am = A - one;
        const i32 amc = m28(am, cw), apc = m28(ap, cw);
        if (band == BAND_LOW) {
            b0 = ap - amc + k2; b1 = (am - apc) << 1; b2 = ap - amc - k2;
            a0 = ap + amc + k2; a1 = -((am + apc) << 1); a2 = ap + amc - k2;
        } else {
            b0 = ap + amc + k2; b1 = -((am + apc) << 1); b2 = ap + amc - k2;
            a0 = ap - amc + k2; a1 = (am - apc) << 1; a2 = ap - amc - k2;
        }
        const i32 inv = recip28(a0);
        c[0] = m28(A, m28(b0, inv)); c[1] = m28(A, m28(b1, inv)); c[2] = m28(A, m28(b2, inv));
        c[3] = -m28(a1, inv); c[4] = -m28(a2, inv);
        return;
    }
    const i32 inv = recip28(a0);
    c[0] = m28(b0, inv); c[1] = m28(b1, inv); c[2] = m28(b2, inv);
    c[3] = -m28(a1, inv); c[4] = -m28(a2, inv);
}

static inline i32 band_key(int v, int g, int qi) { return (1 << 24) | (held(v, 0, 100) << 16) | (held(g, 0, 200) << 4) | held(qi, 0, 15); }

// One band over one channel's frames, in place. Direct form I: y = b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2 (c[3], c[4]
// hold -a1, -a2), the sum at Q28, then held to Q31. On the unit the five products go into the two accumulators
// (the high halves' products in A0, the cross ones in A1, the low halves' left out: under 2^-31), one sum a frame.
#ifdef OP1F_HOST
static inline void band_run(const i32* c, i32* z, int* x, u32 frames) {
    const i32 b0 = c[0], b1 = c[1], b2 = c[2], a1 = c[3], a2 = c[4];
    i32 x1 = z[0], x2 = z[1], y1 = z[2], y2 = z[3];
    for (u32 n = 0; n < frames; ++n) {
        const i32 in = x[n];
        const long long acc = (((long long)b0 * in + (long long)b1 * x1 + (long long)b2 * x2 + (long long)a1 * y1 + (long long)a2 * y2) >> 31) << 3;
        const i32 y = acc > 0x7fffffffLL ? 0x7fffffff : acc < -0x80000000LL ? (i32)0x80000000 : (i32)acc;
        x2 = x1; x1 = in; y2 = y1; y1 = y;
        x[n] = y;
    }
    z[0] = x1; z[1] = x2; z[2] = y1; z[3] = y2;
}
#else
static inline void band_run(const i32* c, i32* z, int* x, u32 frames) {
    i32 x1 = z[0], x2 = z[1], y1 = z[2], y2 = z[3];
    int* p = x;
    const i32* ci = c;
    __asm__ volatile(
        "I0 = %[c];\n\t"
        "M0 = %[twenty];\n\t"
        "R5 = [I0++];\n\t"
        "LSETUP (1f, 2f) LC1 = %[n];\n"
        "1:\n\t"
        "R0 = [%[p]];\n\t"
        "A1 = A0 = 0;\n\t"
        "A0 += R0.H * R5.H, A1 += R0.H * R5.L (M);\n\t"
        "A1 += R5.H * R0.L (M) || R5 = [I0++] || NOP;\n\t"
        "A0 += %[x1].H * R5.H, A1 += %[x1].H * R5.L (M);\n\t"
        "A1 += R5.H * %[x1].L (M) || R5 = [I0++] || NOP;\n\t"
        "A0 += %[x2].H * R5.H, A1 += %[x2].H * R5.L (M);\n\t"
        "A1 += R5.H * %[x2].L (M) || R5 = [I0++] || NOP;\n\t"
        "A0 += %[y1].H * R5.H, A1 += %[y1].H * R5.L (M);\n\t"
        "A1 += R5.H * %[y1].L (M) || R5 = [I0++] || NOP;\n\t"
        "A0 += %[y2].H * R5.H, A1 += %[y2].H * R5.L (M);\n\t"
        "A1 += R5.H * %[y2].L (M);\n\t"
        "I0 -= M0;\n\t"
        "A1 = A1 >>> 15 || R5 = [I0++] || NOP;\n\t"
        "A0 += A1;\n\t"
        "A0 = A0 << 3;\n\t"
        "R6 = A0;\n\t"
        "%[x2] = %[x1];\n\t"
        "%[x1] = R0;\n\t"
        "%[y2] = %[y1];\n\t"
        "%[y1] = R6;\n"
        "2:\n\t"
        "[%[p]++] = R6;\n\t"
        : [p] "+a"(p), [x1] "+d"(x1), [x2] "+d"(x2), [y1] "+d"(y1), [y2] "+d"(y2)
        : [c] "a"(ci), [n] "a"(frames), [twenty] "d"(20)
        : "R0", "R5", "R6", "A0", "A1", "I0", "M0", "LC1", "LT1", "LB1", "cc", "memory");
    z[0] = x1; z[1] = x2; z[2] = y1; z[3] = y2;
}
#endif
