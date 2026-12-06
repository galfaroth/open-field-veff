// vefftransient: a transient shaper, as an effect of the unit's own lists (level 8 of open-field's base, with level 7
// for the values past the four knobs and level 10 for the page). A port of the OP-XY effect "Transient by Veff"
// (open-xy/local/effect-plans/open-xy-transient-shaper/fx.cpp): the same detector, the same gain law, the same
// arithmetic. It changes no place of the firmware and names no address of it.
//
// What the owner meets:
//   `vefftransient` in the unit's lists of effects (shift and T3 on a sound, the master's list on the mixer), and on
//   every wagon of fx train. It stands on the unit's `punch`.
//   The four knobs: ATTACK (-100 .. +100 %, 0 at 50), SUSTAIN (-100 .. +100 %, 0 at 50), DRIVE (0 .. 100 %),
//   OUTPUT (0 .. 200 %, 100 % at 50). With shift held, the values kept with the sound (level 7, `vefftransient_set`):
//   RESPONSE (fast, medium, slow: the followers' times) and CLIP (off, soft, hard).
//   A press of a knob: attack 0, sustain 0, drive 0, output 100 %. With shift: that extra to its start.
//
// The sound, per sample, on the louder of the two channels' magnitudes (Q23):
//   fast follows it (attack 1/4, release 1/64 a sample, each slowed by 2^response), slow follows it (1/128, 1/1024)
//   attack = (fast - slow) / fast, sustain = 1 - attack                      (Q15, exact integer division)
//   gain   = 1 + 3 (A attack + S sustain) when positive, 1 + 3/4 (...) when negative, at most 4; glided 1/16 a sample
//   x      = x gain, x += 7 drive x, then the soft knee or the hard clip, then x output, held to full scale
// The knobs glide 1/128 a sample. At the neutral settings the sound passes untouched. On the audio thread: no
// division (the one quotient is a long division of shifts), no 64-bit multiply, no float.

#include "build_r6e_card.h"
#include "veff_ui.h"

typedef unsigned int u32;
typedef int i32;

enum { ASK_EFFECT = 0, ASK_KEEPS = 1, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36 };
enum { CLICK_FIRST = 54, CLICK_LAST = 57, PRESS_FIRST = 61, PRESS_LAST = 64 };
enum { CHANNELS = 2, BLOCK = 64 };
enum { PLACES = 17 };
static const char LOG_FILE[] = "op1f/vefftransient.cpp";

extern "C" const Op1fCard op1f_card_vefftransient OP1F_NAMED("op1f_card_vefftransient");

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
// (a * b) >> 31 without the low halves' product (at most 1 LSB of Q31 off): 4 instructions, not 6
static inline i32 mulq(i32 a, i32 b) {
    i32 r;
    __asm__("A1 = %1.H * %2.L (M), A0 = %1.H * %2.H;\n\t"
            "A1 += %2.H * %1.L (M);\n\t"
            "A1 = A1 >>> 15;\n\t"
            "%0 = (A0 += A1);" : "=d"(r) : "d"(a), "d"(b) : "A0", "A1");
    return r;
}
static inline i32 addq(i32 a, i32 b) { return __builtin_bfin_add_fr1x32(a, b); }
static inline i32 subq(i32 a, i32 b) { return __builtin_bfin_sub_fr1x32(a, b); }
#endif

