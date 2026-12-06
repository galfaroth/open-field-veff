// veffsmear: a spectral smear, as an effect of the unit's own lists (level 8 of open-field's base, with level 10 for
// the page). A port of the OP-XY effect "Spectral Smear by Veff" (open-xy/local/effect-plans/open-xy-spectral-smear/
// fx.cpp): the same process and the same arithmetic. It changes no place of the firmware and names no address of it.
//
// What the owner meets:
//   `veffsmear` in the unit's lists of effects (shift and T3 on a sound, the master's list on the mixer), and on every
//   wagon of fx train. It stands on the unit's `punch`.
//   The four knobs: SMEAR (the spectral memory), SPREAD (neighbour-bin diffusion), TONE (a darkening tilt), LEVEL.
//   With shift held, the value kept with the sound (level 7, `veffsmear_set`): DRY (0 .. 100 %, 0 at the start). The
//   OP-XY's effect is a send whose return is wet only, beside the stock dry path; here it sits in line, so DRY adds
//   the input back, 128 samples late like the wet (no comb), for the send's dry path.
//   A press of a knob: smear 0, spread 0, tone 0, level 100. With shift: dry to 0.
//
// The effect is a 128-point short-time spectral process (Hann analysis, 64-sample hop, overlap-add). Every per-bin
// operation it applies is diagonal in the frame's time domain, so each frame is processed there exactly, with no
// transform:
//   phase-propagated memory  (-1)^k H[k]        = the previous frame rotated by 64
//   neighbor-bin diffusion   (1-s)Y[k]+s(Y[k-1]+Y[k+1])/2  = the frame times 1 - spread * hann[n]
//   tone tilt                g(k)               = a symmetric 5-tap circular FIR
// The unit's block is 64 frames, one hop: each block delivers the overlap-add of the frame before. Latency: 128
// samples (the first block after a start or a switch on is silent). Signals are held at half scale. On the audio
// thread: no division, no 64-bit multiply, no float.

#include "build_r6e_card.h"
#include "veff_ui.h"

typedef unsigned int u32;
typedef int i32;

enum { ASK_EFFECT = 0, ASK_KEEPS = 1, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36 };
enum { CLICK_FIRST = 54, CLICK_LAST = 57, PRESS_FIRST = 61, PRESS_LAST = 64 };
enum { CHANNELS = 2, BLOCK = 64 };
enum { PLACES = 17 };
static const char LOG_FILE[] = "op1f/veffsmear.cpp";

extern "C" const Op1fCard op1f_card_veffsmear OP1F_NAMED("op1f_card_veffsmear");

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

enum { V_SMEAR = 0, V_SPREAD = 1, V_TONE = 2, V_LEVEL = 3 };
#define EXTRAS 1
enum { E_DRY = 0 };
static const int EXTRA_START[EXTRAS] = { 0 };                          // the OP-XY's return is wet only: dry 0
static const int EXTRA_MOST[EXTRAS] = { 100 };
static const char NAMES[EXTRAS] = { 'd' };
static const char KEY[] = "veffsmear_set";
static const int PRESSED[4] = { 0, 0, 0, 100 };                        // smear 0, spread 0, tone 0, level 100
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

