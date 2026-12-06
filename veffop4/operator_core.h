// operator_core.h: veffop4's DSP, a four-operator FM voice after Ableton's Operator. Calls nothing of the unit's,
// so tests/host_test.cpp builds it on a computer. Integer maths only (the unit has no float and no division).
//
//   Four oscillators A B C D. Each: a wave (sine, 4- and 8-bit sine, additive saws and squares of 3..64 harmonics and
//   their digital forms, triangle, digital triangle, looped and white noise), a coarse ratio (0.5, 1..48) and a fine
//   part, or a fixed frequency; a level; feedback; velocity and key scaling; its own envelope (attack, decay, sustain,
//   release from an initial level to a peak, loop modes none, loop, beat, sync, trigger) and a start phase.
//   Eleven algorithms route them. A filter (low, high, band pass, notch; 12 or 24 dB) with drive, its own envelope,
//   key and velocity tracking. An LFO (sine, square, triangle, saw up, saw down, sample and hold, noise; free or tempo
//   synced) to pitch, the filter and the oscillators' levels. A pitch envelope, transpose and fine tune. Tone (a lowpass
//   for brightness), time (all envelopes faster or slower), volume.
//   The unit adds its own envelope, the velocity, the pan and the mix afterwards.
#pragma once
#include "operator_tables.h"