static inline int held(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// a knob's 0..100 as the OP-XY's normalised Q31 parameter: 50 is exactly 2^30 (the OP-XY's centre), 100 the most
static inline i32 q31_of(int v) {
    v = held(v, 0, 100);
    if (v >= 100) return 0x7fffffff;
    return ((v * 335545) >> 10) << 16;
}
// n / d for n, d > 0, without a division (the unit has no libgcc): restoring long division, exact
static inline u32 quotient(u32 n, u32 d) {
    if (d == 0) return 0xffffffffu;
    u32 q = 0, r = 0;
    for (int b = 31; b >= 0; --b) {
        r = (r << 1) | ((n >> b) & 1u);
        if (r >= d) { r -= d; q |= 1u << b; }
    }
    return q;
}

enum { V_ATTACK = 0, V_SUSTAIN = 1, V_DRIVE = 2, V_OUTPUT = 3 };
#define EXTRAS 2
enum { E_RESPONSE = 0, E_CLIP = 1 };
static const int EXTRA_START[EXTRAS] = { 0, 0 };
static const int EXTRA_MOST[EXTRAS] = { 2, 2 };
static const char NAMES[EXTRAS] = { 'r', 'c' };
static const char KEY[] = "vefftransient_set";
static const int PRESSED[4] = { 50, 50, 0, 50 };                       // attack 0, sustain 0, drive 0, output 100 %
#if EXTRAS
// ---------------------------------------------------------------- the values past the four knobs
// Base 44: each wagon instance of the effect (place OP1F_PLACE_HOSTED + n) keeps its own values too, in slots
// PLACES.., saved as one short member "e" (two hex digits a value, +128) in the wagon's kept text of 44 bytes.
enum { HOSTED_N = 64, SLOTS = PLACES + HOSTED_N, SLOT_WORDS = (SLOTS + 31) / 32 };
static inline u32 slot_of(u32 place) { return place < (u32)PLACES ? place : place - (u32)OP1F_PLACE_HOSTED < (u32)HOSTED_N ? (u32)PLACES + place - (u32)OP1F_PLACE_HOSTED : (u32)SLOTS; }
static inline u32 bit_of(const volatile u32* m, u32 s) { return m[s >> 5] >> (s & 31u) & 1u; }
static inline void bit_on(volatile u32* m, u32 s) { m[s >> 5] |= 1u << (s & 31u); }
static inline void bit_off(volatile u32* m, u32 s) { m[s >> 5] &= ~(1u << (s & 31u)); }
static volatile int extra[SLOTS][EXTRAS];
static volatile u32 extra_ready[SLOT_WORDS];

static inline const volatile int* extras_of(u32 place) {
    const u32 s = slot_of(place); return s < (u32)SLOTS && bit_of(extra_ready, s) ? extra[s] : 0;
}
#endif

static volatile u32 shown_where, shown_how;

// ---------------------------------------------------------------- the shaper (shared by the sound and the page)
static const i32 FULL = 8388607;                                       // Q23 full scale
// x + (target - x) / 2^shift, each step rounded away from zero: up, (d + mask) >> shift; down, -((-d + mask) >> shift),
// which is d >> shift. Branch-free, the same numbers.
static inline i32 smooth(i32 x, i32 target, i32 shift) {
    const i32 d = target - x;
    const i32 mask = (1 << shift) - 1;
    return x + ((d + (mask & ~(d >> 31))) >> shift);
}
// x / 2^k as C rounds it (toward zero), without a branch
static inline i32 over2(i32 x, int k) { return (x + ((x >> 31) & ((1 << k) - 1))) >> k; }
static inline i32 magnitude(i32 x) { return x < 0 ? -x : x; }
static inline i32 gain_sample(i32 x, i32 gain) {
    if (gain == 32768) return x;
    return mulq(x, gain * 16384) * 4;
}
// Unity below half scale; a parabolic knee reaches full scale with zero slope.
static inline i32 soft(i32 x) {
    const i32 a = magnitude(x);
    if (a <= FULL / 2) return x;
    if (a >= FULL + FULL / 2) return x < 0 ? -FULL : FULL;
    const i32 d = (a - FULL / 2) * 256;
    const i32 y = a - (mulq(d, d) >> 9);                             // the square is not negative
    return x < 0 ? -y : y;
}
static inline i32 output(i32 x) {
    if (x > FULL) return 0x7fffffff;
    if (x < -8388608) return (i32)0x80000000;
    return x * 256;
}

// e x 32768 / d for 0 <= e < d < 2^16, exact: fifteen steps of a long division (the unit has no divide routine)
static inline i32 ratio15(i32 e, i32 d) {
    u32 r = (u32)e << 15, q = 0;
    for (int b = 14; b >= 0; --b) { const u32 t = (u32)d << b; if (r >= t) { r -= t; q |= 1u << b; } }
    return (i32)q;
}

struct Shaper { i32 controls[4], fast, slow, gain; u32 started; };

static inline void targets_of(i32 t[4], const int v[4]) {
    t[0] = (q31_of(v[V_ATTACK]) >> 15) - 32768;
    t[1] = (q31_of(v[V_SUSTAIN]) >> 15) - 32768;
    t[2] = q31_of(v[V_DRIVE]) >> 16;
    t[3] = q31_of(v[V_OUTPUT]) >> 15;
}

// the followers and the gain for one frame's level (Q23); answers whether the frame is left as it came
static inline int follow(Shaper& s, const i32 t[4], i32 level, i32 response, i32 mode) {
    for (unsigned k = 0; k < 4; ++k) s.controls[k] = smooth(s.controls[k], t[k], 7);
    s.fast = smooth(s.fast, level, level > s.fast ? 2 + response : 6 + response);
    s.slow = smooth(s.slow, level, level > s.slow ? 7 + response : 10 + response);
    const i32 peak = s.fast >> 8;                                     // fast and slow are not negative
    const i32 excess = s.fast > s.slow ? (s.fast - s.slow) >> 8 : 0;
    const i32 attack = excess ? ratio15(excess, peak + 1) : 0, sustain = 32768 - attack;
    const i32 a = s.controls[0], b = s.controls[1];
    const i32 shaped = over2(a * attack, 15) + over2(b * sustain, 15);
    i32 gain = 32768 + (shaped >= 0 ? shaped * 3 : over2(shaped * 3, 2));
    if (gain > 131071) gain = 131071;
    s.gain = smooth(s.gain, gain, 4);
    return !s.controls[0] && !s.controls[1] && !s.controls[2] && s.controls[3] == 32768 && !mode && s.gain == 32768;
}

// one channel's sample, Q23 in, Q31 out (Mode: the clip, fixed for a block)
template<int Mode> static inline i32 shape_m(i32 x, i32 gain, i32 drive, i32 out) {
    x = gain_sample(x, gain);
    x += 7 * mulq(x, drive * 65536);
    if (Mode == 1) x = soft(x);
    else if (Mode == 2) x = x > FULL ? FULL : x < -FULL ? -FULL : x;
    x = mulq(x, out * 32768) * 2;
    return output(x);
}

// A block, the state in registers. Gliding: the knobs have not reached their targets yet (else the four glides,
// which would change nothing, are left out).
template<int Mode, bool Gliding> __attribute__((noinline))
static void run(Shaper& s, const i32 t[4], int* __restrict left, int* __restrict right, u32 frames, i32 response) {
    i32 c0 = s.controls[0], c1 = s.controls[1], c2 = s.controls[2], c3 = s.controls[3];
    i32 fast = s.fast, slow = s.slow, g = s.gain;
    const i32 t0 = t[0], t1 = t[1], t2 = t[2], t3 = t[3];
    const i32 fu = 2 + response, fd = 6 + response, su = 7 + response, sd = 10 + response;
    for (u32 i = 0; i < frames; ++i) {
        if (Gliding) { c0 = smooth(c0, t0, 7); c1 = smooth(c1, t1, 7); c2 = smooth(c2, t2, 7); c3 = smooth(c3, t3, 7); }
        const i32 l = over2(left[i], 8), r = over2(right[i], 8);
        const i32 ml = magnitude(l), mr = magnitude(r);
        const i32 level = ml > mr ? ml : mr;
        fast = smooth(fast, level, level > fast ? fu : fd);
        slow = smooth(slow, level, level > slow ? su : sd);
        const i32 peak = fast >> 8;
        const i32 excess = fast > slow ? (fast - slow) >> 8 : 0;
        const i32 attack = excess ? ratio15(excess, peak + 1) : 0, sustain = 32768 - attack;
        const i32 shaped = over2(c0 * attack, 15) + over2(c1 * sustain, 15);
        i32 gain = 32768 + (shaped >= 0 ? shaped * 3 : over2(shaped * 3, 2));
        if (gain > 131071) gain = 131071;
        g = smooth(g, gain, 4);
        if (!c0 && !c1 && !c2 && c3 == 32768 && !Mode && g == 32768) continue;
        left[i] = shape_m<Mode>(l, g, c2, c3);
        right[i] = shape_m<Mode>(r, g, c2, c3);
    }
    s.controls[0] = c0; s.controls[1] = c1; s.controls[2] = c2; s.controls[3] = c3;
    s.fast = fast; s.slow = slow; s.gain = g;
}
template<int Mode> static void run_mode(Shaper& s, const i32 t[4], int* left, int* right, u32 frames, i32 response) {
    if (s.controls[0] == t[0] && s.controls[1] == t[1] && s.controls[2] == t[2] && s.controls[3] == t[3]) run<Mode, false>(s, t, left, right, frames, response);
    else run<Mode, true>(s, t, left, right, frames, response);
}

// one channel's sample, Q23 in, Q31 out
static inline i32 shape(const Shaper& s, i32 x, i32 mode) {
    x = gain_sample(x, s.gain);
    x += 7 * mulq(x, s.controls[2] * 65536);
    if (mode == 1) x = soft(x);
    else if (mode == 2) x = x > FULL ? FULL : x < -FULL ? -FULL : x;
    x = mulq(x, s.controls[3] * 32768) * 2;
    return output(x);
}

// ---------------------------------------------------------------- the sound (audio thread)
struct State { Shaper s; };
enum { STATE_BYTES = 64 };
static_assert(sizeof(State) <= STATE_BYTES, "the recipe's state_bytes");

static volatile i32 shown_gain = 32768;                                // the page's: the shown place's gain, Q15

extern "C" void vefftransient_process(const Op1fEffectBlock* now) OP1F_NAMED("vefftransient_process");
extern "C" void vefftransient_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || now->state == 0) return;
    Shaper& s = ((State*)now->state)->s;
    if (now->fresh || !now->on) s.started = 0;
    if (!now->on) return;                                              // off: the sound as it came
    const volatile int* e = extras_of(now->place);
    const i32 response = e ? held(e[E_RESPONSE], 0, 2) : EXTRA_START[E_RESPONSE];
    const i32 mode = e ? held(e[E_CLIP], 0, 2) : EXTRA_START[E_CLIP];
    int v[4];
    for (int k = 0; k < 4; ++k) v[k] = now->values[k];
    i32 t[4];
    targets_of(t, v);
    if (!s.started) {
        s.fast = s.slow = 0; s.gain = 32768;
        for (unsigned k = 0; k < 4; ++k) s.controls[k] = t[k];
        s.started = 1;
    }
    int* left = now->left; int* right = now->right;
    const u32 frames = now->frames > (u32)BLOCK ? (u32)BLOCK : now->frames;
    if (mode == 1) run_mode<1>(s, t, left, right, frames, response);
    else if (mode == 2) run_mode<2>(s, t, left, right, frames, response);
    else run_mode<0>(s, t, left, right, frames, response);
    const u32 sw = shown_where, pl = now->place;
    if (pl == sw || (pl >= 32u && sw >= 32u)) shown_gain = s.gain;
}