// ---------------------------------------------------------------- the smear (audio thread)
static const i32 MAXQ = 0x7fffffff;
static inline i32 halfq(i32 v) { return v >> 1; }
static const i32 WINDOW[64] = {
    0, 1293369, 5170360, 11621634, 20631648, 32178697, 46234962, 62766582,
    81733730, 103090711, 126786077, 152762742, 180958126, 211304304, 243728170, 278151611,
    314491699, 352660887, 392567222, 434114566, 477202828, 521728205, 567583432, 614658038,
    662838617, 712009098, 762051025, 812843842, 864265185, 916191176, 968496721, 1021055809,
    1073741823, 1126427838, 1178986926, 1231292471, 1283218462, 1334639805, 1385432622, 1435474549,
    1484645030, 1532825609, 1579900215, 1625755442, 1670280819, 1713369081, 1754916425, 1794822760,
    1832991948, 1869332036, 1903755477, 1936179343, 1966525521, 1994720905, 2020697570, 2044392936,
    2065749917, 2084717065, 2101248685, 2115304950, 2126851999, 2135862013, 2142313287, 2146190278,
};
enum { TRANSFORM = 128, HALF_FRAME = TRANSFORM / 2, PAD = 3 };
// Per channel: two input half-frames, the last processed frame and the next block's overlap-added output; then one
// shared padded tone frame.
enum { CHANNEL_WORDS = TRANSFORM * 2 + TRANSFORM / 2, BUFFER_WORDS = CHANNEL_WORDS * 2 + TRANSFORM + 6 };
static const i32 TONE_NEAR = 966367642, TONE_FAR = 107374182;          // 0.45 and 0.05: weights of z[n+-1] and z[n+-3] pair sums
static const i32 SILENCE[TRANSFORM] = { 0 };                           // the input and frame before the first one after reset

static inline i32 control(i32 value) { return value < 0 ? 0 : value; }
static inline i32 glide(i32 value, i32 target) { const i32 d = target - value; return value + (d / 64 ? d / 64 : (d > 0) - (d < 0)); }

// Analysis window, spectral memory and diffusion. Frame sample j pairs with j+64: each takes its memory from the
// other's previous value, so out may be memory. A final frame also overlaps its first half with the previous frame's
// second half: pending is the next block's output, at half scale.
template<bool diffuse, bool final>
__attribute__((noinline)) static void analyse(const i32* __restrict prev, const i32* __restrict cur, const i32* memory, i32* out,
                                              i32* __restrict pending, i32 retain, i32 spread) {
    for (u32 j = 0; j < (u32)HALF_FRAME; ++j) {
        const i32 w0 = WINDOW[j], w1 = MAXQ - w0;
        const i32 a = memory[j], b = memory[j + HALF_FRAME];
        const i32 x0 = mulq(prev[j], w0), x1 = mulq(cur[j], w1);
        i32 y0 = x0 + mulq(b - x0, retain), y1 = x1 + mulq(a - x1, retain);
        if (diffuse) {
            y0 = mulq(y0, MAXQ - mulq(spread, w0));
            y1 = mulq(y1, MAXQ - mulq(spread, w1));
        }
        out[j] = y0; out[j + HALF_FRAME] = y1;
        if (final) pending[j] = addq(y0, b);
    }
}
// Tone: circular FIR over the frame with gain 1 - tone*(1/2 - .45cos(pi k/64) - .05cos(3pi k/64)) at bin k, from 1
// at DC to 1 - tone at Nyquist. frame holds z[-3..130], wrapped.
static inline i32 darken(const i32* z, i32 amount) {
    const i32 centre = z[PAD];
    const i32 target = mulq(z[PAD - 1] + z[PAD + 1], TONE_NEAR) + mulq(z[0] + z[2 * PAD], TONE_FAR);
    return centre + mulq(target - centre, amount);
}
__attribute__((noinline)) static void tone(const i32* __restrict frame, const i32* memory, i32* history, i32* __restrict pending, i32 amount) {
    for (u32 n = 0; n < (u32)HALF_FRAME; ++n) { const i32 h = darken(frame + n, amount); pending[n] = addq(h, memory[n + HALF_FRAME]); history[n] = h; }
    for (u32 n = HALF_FRAME; n < (u32)TRANSFORM; ++n) history[n] = darken(frame + n, amount);
}
static void frame(i32* channel, i32* scratch, u32 phase, bool fresh, i32 retain, i32 spread, i32 amount) {
    i32* history = channel + TRANSFORM; i32* pending = history + TRANSFORM;
    const i32* cur = channel + phase * HALF_FRAME;
    const i32* prev = fresh ? SILENCE : channel + (phase ^ 1) * HALF_FRAME;
    const i32* memory = fresh ? SILENCE : history;
    if (amount) {
        i32* out = scratch + PAD;
        if (spread) analyse<true, false>(prev, cur, memory, out, pending, retain, spread);
        else analyse<false, false>(prev, cur, memory, out, pending, retain, spread);
        for (u32 i = 0; i < (u32)PAD; ++i) { scratch[i] = scratch[TRANSFORM + i]; scratch[TRANSFORM + PAD + i] = scratch[PAD + i]; }
        tone(scratch, memory, history, pending, amount);
    } else if (spread) analyse<true, true>(prev, cur, memory, history, pending, retain, spread);
    else analyse<false, true>(prev, cur, memory, history, pending, retain, spread);
}
// Returns the pending overlap-add at full scale and level, and keeps the input at half scale.
template<bool gliding>
__attribute__((noinline)) static i32 deliver(const i32* __restrict pending_l, const i32* __restrict pending_r,
                                             i32* __restrict in_l, i32* __restrict in_r, int* left, int* right, i32 level, i32 target, i32 dry, i32* peak) {
    i32 most = 0;
    for (u32 i = 0; i < (u32)BLOCK; ++i) {
        if (gliding) level = glide(level, target);
        const i32 l = pending_l[i], r = pending_r[i];
        // the input slot still holds the input of 128 samples ago (half scale): the dry path, as late as the wet
        const i32 dl = in_l[i], dr = in_r[i];
        in_l[i] = halfq(left[i]); in_r[i] = halfq(right[i]);
        i32 ol = mulq(addq(l, l), level), or_ = mulq(addq(r, r), level);
        if (dry) { ol = addq(ol, mulq(addq(dl, dl), dry)); or_ = addq(or_, mulq(addq(dr, dr), dry)); }
        left[i] = ol; right[i] = or_;
        const i32 a = ol < 0 ? ~ol : ol;
        if (a > most) most = a;
    }
    *peak = most;
    return level;
}