namespace fm4 {

typedef unsigned int u32;
typedef int i32;

enum { FRAMES = 128, SUB = 32, STEPS = FRAMES / SUB, OPS = 4, ALGOS = 11 };

// ---- the values past the eight knobs: 96, kept with the sound. One oscillator's 16, then the rest.
enum { O_WAVE, O_COARSE, O_FINE, O_LEVEL, O_FIXED, O_FB, O_VEL, O_KEY,
       E_ATT, E_DEC, E_SUS, E_REL, E_INIT, E_PEAK, E_LOOP, E_PHASE, PER_OP };
enum { F_BASE = OPS * PER_OP,                                            // 64
       F_TYPE = F_BASE, F_SLOPE, F_DRIVE, F_KEY, F_ENV, F_VEL, F_LFO, F_SPARE,
       FE_ATT, FE_DEC, FE_SUS, FE_REL, FE_INIT, FE_PEAK, FE_LOOP, FE_SPARE,
       L_WAVE, L_RATE, L_SYNC, L_RETRIG, L_PITCH, L_FILT, L_AMP, L_DEST,
       P_AMT, P_ATT, P_DEC, P_INIT, P_END, P_DEST, G_TRANS, G_FINE, EXTRAS };   // 96
static_assert(EXTRAS == 96, "96 kept values");
// ---- the eight knobs (the unit's values, moved by its LFOs)
enum { K_ALGO, K_FM, K_CUT, K_RES, K_TIME, K_TONE, K_VOLUME, K_PATCH, KNOBS };

enum { W_SIN, W_SIN4, W_SIN8, W_SAW3, W_SAWD = W_SAW3 + 7, W_SQR3, W_SQRD = W_SQR3 + 7, W_TRI, W_TRID, W_NOISEL, W_NOISE, WAVES };
enum { LOOP_NONE, LOOP_LOOP, LOOP_BEAT, LOOP_SYNC, LOOP_TRIG, LOOPS };
enum { FT_OFF, FT_LP, FT_HP, FT_BP, FT_NOTCH, FTYPES };
enum { LW_SIN, LW_SQR, LW_TRI, LW_UP, LW_DOWN, LW_SH, LW_NOISE, LWAVES };
enum { D_ALL, D_A, D_B, D_C, D_D, D_MOD, D_CAR, DESTS };
enum { SYNCS = 9 };     // free, then 1/16 1/8 1/4 1/2 1 2 4 8 beats

// what modulates each oscillator (a bit an oscillator, A = bit 0) and which are heard, per algorithm. Operator's
// eleven, from one stack of four to four oscillators side by side.
struct Algo { unsigned char mod[OPS]; unsigned char car; };
static const Algo ALGO[ALGOS] = {
    { { 2, 4, 8, 0 }, 1 },        //  1  D > C > B > A
    { { 2, 12, 0, 0 }, 1 },       //  2  (C + D) > B > A
    { { 6, 0, 8, 0 }, 1 },        //  3  B + (D > C) > A
    { { 6, 8, 8, 0 }, 1 },        //  4  D > (B, C) > A
    { { 2, 0, 8, 0 }, 5 },        //  5  B > A, D > C
    { { 8, 8, 8, 0 }, 7 },        //  6  D > A, B, C
    { { 0, 0, 8, 0 }, 7 },        //  7  D > C, with A and B
    { { 14, 0, 0, 0 }, 1 },       //  8  (B + C + D) > A
    { { 0, 4, 8, 0 }, 3 },        //  9  D > C > B, with A
    { { 4, 0, 8, 0 }, 3 },        // 10  D > C > A, with B
    { { 0, 0, 0, 0 }, 15 },       // 11  all four heard
};

// ---- small maths. On the unit mulq is the fast form (veff-speed); the host's is exact.
#ifdef OP1F_HOST
static inline i32 mulq(i32 a, i32 b) { long long p = ((long long)a * b) >> 31; return p > 0x7fffffffLL ? 0x7fffffff : (i32)p; }
#else
static inline i32 mulq(i32 a, i32 b) {
    i32 r;
    __asm__("A1 = %1.H * %2.L (M), A0 = %1.H * %2.H;\n\t"
            "A1 += %2.H * %1.L (M);\n\t"
            "A1 = A1 >>> 15;\n\t"
            "%0 = (A0 += A1);" : "=d"(r) : "d"(a), "d"(b) : "A0", "A1");
    return r;
}
#endif
static inline int held(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// x << s, held to the Q31 range (no 64-bit maths: the unit's compiler would call a library for it)
static inline i32 shl_sat(i32 v, int s) { const i32 top = 0x7fffffff >> s; return v > top ? 0x7fffffff : v < -top ? -0x7fffffff : (i32)((u32)v << s); }
static inline i32 lim(i32 v) { return v > 0x0fffffff ? 0x0fffffff : v < -0x0fffffff ? -0x0fffffff : v; }
static inline i32 tri_of(u32 ph) { const u32 u = (ph + 0x40000000u) << 1; return ((ph + 0x40000000u) & 0x80000000u) ? (i32)(~u ^ 0x80000000u) : (i32)(u ^ 0x80000000u); }
static inline i32 pct(int v) { return v >= 100 ? 0x7fffffff : v <= 0 ? 0 : v * 21474836; }     // 0..100 -> Q31
// (a * b) >> 16 for a < 2^32 and b < 2^20, the answer below 2^32
static inline u32 mul16(u32 a, u32 b) { return (a >> 16) * b + (((a & 0xffffu) * b) >> 16); }
// a / b by shifts (b > 0)
static inline u32 udiv(u32 a, u32 b) {
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) { r = (r << 1) | (a >> i & 1u); if (r >= b) { r -= b; q |= 1u << i; } }
    return q;
}
static inline int top_bit(u32 v) {   // the top set bit's place (0 for 0 and 1), in five steps
    int n = 0;
    if (v >> 16) { v >>= 16; n += 16; }
    if (v >> 8) { v >>= 8; n += 8; }
    if (v >> 4) { v >>= 4; n += 4; }
    if (v >> 2) { v >>= 2; n += 2; }
    if (v >> 1) n += 1;
    return n;
}
// the note, in semitones x 256 above C-1, from a phase step (the unit's 88,200 frames a second; A4 = 21,426,141)
static inline int note_q8(u32 step) {
    if (!step) return 0;
    const int b = top_bit(step);
    const u32 m = b >= 16 ? (step >> (b - 16)) & 0xffffu : (step << (16 - b)) & 0xffffu;   // 0..65535 of the octave
    const u32 i = m >> 10, f = m & 1023u;
    const u32 l = LOG2_64[i] + (((LOG2_64[i + 1] - LOG2_64[i]) * f) >> 10);                 // log2(1 + m), Q16
    // A4 (69): b = 24, log2(1 + m) = 0.352770
    return (b - 24) * 12 * 256 + (int)((l * 3072u) >> 16) - 1084 + 69 * 256;
}

// ---- the wave of one oscillator at a phase
static u32 noise_seed = 0x1234567u;
static inline i32 table_read(const short* t, u32 ph) {
    const u32 i = ph >> 23;
    const i32 f = (i32)((ph >> 7) & 0xffffu);
    const i32 a = t[i], b = t[i + 1];
    return (i32)((u32)(a * 65536) + (u32)((b - a) * (f >> 1)) * 2u);   // wraps in between, never at the end
}
// a 16 x 16 multiply of the low halves: one instruction on the unit
#ifdef OP1F_HOST
static inline int m16(int a, int b) { return (int)(short)a * (int)(short)b; }
#else
static inline int m16(int a, int b) { int r; __asm__("%0 = %1.L * %2.L (IS);" : "=d"(r) : "d"(a), "d"(b)); return r; }
#endif
// the same as 16 bits: one 16 x 16 multiply (a single instruction on the unit)
static inline int table16(const short* t, u32 ph) {
    const u32 i = ph >> 23;
    const int a = t[i], d = (t[i + 1] - a) >> 1;              // 16 bits
    const int f = (int)((ph >> 8) & 0x7fffu);                 // 15 bits
    return a + (m16(d, f) >> 14);
}
static inline i32 wave(int w, u32 ph) {
    switch (w) {
        case W_SIN: return table_read(WAVE[0], ph);
        case W_SIN4: return table_read(WAVE[0], ph) & (i32)0xf0000000;
        case W_SIN8: return table_read(WAVE[0], ph) & (i32)0xff000000;
        case W_SAWD: return (i32)(ph ^ 0x80000000u);
        case W_SQRD: return ph < 0x80000000u ? 0x7fff0000 : -0x7fff0000;
        case W_TRI: return table_read(WAVE[15], ph);
        case W_TRID: return tri_of(ph);
        case W_NOISEL: return table_read(WAVE[16], ph);
        case W_NOISE: noise_seed = noise_seed * 1664525u + 1013904223u; return (i32)noise_seed;
        default:
            if (w > W_SAW3 - 1 && w < W_SAWD) return table_read(WAVE[1 + (w - W_SAW3)], ph);
            if (w >= W_SQR3 && w < W_SQRD) return table_read(WAVE[8 + (w - W_SQR3)], ph);
            return 0;
    }
}

// ---- an envelope: a level 0..2^31-1 (Q31), its stage
enum { S_IDLE, S_ATT, S_DEC, S_SUS, S_REL };
struct Env { i32 level; u32 stage; u32 count; };
struct EnvSet { int att, dec, rel; i32 init, peak, sus; u32 loop; u32 loop_frames; };   // times as indices 0..127
static inline void env_begin(Env& e, const EnvSet& s) { e.level = s.init; e.stage = S_ATT; e.count = 0; }
static inline void env_end(Env& e, const EnvSet& s) { if (e.stage != S_IDLE && s.loop != LOOP_TRIG) e.stage = S_REL; }
// one control step (SUB frames)
static inline void env_step(Env& e, const EnvSet& s) {
    switch (e.stage) {
        case S_ATT: {   // linear, from wherever it stands to the peak
            const i32 inc = (i32)(ENV_LIN[s.att] >> 0);
            if (e.level < s.peak) { e.level = (s.peak - e.level) <= inc ? s.peak : e.level + inc; }
            else { e.level = (e.level - s.peak) <= inc ? s.peak : e.level - inc; }
            if (e.level == s.peak) e.stage = S_DEC;
            break;
        }
        case S_DEC: {
            const i32 d = s.sus - e.level;
            e.level += mulq(d, ENV_EXP[s.dec]);
            if (d < 0x20000 && d > -0x20000) {
                e.level = s.sus;
                if (s.loop == LOOP_TRIG) e.stage = S_REL;
                else if (s.loop == LOOP_LOOP) e.stage = S_ATT;   // round again, from the sustain
                else e.stage = S_SUS;
            }
            break;
        }
        case S_SUS: e.level = s.sus; break;
        case S_REL: {
            e.level -= mulq(e.level, ENV_EXP[s.rel]);
            if (e.level < 0x8000) { e.level = 0; e.stage = S_IDLE; }
            break;
        }
        default: e.level = 0; break;
    }
    // beat and sync: start again every so many frames while the note is held
    if ((s.loop == LOOP_BEAT || s.loop == LOOP_SYNC) && s.loop_frames && e.stage != S_REL && e.stage != S_IDLE) {
        e.count += SUB;
        if (e.count >= s.loop_frames) { e.count -= s.loop_frames; e.stage = S_ATT; if (s.loop == LOOP_SYNC) e.level = s.init; }
    }
}

// ---- one voice
struct Voice {
    u32 ph[OPS];
    i32 out1[OPS], out2[OPS];   // the last two outputs (feedback averages them)
    i32 gain[OPS];              // where each oscillator's gain stood at the end of the last step
    Env env[OPS], fenv;
    Env penv;
    u32 lph; i32 lval; u32 lseed;
    i32 lo1, bp1, lo2, bp2;     // the filter's two stages
    i32 tone, drive;
    u32 begun, sync_inc, sync_period, sync_k;
    int vel;                    // Q31
};

struct Block { const int* knobs; const int* x; u32 step; int velocity; u32 events, period; i32* out; };
enum { EV_BEGINS = 1, EV_ENDS = 2, EV_FRESH = 4 };

static inline void clear(Voice& v) {
    for (int k = 0; k < OPS; ++k) { v.ph[k] = 0; v.out1[k] = v.out2[k] = 0; v.gain[k] = 0; v.env[k].level = 0; v.env[k].stage = S_IDLE; v.env[k].count = 0; }
    v.fenv.level = 0; v.fenv.stage = S_IDLE; v.fenv.count = 0; v.penv.level = 0; v.penv.stage = S_IDLE; v.penv.count = 0;
    v.lph = 0; v.lval = 0; v.lseed = 0x2545f491u; v.lo1 = v.bp1 = v.lo2 = v.bp2 = 0; v.tone = 0; v.drive = 0;
    v.begun = 0; v.sync_inc = 0; v.sync_period = 0; v.sync_k = 0; v.vel = 0x7fffffff;
}

// the beats an LFO cycle or a loop lasts, x 16 (sync 1..8)
static const unsigned short SYNC_SIXTEENTHS[SYNCS] = { 0, 1, 2, 4, 8, 16, 32, 64, 128 };
// frames at 88,200 of `sixteenths` 16ths, from the unit's period (a 96th of a beat at 44,100, << 18)
static inline u32 frames_of(u32 period, u32 sixteenths) { return ((period >> 12) * 6u * 2u * sixteenths) >> 6; }

static inline void env_set(EnvSet& s, const int* x, int base_att, int time, u32 period) {
    s.att = held(x[base_att] + time, 0, 127); s.dec = held(x[base_att + 1] + time, 0, 127); s.rel = held(x[base_att + 3] + time, 0, 127);
    s.sus = pct(x[base_att + 2]); s.init = pct(x[base_att + 4]); s.peak = pct(x[base_att + 5]);
    s.loop = (u32)held(x[base_att + 6], 0, LOOPS - 1);
    s.loop_frames = s.loop == LOOP_BEAT ? frames_of(period, 4) : s.loop == LOOP_SYNC ? frames_of(period, 1) : 0;
}

static inline bool dest_has(int dest, int op, const Algo& a) {
    switch (dest) {
        case D_ALL: return true;
        case D_MOD: return !(a.car >> op & 1);
        case D_CAR: return (a.car >> op & 1) != 0;
        default: return dest - D_A == op;
    }
}

// renders one block of one voice into b.out (FRAMES words, mono)
static void render(Voice& v, const Block& b) {
    const int* x = b.x;
    const int* k = b.knobs;
    if (b.events & EV_FRESH) clear(v);
    const int algo = held(k[K_ALGO], 0, ALGOS - 1);
    const Algo& A = ALGO[algo];
    const int time = (held(k[K_TIME], -100, 100) * 26214) >> 16;   // 40 at 100 (no division: the unit has none)
    EnvSet es[OPS], fs, ps;
    for (int o = 0; o < OPS; ++o) env_set(es[o], x, o * PER_OP + E_ATT, time, b.period);
    env_set(fs, x, FE_ATT, time, b.period);
    // the pitch envelope: from 0 to its initial level in the attack, then to its end level in the decay
    ps.att = held(x[P_ATT] + time, 0, 127); ps.dec = held(x[P_DEC] + time, 0, 127); ps.rel = ps.dec;
    ps.init = 0; ps.peak = held(x[P_INIT], -100, 100) * 21474836; ps.sus = held(x[P_END], -100, 100) * 21474836;
    ps.loop = LOOP_NONE; ps.loop_frames = 0;
    if (b.events & EV_BEGINS) {
        for (int o = 0; o < OPS; ++o) {
            env_begin(v.env[o], es[o]);
            const int phase = held(x[o * PER_OP + E_PHASE], 0, 100);
            if (phase < 100) { v.ph[o] = (u32)phase * 42949673u; v.out1[o] = v.out2[o] = 0; }
        }
        env_begin(v.fenv, fs);
        v.penv.level = 0; v.penv.stage = S_ATT; v.penv.count = 0;
        if (x[L_RETRIG]) v.lph = 0;
        v.vel = b.velocity < 0 ? 0 : b.velocity;
        v.begun = 1;
    }
    if (b.events & EV_ENDS) { for (int o = 0; o < OPS; ++o) env_end(v.env[o], es[o]); env_end(v.fenv, fs); }
    i32* out = b.out;
    if (!v.begun) { for (int i = 0; i < FRAMES; ++i) out[i] = 0; return; }

    // ---- what holds for the block
    const int note = note_q8(b.step);                       // semitones x 256
    const int octave_off = (note - 60 * 256) >> 8;          // semitones from C4
    const i32 fm_macro = pct(k[K_FM]);                      // 0..200 % of the modulators' levels (x 2 below)
    i32 base_gain[OPS]; int wv[OPS]; u32 ratio_q8[OPS]; u32 fixed_inc[OPS]; i32 fbk[OPS];
    for (int o = 0; o < OPS; ++o) {
        const int* p = x + o * PER_OP;
        wv[o] = held(p[O_WAVE], 0, WAVES - 1);
        i32 g = LEVEL[held(p[O_LEVEL], 0, 100)];
        // velocity: at 100 the oscillator follows the velocity whole
        const i32 vs = pct(p[O_VEL]);
        g = mulq(g, 0x7fffffff - vs + mulq(vs, v.vel));
        // key: + louder above C4, - softer; a tenth of the setting an octave
        const int key = held(p[O_KEY], -100, 100);
        if (key) { const int f = held(255 + ((key * octave_off * 56) >> 8), 0, 255); g = mulq(g, f << 23); }   // a tenth an octave at 100
        if (!(A.car >> o & 1)) g = shl_sat(mulq(g, fm_macro), 1);
        base_gain[o] = g;
        const int coarse = held(p[O_COARSE], 0, 48), fine = held(p[O_FINE], 0, 1000);
        const u32 c8 = coarse ? (u32)coarse << 8 : 128u;
        ratio_q8[o] = c8 + ((c8 * (u32)fine * 1049u) >> 20);
        fixed_inc[o] = p[O_FIXED] ? FIX_INC[coarse] + mul16(FIX_INC[coarse], (u32)fine * 66u) : 0u;
        fbk[o] = pct(p[O_FB]);
    }
    int pe_dest[OPS], ratio_top[OPS];
    for (int o = 0; o < OPS; ++o) { pe_dest[o] = dest_has(held(x[P_DEST], 0, DESTS - 1), o, A) ? 1 : 0; ratio_top[o] = top_bit(ratio_q8[o]); }
    const short* tabs[OPS];
    for (int o = 0; o < OPS; ++o) {
        const int w = wv[o];
        tabs[o] = w == W_SIN ? WAVE[0] : (w >= W_SAW3 && w < W_SAWD) ? WAVE[1 + (w - W_SAW3)] : (w >= W_SQR3 && w < W_SQRD) ? WAVE[8 + (w - W_SQR3)]
                : w == W_TRI ? WAVE[15] : w == W_NOISEL ? WAVE[16] : 0;
    }
    i32 ybuf[OPS][SUB], zero[SUB];
    for (int n = 0; n < SUB; ++n) zero[n] = 0;
    const int car_n = (A.car & 1) + (A.car >> 1 & 1) + (A.car >> 2 & 1) + (A.car >> 3 & 1);
    static const i32 NORM[5] = { 0, 0x7fffffff, 0x40000000, 0x2aaaaaab, 0x20000000 };
    const i32 out_gain = mulq(NORM[car_n], pct(k[K_VOLUME]));
    // filter
    const int ftype = held(x[F_TYPE], 0, FTYPES - 1), two = x[F_SLOPE] != 0;
    const i32 q = RES_Q[held(k[K_RES], 0, 100)];
    const int drive = held(x[F_DRIVE], 0, 100);
    const i32 tone_c = TONE_C[held(k[K_TONE], 0, 100)];
    // LFO
    const int lw = held(x[L_WAVE], 0, LWAVES - 1);
    const int sync = held(x[L_SYNC], 0, SYNCS - 1);
    u32 linc = LFO_INC[held(x[L_RATE], 0, 127)];
    if (sync && b.period) {
        if (v.sync_period != b.period || v.sync_k != (u32)sync) {
            v.sync_period = b.period; v.sync_k = (u32)sync;
            const u32 fr = frames_of(b.period, SYNC_SIXTEENTHS[sync]);
            v.sync_inc = fr ? udiv(0xffffffffu, fr) * SUB : 0;
        }
        linc = v.sync_inc;
    }
    const int ldest = held(x[L_DEST], 0, DESTS - 1);
    const i32 lamp = pct(x[L_AMP]);
    // pitch: transpose, fine (cents), the pitch envelope's amount and the LFO's (semitones), per oscillator dest
    const int trans = held(x[G_TRANS], -48, 48), cents = held(x[G_FINE], -100, 100);
    const int pdest = held(x[P_DEST], 0, DESTS - 1);
    const int pamt = held(x[P_AMT], -48, 48);
    const int lpitch = held(x[L_PITCH], 0, 100);

    i32 cur_gain[OPS];
    for (int o = 0; o < OPS; ++o) cur_gain[o] = v.gain[o];
    for (int s = 0; s < STEPS; ++s) {
        // ---- control step
        for (int o = 0; o < OPS; ++o) env_step(v.env[o], es[o]);
        env_step(v.fenv, fs);
        if (v.penv.stage == S_ATT || v.penv.stage == S_DEC) env_step(v.penv, ps);
        // the LFO
        const u32 lp = v.lph;
        v.lph += linc;
        switch (lw) {
            case LW_SIN: v.lval = table_read(WAVE[0], lp); break;
            case LW_SQR: v.lval = lp < 0x80000000u ? 0x7fffffff : -0x7fffffff; break;
            case LW_TRI: v.lval = tri_of(lp); break;
            case LW_UP: v.lval = (i32)(lp ^ 0x80000000u); break;
            case LW_DOWN: v.lval = (i32)(~lp ^ 0x80000000u); break;
            case LW_SH: if (v.lph < lp) { v.lseed = v.lseed * 1664525u + 1013904223u; v.lval = (i32)v.lseed; } break;
            default: v.lseed = v.lseed * 1664525u + 1013904223u; v.lval += (((i32)v.lseed >> 3) - (v.lval >> 3)); break;
        }
        // pitch, semitones x 256 for the oscillators the envelope and LFO reach, and for the others
        const int pe = ((v.penv.level >> 15) * pamt * 256) >> 16;            // (level / 2^31) x amount, x 256
        const int pl = ((v.lval >> 16) * lpitch * 31) >> 15;                  // up to 12 semitones at 100, x 256
        const int pitch_all = trans * 256 + ((cents * 655) >> 8);
        // the filter's cutoff, semitones x 256 above C0
        int cut = held(k[K_CUT], 0, 127) * 256;
        cut += ((v.fenv.level >> 16) * held(x[F_ENV], -100, 100) * 184) >> 15;   // 72 semitones at 100
        cut += ((note - 60 * 256) * held(x[F_KEY], 0, 100) * 41) >> 12;
        cut += ((v.vel >> 16) * held(x[F_VEL], 0, 100) * 123) >> 15;              // 48 semitones at 100
        cut += ((v.lval >> 16) * held(x[F_LFO], 0, 100) * 123) >> 15;
        const int ci = held(cut >> 8, 0, 134), cf = cut & 255;
        const i32 f = CUT_F[ci] + ((CUT_F[ci + 1] - CUT_F[ci]) >> 8) * (cut < 134 * 256 && cut > 0 ? cf : 0);   // Q30
        u32 inc[OPS]; i32 target[OPS], dg[OPS];
        // the note's step with the pitch moves: two at most (with and without the pitch envelope), each worked once
        u32 st2[2];
        for (int w = 0; w < 2; ++w) {
            int semis = held(pitch_all + pl + (w ? pe : 0), -48 * 256, 48 * 256);
            if (w && !pe) { st2[1] = st2[0]; break; }
            const int si = (semis >> 8) + 48, sf = semis & 255;
            const u32 r = SEMI_Q16[si] + (si < 96 ? (((SEMI_Q16[si + 1] - SEMI_Q16[si]) * (u32)sf) >> 8) : 0u);
            st2[w] = mul16(b.step, r);
        }
        const int top0 = top_bit(st2[0] >> 8), top1 = top_bit(st2[1] >> 8);
        for (int o = 0; o < OPS; ++o) {
            u32 i;
            if (fixed_inc[o]) i = fixed_inc[o];
            else {
                const int w = pe_dest[o];
                const u32 st = st2[w];
                // past half the rate (2^31) the oscillator is silent: the product's top bits tell before it wraps
                if ((w ? top1 : top0) + ratio_top[o] >= 31) i = 0;
                else i = (st >> 8) * ratio_q8[o] + (((st & 255u) * ratio_q8[o]) >> 8);
            }
            inc[o] = i < 0x7fffffffu ? i : 0u;
            i32 g = mulq(base_gain[o], v.env[o].level);
            if (lamp && dest_has(ldest, o, A)) g = mulq(g, 0x7fffffff - mulq(lamp, 0x3fffffff - (v.lval >> 1)));
            if (!inc[o] && !fixed_inc[o]) g = 0;
            target[o] = g;
            dg[o] = (g >> 5) - (cur_gain[o] >> 5);   // a SUBth
        }
        // ---- SUB frames, an oscillator at a time (D first: a modulator is done before what it modulates)
        i32* o_ = out + s * SUB;
        i32 acc[SUB];
        for (int n = 0; n < SUB; ++n) acc[n] = 0;
        for (int o = OPS - 1; o >= 0; --o) {
            i32* y = ybuf[o];
            const i32 g0 = cur_gain[o], dgo = dg[o];
            if (!g0 && !target[o]) {                                // silent: the phase goes on, nothing is computed
                v.ph[o] += inc[o] * SUB; v.out1[o] = v.out2[o] = 0;
                for (int n = 0; n < SUB; ++n) y[n] = 0;
                continue;
            }
            // what modulates it: up to three oscillators' outputs (kept at half scale), a silent buffer for none
            const u32 m = A.mod[o];
            const i32* m1 = (m & 2) ? ybuf[1] : zero; const i32* m2 = (m & 4) ? ybuf[2] : zero; const i32* m3 = (m & 8) ? ybuf[3] : zero;
            u32 ph = v.ph[o]; const u32 in_ = inc[o]; i32 g = g0;
            const short* tab = tabs[o];
            const i32 fb = fbk[o];
            if (tab && !fb) {                                       // the usual case: a table wave, no feedback
                const int g16 = g >> 16, dg16 = (target[o] >> 16) - g16;
                int gq = g16 << 5;                                  // the gain in 32nds of a step
                for (int n = 0; n < SUB; ++n) {
                    gq += dg16;
                    const int s16 = table16(tab, ph + ((u32)(m1[n] + m2[n] + m3[n]) << 3));
                    y[n] = m16(s16, gq >> 5);                         // Q30: Q31 at half scale
                    ph += in_;
                }
            } else {
                i32 o1 = v.out1[o], o2 = v.out2[o];
                const int w = wv[o];
                for (int n = 0; n < SUB; ++n) {
                    g += dgo;
                    u32 off = (u32)(m1[n] + m2[n] + m3[n]) << 3;
                    if (fb) off += (u32)mulq((o1 >> 1) + (o2 >> 1), fb) << 1;
                    const i32 r = mulq(tab ? table_read(tab, ph + off) : wave(w, ph + off), g);
                    o2 = o1; o1 = r; y[n] = r >> 1;
                    ph += in_;
                }
                v.out1[o] = o1; v.out2[o] = o2;
            }
            v.ph[o] = ph;
            if (A.car >> o & 1) for (int n = 0; n < SUB; ++n) acc[n] += y[n] >> 1;
        }
        for (int n = 0; n < SUB; ++n) {
            const i32 sum = acc[n];
            i32 a = mulq(sum, out_gain) << 2;                     // the carriers, each a 1/n of the whole
            // drive: up to x8 into a soft clip
            if (drive) {
                a = shl_sat(mulq(a, (256 + drive * 18) << 20), 3);
                a = a - mulq(mulq(mulq(a, a), a), 0x2aaaaaab);   // x - x^3/3
            }
            if (ftype) {
                // Chamberlin's state variable filter at a sixteenth of full scale, its states held to an eighth (room for
                // resonance and drive; a held state is a soft limit, never a wrap). f and q in Q30
                const i32 in = a >> 4;
                const i32 hp1 = in - v.lo1 - (mulq(q, v.bp1) << 1);
                v.bp1 = lim(v.bp1 + (mulq(f, hp1) << 1));
                v.lo1 = lim(v.lo1 + (mulq(f, v.bp1) << 1));
                i32 r = ftype == FT_LP ? v.lo1 : ftype == FT_HP ? hp1 : ftype == FT_BP ? v.bp1 : hp1 + v.lo1;
                if (two) {
                    const i32 hp2 = lim(r) - v.lo2 - (mulq(q, v.bp2) << 1);
                    v.bp2 = lim(v.bp2 + (mulq(f, hp2) << 1));
                    v.lo2 = lim(v.lo2 + (mulq(f, v.bp2) << 1));
                    r = ftype == FT_LP ? v.lo2 : ftype == FT_HP ? hp2 : ftype == FT_BP ? v.bp2 : hp2 + v.lo2;
                }
                a = shl_sat(r, 4);
            }
            if (tone_c != 0x7fffffff) { v.tone = ((v.tone >> 1) + mulq((a >> 1) - (v.tone >> 1), tone_c)) * 2; a = v.tone; }   // a one-pole, at half scale
            o_[n] = a;
        }
        for (int o = 0; o < OPS; ++o) cur_gain[o] = target[o];
    }
    for (int o = 0; o < OPS; ++o) v.gain[o] = cur_gain[o];
}

}  // namespace fm4