extern "C" void vefftransient_reset(unsigned place, void* state) OP1F_NAMED("vefftransient_reset");
extern "C" void vefftransient_reset(unsigned place, void* state) {
    (void)place;
    if (state == 0) return;
    u32* w = (u32*)state;
    for (u32 i = 0; i < (u32)(STATE_BYTES >> 2); ++i) w[i] = 0;
}

// ---------------------------------------------------------------- told by the base (display thread)
extern "C" void vefftransient_shown(unsigned where, unsigned how) OP1F_NAMED("vefftransient_shown");
extern "C" void vefftransient_shown(unsigned where, unsigned how) { shown_where = where; shown_how = how; }

#if EXTRAS
static volatile u32 reread[SLOT_WORDS];
static u32 place_of(unsigned where, unsigned which) {
    if (where == (unsigned)OP1F_KEEP_SYNTH) return which & 7u;
    if (where == (unsigned)OP1F_KEEP_DRUM) return 8u + (which & 7u);
    if (where == (unsigned)OP1F_KEEP_MASTER) return 16u;
    if (where == (unsigned)OP1F_KEEP_HOSTED) return (u32)OP1F_PLACE_HOSTED + which;
    return 0xffffffffu;
}

extern "C" void vefftransient_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("vefftransient_changed");
extern "C" void vefftransient_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    const u32 p = place_of(where, which);
    { const u32 s = slot_of(p); if (s < (u32)SLOTS) bit_on(reread, s); }
}
#endif