struct State { u32 phase, initialized; i32 level; u32 spare; };
enum { HEAD_WORDS = 4, STATE_BYTES = 4096 };
static_assert(sizeof(State) == HEAD_WORDS * 4 && (HEAD_WORDS + BUFFER_WORDS) * 4 <= STATE_BYTES, "the recipe's state_bytes");

static volatile i32 shown_peak;                                        // the page's: the shown place's output peak

extern "C" void veffsmear_process(const Op1fEffectBlock* now) OP1F_NAMED("veffsmear_process");
extern "C" void veffsmear_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || now->state == 0) return;
    State& s = *(State*)now->state;
    if (now->fresh || !now->on) { s.phase = 0; s.initialized = 0; s.level = 0; }
    if (!now->on || now->frames != (u32)BLOCK) return;                // off: the sound as it came; the process is for 64-frame hops
    int* left = now->left; int* right = now->right;
    // Per channel: input halves [0,128), last frame [128,256), next block's output [256,320). The first block after
    // reset reads none of them: it outputs silence and analyses against silence, writing every word a later block
    // reads, so nothing is cleared.
    i32* l = (i32*)now->state + HEAD_WORDS; i32* r = l + CHANNEL_WORDS; i32* scratch = r + CHANNEL_WORDS;
    const bool fresh = !s.initialized;
    i32* in_l = l + s.phase * HALF_FRAME; i32* in_r = r + s.phase * HALF_FRAME;
    i32 p[4];
    for (int k = 0; k < 4; ++k) p[k] = q31_of(now->values[k]);
    const i32 target = control(p[V_LEVEL]);
    const volatile int* e = extras_of(now->place);
    const i32 dry = q31_of(e ? e[E_DRY] : EXTRA_START[E_DRY]);
    i32 peak = 0;
    if (fresh) {
        for (u32 i = 0; i < (u32)BLOCK; ++i) {
            s.level = glide(s.level, target);
            in_l[i] = halfq(left[i]); in_r[i] = halfq(right[i]); left[i] = right[i] = 0;
        }
    } else if (s.level == target) deliver<false>(l + 2 * TRANSFORM, r + 2 * TRANSFORM, in_l, in_r, left, right, target, target, dry, &peak);
    else s.level = deliver<true>(l + 2 * TRANSFORM, r + 2 * TRANSFORM, in_l, in_r, left, right, s.level, target, dry, &peak);
    i32 remaining = MAXQ - control(p[V_SMEAR]);
    remaining = mulq(remaining, remaining); remaining = mulq(remaining, remaining);
    const i32 retain = mulq(MAXQ - remaining, 2141041197);
    const i32 spread = control(p[V_SPREAD]), amount = control(p[V_TONE]) / 2;
    frame(l, scratch, s.phase, fresh, retain, spread, amount);
    frame(r, scratch, s.phase, fresh, retain, spread, amount);
    s.phase ^= 1; s.initialized = 1;
    const u32 sw = shown_where, pl = now->place;
    if (pl == sw || (pl >= 32u && sw >= 32u)) shown_peak = peak;
}