// ---------------------------------------------------------------- the keys (input thread)
static volatile int pending_turn[4];
static volatile u32 pending_click;                                     // bits 0..3: a press; bits 4..7: shift and a press

extern "C" int vefftransient_input(const Op1fInput* e) OP1F_NAMED("vefftransient_input");
extern "C" int vefftransient_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine) return 0;
    if (e->what == (u32)OP1F_TURN && e->key < 4 && e->shift) {
#if EXTRAS
        const int steps = e->turn >> 10;
        if (steps && e->key < (u32)EXTRAS) pending_turn[e->key] += steps;
#endif
        return 1;
    }
    if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)CLICK_FIRST && e->key <= (u32)CLICK_LAST) {
        const u32 knob = e->key - (u32)CLICK_FIRST;
        pending_click |= (e->what == (u32)OP1F_DOWN_SHIFT || e->shift) ? 16u << knob : 1u << knob;
        return 1;
    }
    if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)PRESS_FIRST && e->key <= (u32)PRESS_LAST) return 1;
    return 0;
}

// ---------------------------------------------------------------- texts
static char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char* put_number(char* p, int v) {
    if (v < 0) { *p++ = '-'; v = -v; }
    char d[12]; int k = 0; u32 n = (u32)v;
    do { u32 tens = 0; while (n >= 10u) { n -= 10u; ++tens; __asm__("" : "+r"(n)); } d[k++] = (char)('0' + n); n = tens; } while (n && k < 11);
    while (k) *p++ = d[--k];
    *p = 0; return p;
}
static inline int frac100(int v) { return (held(v, 0, 100) * 10486) >> 10; }   // 0..100 to 0..1024

#if EXTRAS
// ---------------------------------------------------------------- the values kept with the sound (display thread)
static void extras_start(u32 p) { for (int k = 0; k < EXTRAS; ++k) extra[p][k] = EXTRA_START[k]; }

static int read_member(const char* t, char name, int* out) {
    for (; *t; ++t) {
        if (t[0] == '"' && t[1] == name && t[2] == '"') {
            const char* q = t + 3;
            while (*q == ' ' || *q == ':') ++q;
            int sign = 1, v = 0, any = 0;
            if (*q == '-') { sign = -1; ++q; }
            while (*q >= '0' && *q <= '9' && v < 100000) { v = v * 10 + (*q - '0'); ++q; any = 1; }
            if (any) { *out = sign * v; return 1; }
            return 0;
        }
    }
    return 0;
}

static void where_of(u32 p, unsigned* where, unsigned* which) {
    if (p < 8u) { *where = OP1F_KEEP_SYNTH; *which = p; }
    else if (p < 16u) { *where = OP1F_KEEP_DRUM; *which = p - 8u; }
    else if (p == 16u) { *where = OP1F_KEEP_MASTER; *which = 0; }
    else { *where = OP1F_KEEP_HOSTED; *which = p - (u32)PLACES; }
}

static void extras_read(u32 p) {
    if (p >= (u32)PLACES) {                                            // a wagon's: {"e":"<2 hex a value>"}
        char t[48];
        extras_start(p);
        if (op1f_value_get(&op1f_card_vefftransient, OP1F_KEEP_HOSTED, p - (u32)PLACES, "e", t, sizeof t) > 0) {
            const char* q = t; while (*q && *q != '"') ++q; if (*q) ++q;
            for (int k = 0; k < EXTRAS; ++k) {
                int v = 0, ok = 1;
                for (int d = 0; d < 2; ++d) { const char c = q[d]; v = v * 16 + (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : (ok = 0)); }
                if (!ok) break;
                extra[p][k] = held(v - 128, 0, EXTRA_MOST[k]); q += 2;
            }
        }
        bit_on(extra_ready, p);
        return;
    }
    unsigned where, which;
    where_of(p, &where, &which);
    char text[96];
    extras_start(p);
    if (op1f_value_get(&op1f_card_vefftransient, where, which, KEY, text, sizeof text) > 0)
        for (int k = 0; k < EXTRAS; ++k) { int v; if (read_member(text, NAMES[k], &v)) extra[p][k] = held(v, 0, EXTRA_MOST[k]); }
    bit_on(extra_ready, p);
}