extern "C" void veffsmear_reset(unsigned place, void* state) OP1F_NAMED("veffsmear_reset");
extern "C" void veffsmear_reset(unsigned place, void* state) {
    (void)place;
    if (state == 0) return;
    u32* w = (u32*)state;
    for (u32 i = 0; i < (u32)HEAD_WORDS; ++i) w[i] = 0;               // the buffer needs no clearing (see above)
}

// ---------------------------------------------------------------- told by the base (display thread)
extern "C" void veffsmear_shown(unsigned where, unsigned how) OP1F_NAMED("veffsmear_shown");
extern "C" void veffsmear_shown(unsigned where, unsigned how) { shown_where = where; shown_how = how; }

#if EXTRAS
static volatile u32 reread[SLOT_WORDS];
static u32 place_of(unsigned where, unsigned which) {
    if (where == (unsigned)OP1F_KEEP_SYNTH) return which & 7u;
    if (where == (unsigned)OP1F_KEEP_DRUM) return 8u + (which & 7u);
    if (where == (unsigned)OP1F_KEEP_MASTER) return 16u;
    if (where == (unsigned)OP1F_KEEP_HOSTED) return (u32)OP1F_PLACE_HOSTED + which;
    return 0xffffffffu;
}

extern "C" void veffsmear_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("veffsmear_changed");
extern "C" void veffsmear_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    const u32 p = place_of(where, which);
    { const u32 s = slot_of(p); if (s < (u32)SLOTS) bit_on(reread, s); }
}
#endif

// ---------------------------------------------------------------- the keys (input thread)
static volatile int pending_turn[4];
static volatile u32 pending_click;                                     // bits 0..3: a press; bits 4..7: shift and a press