static volatile u32 unsaved[SLOT_WORDS];

static void extras_write(u32 p) {
    if (p >= (u32)PLACES) {
        static const char HEX[] = "0123456789abcdef";
        char t[48], * q = t; *q++ = '"';
        for (int k = 0; k < EXTRAS; ++k) { const u32 v = (u32)(extra[p][k] + 128) & 255u; *q++ = HEX[v >> 4]; *q++ = HEX[v & 15u]; }
        *q++ = '"'; *q = 0;
        if (op1f_value_set(&op1f_card_vefftransient, OP1F_KEEP_HOSTED, p - (u32)PLACES, "e", t) == 0) bit_off(unsaved, p);
        return;
    }
    unsigned where, which;
    where_of(p, &where, &which);
    char text[96], * q = text;
    *q++ = '{';
    for (int k = 0; k < EXTRAS; ++k) {
        *q++ = '"'; *q++ = NAMES[k]; *q++ = '"'; *q++ = ':';
        q = put_number(q, extra[p][k]); *q++ = ',';
    }
    put(q, "\"v\":1}");
    if (op1f_value_set(&op1f_card_vefftransient, where, which, KEY, text) == 0) bit_off(unsaved, p);
}
static inline int extra_at(u32 where, int k) { const u32 s = slot_of(where); return s < (u32)SLOTS ? extra[s][k] : EXTRA_START[k]; }
#endif

// ---------------------------------------------------------------- the page (display thread)
// The common Veff page (veff_ui.h). The picture: a drum hit's envelope (white, thin) as it comes in, and the same hit
// through the shaper as the sound would shape it (pink, filled, white edge), mirrored about the axis; recomputed when a
// value changes, through the very followers and gain of the sound. A pink tick on the left shows the live gain.
enum { PLOT_LEFT = 24, PLOT_RIGHT = 456, PLOT_HALF = 48, POINTS = 48, HIT = 8832, HIT_STEP = HIT / POINTS };

static inline int plot_x(int i) { return PLOT_LEFT + ((i * 589) >> 6); }   // 48 points over 24 .. 456
static inline int plot_h(i32 q23) { return (int)(((q23 >> 8) * PLOT_HALF) >> 15); }

static void icon_transient(void* c, unsigned colour) {                 // a spike and its tail, top right
    const int x = 432, y = 10;
    op1f_paint_line(c, x + 2, y + 22, x + 8, y + 22, 1, colour);
    op1f_paint_line(c, x + 8, y + 22, x + 11, y + 1, 1, colour);
    int px = x + 11, py = y + 1;
    for (int i = 1; i <= 12; ++i) {
        const int nx = x + 11 + i * 2, ny = y + 22 - ((21 * (12 - i) * (12 - i)) >> 7) - 0;
        op1f_paint_line(c, px, py, nx, ny < y + 1 ? y + 1 : ny, 1, colour);
        px = nx; py = ny;
    }
    op1f_paint_line(c, px, py, x + 38, y + 22, 1, colour);
}

static const char* const KNOB_NAMES[4] = { "ATTACK", "SUSTAIN", "DRIVE", "OUTPUT" };
static const char* const EXTRA_NAMES[4] = { "RESPONSE", "CLIP", 0, 0 };
static const char* const RESPONSE_NAMES[3] = { "FAST", "MED", "SLOW" };
static const char* const CLIP_NAMES[3] = { "OFF", "SOFT", "HARD" };

static void paint(void* canvas, u32 where, u32 how, int shift) {
    int v[4];
    for (u32 i = 0; i < 4u; ++i) if (op1f_param_heard(&op1f_card_vefftransient, ASK_EFFECT, where, i, &v[i]) != 0) v[i] = PRESSED[i];
    int x[EXTRAS];
    for (int k = 0; k < EXTRAS; ++k) x[k] = held(extra_at(where, k), 0, EXTRA_MOST[k]);
    static char texts[4][16];
    veffui::Column col[4];
    for (int c = 0; c < 4; ++c) {
        char* q = texts[c];
        int fr = 0;
        *q = 0;
        if (!shift) {
            const int h = held(v[c], 0, 100);
            if (c == V_ATTACK || c == V_SUSTAIN) { const int p = (h - 50) * 2; if (p > 0) q = put(q, "+"); q = put_number(q, p); put(q, "%"); }
            else if (c == V_DRIVE) { q = put_number(q, h); put(q, "%"); }
            else { q = put_number(q, h * 2); put(q, "%"); }
            fr = frac100(h);
        } else if (c == E_RESPONSE) { put(q, RESPONSE_NAMES[x[c]]); fr = x[c] * 512; }
        else if (c == E_CLIP) { put(q, CLIP_NAMES[x[c]]); fr = x[c] * 512; }
        col[c].label = shift ? EXTRA_NAMES[c] : KNOB_NAMES[c];
        col[c].value = texts[c];
        col[c].frac = fr;
    }
    const int on = (how & (u32)OP1F_SHOWN_OFF) ? 0 : 1;
    veffui::page(canvas, "TRANSIENT", -1, col, shift ? "SHIFT" : 0, on);
    icon_transient(canvas, VEFF_WHITE);

    // the hit through the shaper, kept until a value changes
    static int key[6] = { -1, -1, -1, -1, -1, -1 };
    static i32 hin[POINTS], hout[POINTS];
    if (key[0] != v[0] || key[1] != v[1] || key[2] != v[2] || key[3] != v[3] || key[4] != x[0] || key[5] != x[1]) {
        for (int k = 0; k < 4; ++k) key[k] = v[k];
        key[4] = x[0]; key[5] = x[1];
        i32 t[4];
        targets_of(t, v);
        Shaper s;
        s.fast = s.slow = 0; s.gain = 32768; s.started = 1;
        for (int k = 0; k < 4; ++k) s.controls[k] = t[k];
        i32 body = 0, click = 0;                                       // a slow body and a fast click, Q23
        int j = 0;
        for (int n = 0; n < HIT; ++n) {
            if (n == 64) { body = 2600000; click = 4600000; }          // the hit lands a little after the start
            const i32 lv = body + click;
            body -= body >> 12; click -= click >> 8;
            follow(s, t, lv, x[E_RESPONSE], x[E_CLIP]);
            if (n == j * HIT_STEP + HIT_STEP / 2 && j < POINTS) {
                hin[j] = lv;
                i32 o = shape(s, lv, x[E_CLIP]) >> 8;
                hout[j] = o < 0 ? -o : o;
                ++j;
            }
        }
    }
    const unsigned ink = on ? VEFF_PINK : VEFF_GREY, white = on ? VEFF_WHITE : VEFF_GREY;
    const int ax = veffui::VEFF_AXIS_Y;
    for (int i = 1; i < POINTS; ++i) {                                 // the shaped hit, filled
        const int x0 = plot_x(i - 1), x1 = plot_x(i);
        const int h = (plot_h(hout[i - 1]) + plot_h(hout[i])) >> 1;
        if (h) op1f_paint_box(canvas, x0, ax - h, x1 - x0 + 1, 2 * h, on ? veffui::pink(150) : veffui::dim(0x85, 0x83, 0x8b, 80));
    }
    veffui::axis(canvas, white);
    for (int i = 1; i < POINTS; ++i) {
        const int x0 = plot_x(i - 1), x1 = plot_x(i);
        const int a0 = plot_h(hin[i - 1]), a1 = plot_h(hin[i]), b0 = plot_h(hout[i - 1]), b1 = plot_h(hout[i]);
        op1f_paint_line(canvas, x0, ax - a0, x1, ax - a1, 1, white);
        op1f_paint_line(canvas, x0, ax + a0, x1, ax + a1, 1, white);
        op1f_paint_line(canvas, x0, ax - b0, x1, ax - b1, 2, white);
        op1f_paint_line(canvas, x0, ax + b0, x1, ax + b1, 2, white);
    }
    {   // the live gain: 0 .. 4x up the left edge, 1x at the middle of the half
        const i32 g = shown_gain;
        const int y = ax - (int)((held(g, 0, 131071) * PLOT_HALF) >> 17);
        op1f_paint_box(canvas, 12, y - 1, 8, 3, ink);
        op1f_paint_line(canvas, 16, ax, 16, ax - PLOT_HALF, 1, veffui::white(90));
    }
    veffui::sparkles(canvas);
}