extern "C" int veffsmear_input(const Op1fInput* e) OP1F_NAMED("veffsmear_input");
extern "C" int veffsmear_input(const Op1fInput* e) {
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
        if (op1f_value_get(&op1f_card_veffsmear, OP1F_KEEP_HOSTED, p - (u32)PLACES, "e", t, sizeof t) > 0) {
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
    if (op1f_value_get(&op1f_card_veffsmear, where, which, KEY, text, sizeof text) > 0)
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
        if (op1f_value_set(&op1f_card_veffsmear, OP1F_KEEP_HOSTED, p - (u32)PLACES, "e", t) == 0) bit_off(unsaved, p);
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
    if (op1f_value_set(&op1f_card_veffsmear, where, which, KEY, text) == 0) bit_off(unsaved, p);
}
static inline int extra_at(u32 where, int k) { const u32 s = slot_of(where); return s < (u32)SLOTS ? extra[s][k] : EXTRA_START[k]; }
#endif

// ---------------------------------------------------------------- the page (display thread)
// The common Veff page (veff_ui.h). The picture: a spectrum of bars (a few harmonics) as the smear treats them: SPREAD
// diffuses each peak into its neighbours, TONE tilts the top down, SMEAR leaves fading ghosts of the bars behind,
// LEVEL scales them; the bars breathe with the sound that comes out.
enum { BARS = 36, BAR_W = 10, BAR_GAP = 12, BARS_LEFT = 24, PLOT_HALF = 48 };

static void icon_smear(void* c, unsigned colour) {                     // three bars and their smudge, top right
    const int x = 432, y = 10;
    static const signed char H[7] = { 6, 14, 20, 12, 18, 8, 4 };
    for (int i = 0; i < 7; ++i) op1f_paint_line(c, x + 4 + i * 5, y + 22, x + 4 + i * 5, y + 22 - H[i], i & 1 ? 1 : 2, colour);
}

static const char* const KNOB_NAMES[4] = { "SMEAR", "SPREAD", "TONE", "LEVEL" };

static void paint(void* canvas, u32 where, u32 how, int shift) {
    int v[4];
    for (u32 i = 0; i < 4u; ++i) if (op1f_param_heard(&op1f_card_veffsmear, ASK_EFFECT, where, i, &v[i]) != 0) v[i] = PRESSED[i];
    static char texts[4][16];
    veffui::Column col[4];
    for (int c = 0; c < 4; ++c) {
        const int h = shift ? (c < EXTRAS ? held(extra_at(where, c), 0, 100) : 0) : held(v[c], 0, 100);
        char* q = put_number(texts[c], h); put(q, "%");
        if (shift && c >= EXTRAS) texts[c][0] = 0;
        col[c].label = shift ? (c < EXTRAS ? "DRY" : 0) : KNOB_NAMES[c];
        col[c].value = texts[c];
        col[c].frac = frac100(h);
    }
    const int on = (how & (u32)OP1F_SHOWN_OFF) ? 0 : 1;
    veffui::page(canvas, "SMEAR", -1, col, shift ? "SHIFT" : 0, on);
    icon_smear(canvas, VEFF_WHITE);

    static i32 env;                                                    // Q31, follows the output's peak, slowly
    env += (shown_peak >> 4) - (env >> 4);
    const int smear = held(v[V_SMEAR], 0, 100), spread = held(v[V_SPREAD], 0, 100), tone = held(v[V_TONE], 0, 100), lev = held(v[V_LEVEL], 0, 100);
    // the dry bars: harmonics at 3, 7, 11, ... falling off, Q10 of the half height
    int dry[BARS], wet[BARS];
    for (int i = 0; i < BARS; ++i) dry[i] = 0;
    for (int h = 0; h < 8; ++h) { const int at = 3 + h * 4 + (h >> 1); if (at < BARS) dry[at] = 1024 - h * 100; }
    // spread: (1-s) y[k] + s (y[k-1] + y[k+1]) / 2, applied twice so it shows
    for (int pass = 0; pass < 2; ++pass) {
        int t[BARS];
        for (int i = 0; i < BARS; ++i) {
            const int nb = (i ? dry[i - 1] : 0) + (i < BARS - 1 ? dry[i + 1] : 0);
            t[i] = dry[i] + (((nb / 2 - dry[i]) * spread * 10) >> 10);
        }
        for (int i = 0; i < BARS; ++i) dry[i] = t[i];
    }
    int most = 1;
    for (int i = 0; i < BARS; ++i) if (dry[i] > most) most = dry[i];
    const int norm = (int)quotient(1u << 20, (u32)most);               // the tallest bar to full height
    for (int i = 0; i < BARS; ++i) {                                  // tone: from 1 at the left to 1 - tone at the right
        const int g = 1024 - ((tone * i * 29) >> 10);
        wet[i] = (((((dry[i] * norm) >> 10) * g) >> 10) * (20 + lev) * 9) >> 10;
    }
    static u32 tick;
    ++tick;
    const int breathe = 768 + (int)((env >> 21) & 1023) / 4 + (veffui::sin256((int)(tick * 3u)) >> 7);   // ~0.75 .. 1.1
    const int ax = veffui::VEFF_AXIS_Y + PLOT_HALF - 4;              // the bars stand on a floor below the axis
    const unsigned white = on ? VEFF_WHITE : VEFF_GREY;
    const int ghosts = (smear * 5) >> 7;                               // 0 .. 3 ghost copies, drifting right and fading
    for (int g = ghosts; g >= 1; --g) {
        const int a = (smear * 2 - g * 40) > 20 ? smear * 2 - g * 40 : 20;
        for (int i = 0; i < BARS; ++i) {
            const int hgt = (((wet[i] * breathe) >> 10) * (PLOT_HALF * 2 - 8) * (6 - g)) >> 12;
            if (hgt > 0) op1f_paint_box(canvas, BARS_LEFT + i * BAR_GAP + g * 6, ax - hgt, BAR_W, hgt, on ? veffui::pink(a) : veffui::dim(0x85, 0x83, 0x8b, 60));
        }
    }
    for (int i = 0; i < BARS; ++i) {
        const int hgt = (((wet[i] * breathe) >> 10) * (PLOT_HALF * 2 - 8)) >> 10;
        if (hgt > 0) {
            op1f_paint_box(canvas, BARS_LEFT + i * BAR_GAP, ax - hgt, BAR_W, hgt, on ? VEFF_PINK : VEFF_GREY);
            op1f_paint_line(canvas, BARS_LEFT + i * BAR_GAP, ax - hgt, BARS_LEFT + i * BAR_GAP + BAR_W - 1, ax - hgt, 1, white);
        }
    }
    op1f_paint_line(canvas, veffui::VEFF_AXIS_L, ax, veffui::VEFF_AXIS_R, ax, 1, white);
    veffui::sparkles(canvas);
}

static struct { u32 asked; } f;

extern "C" void veffsmear_frame(const Op1fFrame* now) OP1F_NAMED("veffsmear_frame");
extern "C" void veffsmear_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    {   // our own black page stands in for the effect page, so the base prints no name over it
        static void* page_doc; static u32 page_tried, page_stood;
        if (!page_tried) { page_tried = 1; page_doc = op1f_picture(&op1f_card_veffsmear, "veffsmearpage.svg"); }
        if (page_doc && !page_stood) page_stood = (u32)op1f_page_stand_in(&op1f_card_veffsmear, ASK_EFFECT, page_doc);
    }
    if (!f.asked) {
        f.asked = 1;
#if EXTRAS
        { for (u32 p = 0; p < (u32)SLOTS; ++p) extras_start(p); for (u32 p = (u32)PLACES; p < (u32)SLOTS; ++p) bit_on(extra_ready, p); }
#endif
        op1f_log(3, LOG_FILE, 1, "veffsmear: ready");
    }
    const u32 how = shown_how, where = shown_where;
#if EXTRAS
    const u32 riding = (u32)op1f_riding(&op1f_card_veffsmear, ASK_EFFECT);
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
            if (clicks >> k & 1u) op1f_param_set(&op1f_card_veffsmear, ASK_EFFECT, where, (unsigned)k, PRESSED[k]);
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
        for (int k = 0; k < 4; ++k) if (clicks >> k & 1u) op1f_param_set(&op1f_card_veffsmear, ASK_EFFECT, where, (unsigned)k, PRESSED[k]);
    } else pending_click = 0;
#endif
    if (now->page == &op1f_card_veffsmear && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP))
        paint(now->canvas, where, how, now->shift != 0);
}