static struct { u32 asked; } f;

extern "C" void vefftransient_frame(const Op1fFrame* now) OP1F_NAMED("vefftransient_frame");
extern "C" void vefftransient_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    {   // our own black page stands in for the effect page, so the base prints no name over it
        static void* page_doc; static u32 page_tried, page_stood;
        if (!page_tried) { page_tried = 1; page_doc = op1f_picture(&op1f_card_vefftransient, "vefftransientpage.svg"); }
        if (page_doc && !page_stood) page_stood = (u32)op1f_page_stand_in(&op1f_card_vefftransient, ASK_EFFECT, page_doc);
    }
    if (!f.asked) {
        f.asked = 1;
#if EXTRAS
        { for (u32 p = 0; p < (u32)SLOTS; ++p) extras_start(p); for (u32 p = (u32)PLACES; p < (u32)SLOTS; ++p) bit_on(extra_ready, p); }
#endif
        op1f_log(3, LOG_FILE, 1, "vefftransient: ready");
    }
    const u32 how = shown_how, where = shown_where;
#if EXTRAS
    const u32 riding = (u32)op1f_riding(&op1f_card_vefftransient, ASK_EFFECT);
    u32 todo[SLOT_WORDS];
    for (u32 i = 0; i < (u32)SLOT_WORDS; ++i) { todo[i] = reread[i]; reread[i] &= ~todo[i]; }
    todo[0] |= riding & ~extra_ready[0] & ((1u << PLACES) - 1u);
    for (u32 p = 0; p < (u32)SLOTS; ++p) if (bit_of(todo, p)) extras_read(p);
    const u32 ws = slot_of(where);
    if ((how & (u32)OP1F_SHOWN_UP) && ws < (u32)SLOTS) {
        for (int k = 0; k < EXTRAS; ++k) {
            const int t = pending_turn[k];
            if (!t) continue;
            pending_turn[k] -= t;
            extra[ws][k] = held(extra[ws][k] + t, 0, EXTRA_MOST[k]);
            bit_on(unsaved, ws);
        }
        const u32 clicks = pending_click;
        pending_click &= ~clicks;
        for (int k = 0; k < 4; ++k) {
            if (clicks >> k & 1u) op1f_param_set(&op1f_card_vefftransient, ASK_EFFECT, where, (unsigned)k, PRESSED[k]);
            if (k < EXTRAS && (clicks >> (4 + k) & 1u)) { extra[ws][k] = EXTRA_START[k]; bit_on(unsaved, ws); }
        }
    } else {
        for (int k = 0; k < 4; ++k) pending_turn[k] = 0;
        pending_click = 0;
    }
    for (u32 p = 0; p < (u32)SLOTS; ++p) if (bit_of(unsaved, p)) extras_write(p);
#else
    if (how & (u32)OP1F_SHOWN_UP) {
        const u32 clicks = pending_click;
        pending_click &= ~clicks;
        for (int k = 0; k < 4; ++k) if (clicks >> k & 1u) op1f_param_set(&op1f_card_vefftransient, ASK_EFFECT, where, (unsigned)k, PRESSED[k]);
    } else pending_click = 0;
#endif
    if (now->page == &op1f_card_vefftransient && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP))
        paint(now->canvas, where, how, now->shift != 0);
}
