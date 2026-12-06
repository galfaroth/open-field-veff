// veffop4: a four-operator FM synth engine for the OP-1 Field (open-field level 10, OS 1.7.3+0), after
// Ableton's Operator. The DSP is operator_core.h (tests/host_test.cpp runs it on a computer), the patches patches.h.
//
//   `veffop4` in the unit's engine list (shift and T1 on a synth sound). One page, thirteen sections; T1 steps
//   through them (a dot each, top right):
//     MAIN     the unit's eight values, moved by its LFOs and kept by it: algorithm, FM (the modulators' levels,
//              x0..x2), cutoff, resonance; with shift: time (every envelope faster or slower), tone, volume, patch
//     OSC A..D wave, coarse, fine, level; with shift: fixed, feedback, velocity, key
//     ENV A..D attack, decay, sustain, release; with shift: initial, peak, loop mode, phase
//     FILTER   type, slope, drive, key; with shift: envelope, velocity, LFO
//     F.ENV    attack, decay, sustain, release; with shift: initial, peak, loop mode
//     LFO      wave, rate, sync, retrigger; with shift: to pitch, to the filter, to levels, which oscillators
//     PITCH    envelope amount, attack, decay, initial; with shift: end, which oscillators, transpose, fine
//   In MAIN a press of a knob opens OSC A, OSC B, FILTER, LFO; elsewhere a press goes back to MAIN. On MAIN the knobs
//   are the unit's; on the other sections the pack takes their turns. The 96 values past the knobs are kept with the
//   sound (level 7, member `veffop4`), a list of whole numbers. Turning PATCH loads one of the twelve patches.
//   Pink Veff page; the art shows the section: the algorithm, the oscillator's wave, an envelope, the filter's curve,
//   the LFO.

#include "build_r6e_card.h"
#define VEFF_SMALL _Pragma("GCC push_options") _Pragma("GCC optimize(\"Os\")")
#define VEFF_FAST _Pragma("GCC pop_options")
VEFF_SMALL
#include "veff_ui.h"
VEFF_FAST
#include "patches.h"
VEFF_SMALL

using fm4::u32;
using fm4::i32;

extern "C" const Op1fCard op1f_card_veffop4 OP1F_NAMED("op1f_card_veffop4");
#define CARD (&op1f_card_veffop4)

enum { ASK_ENGINE = 0, ASK_KEEPS = 1 };
enum { BLOCK_LEVEL_9 = 52, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36 };
enum { KEY_T1 = 6, CLICK_FIRST = 54, CLICK_LAST = 57, PRESS_FIRST = 61, PRESS_LAST = 64 };
enum { SLOTS = 8, VOICES = 6 };
static const char LOG_FILE[] = "op1f/veffop4.cpp";
static const char KEY[] = "veffop4";

// ---------------------------------------------------------------- shared between the threads (single words)
static volatile int X[SLOTS][fm4::EXTRAS];            // the kept values of each slot (the display thread writes)
static volatile u32 ready;                            // a bit a slot: X holds its values
static volatile u32 section;                          // the section shown
static volatile i32 vis_env[fm4::OPS];                // the loudest envelope of each oscillator (the render writes)
static volatile u32 vis_note;                         // counts the notes begun
static fm4::Voice voices[VOICES];                     // the audio thread only

// ---------------------------------------------------------------- the engine (audio thread)
VEFF_FAST
extern "C" void veffop4_render(const Op1fVoiceBlock* now) OP1F_NAMED("veffop4_render");
extern "C" void veffop4_render(const Op1fVoiceBlock* now) {
    int* out = now->out;
    if (now->bytes < (u32)BLOCK_LEVEL_9 || now->voice >= (u32)VOICES) { for (u32 k = 0; k < (u32)fm4::FRAMES; ++k) out[k] = 0; return; }
    const u32 slot = now->slot & 7u;
    int x[fm4::EXTRAS];
    if (ready >> slot & 1u) { for (int i = 0; i < fm4::EXTRAS; ++i) x[i] = X[slot][i]; }
    else fm4::patch_load(now->values[fm4::K_PATCH], x, 0);
    fm4::Block b;
    b.knobs = now->values; b.x = x; b.step = now->step; b.velocity = now->velocity; b.period = now->period; b.out = out;
    b.events = ((now->events & (u32)OP1F_VOICE_BEGINS) ? (u32)fm4::EV_BEGINS : 0u) |
               ((now->events & (u32)OP1F_VOICE_ENDS) ? (u32)fm4::EV_ENDS : 0u) |
               ((now->events & (u32)OP1F_VOICE_FRESH) ? (u32)fm4::EV_FRESH : 0u);
    if (b.events & fm4::EV_BEGINS) vis_note = vis_note + 1u;
    fm4::Voice& v = voices[now->voice];
    fm4::render(v, b);
    if (now->voice == 0u) for (int o = 0; o < fm4::OPS; ++o) vis_env[o] = 0;
    for (int o = 0; o < fm4::OPS; ++o) if (v.env[o].level > vis_env[o]) vis_env[o] = v.env[o].level;
}
VEFF_SMALL

static volatile u32 shown_where, shown_how;
extern "C" void veffop4_shown(unsigned where, unsigned how) OP1F_NAMED("veffop4_shown");
extern "C" void veffop4_shown(unsigned where, unsigned how) { shown_where = where; shown_how = how; }

// ---------------------------------------------------------------- small helpers (display thread)
static char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char* put_number(char* p, int v) {
    if (v < 0) { *p++ = '-'; v = -v; }
    char d[12]; int k = 0; u32 n = (u32)v;
    do { u32 tens = 0; while (n >= 10u) { n -= 10u; ++tens; } d[k++] = (char)('0' + n); n = tens; } while (n && k < 11);
    while (k) *p++ = d[--k];
    *p = 0; return p;
}
static char* put_signed(char* p, int v) { if (v > 0) *p++ = '+'; return put_number(p, v); }
static char* put_dec(char* p, int v, int places) {   // v / 10^places, shown with `places` decimals
    if (v < 0) { *p++ = '-'; v = -v; }
    static const short POW[4] = { 1, 10, 100, 1000 };
    const int div = POW[places];
    int whole = 0; while (v >= div) { v -= div; ++whole; }
    p = put_number(p, whole); *p++ = '.';
    for (int i = places - 1; i >= 0; --i) { const int d = POW[i]; int n = 0; while (v >= d) { v -= d; ++n; } *p++ = (char)('0' + n); }
    *p = 0; return p;
}
using fm4::held;
// a / b for b > 0, by shifts (no library division on the unit)
static int sdiv(int a, int b) { if (b <= 0) return 0; return a < 0 ? -(int)fm4::udiv((u32)-a, (u32)b) : (int)fm4::udiv((u32)a, (u32)b); }

// ---------------------------------------------------------------- what each knob is, section by section
enum Kind { N_NONE, N_PCT, N_SIGNED, N_TIME, N_WAVE, N_COARSE, N_FINE, N_ONOFF, N_LOOP, N_FTYPE, N_SLOPE, N_LWAVE, N_SYNC,
            N_DEST, N_LEVEL, N_SEMI, N_CENTS, N_ALGO, N_CUT, N_LRATE, N_PATCH, N_PHASE };
struct Kinds { short lo, hi, step; };
static const Kinds KINDS[] = {
    { 0, 0, 0 }, { 0, 100, 1 }, { -100, 100, 2 }, { 0, 127, 1 }, { 0, fm4::WAVES - 1, 1 }, { 0, 48, 1 }, { 0, 1000, 5 },
    { 0, 1, 1 }, { 0, fm4::LOOPS - 1, 1 }, { 0, fm4::FTYPES - 1, 1 }, { 0, 1, 1 }, { 0, fm4::LWAVES - 1, 1 }, { 0, fm4::SYNCS - 1, 1 },
    { 0, fm4::DESTS - 1, 1 }, { 0, 100, 1 }, { -48, 48, 1 }, { -100, 100, 1 }, { 0, fm4::ALGOS - 1, 1 }, { 0, 127, 1 }, { 0, 127, 1 },
    { 0, fm4::PATCH_COUNT - 1, 1 }, { 0, 100, 1 },
};
struct Entry { unsigned char at; unsigned char kind; const char* name; };   // at: a kept value, or KNOB + a knob
enum { SECTIONS = 13, S_MAIN = 0, S_FILTER = 9, S_FENV = 10, S_LFO = 11, S_PITCH = 12 };
#define KNB(k) (fm4::KNOB + fm4::k)
#define OSC_SECTION(o) { { o * 16 + fm4::O_WAVE, N_WAVE, "WAVE" }, { o * 16 + fm4::O_COARSE, N_COARSE, "COARSE" }, \
    { o * 16 + fm4::O_FINE, N_FINE, "FINE" }, { o * 16 + fm4::O_LEVEL, N_LEVEL, "LEVEL" }, { o * 16 + fm4::O_FIXED, N_ONOFF, "FIXED" }, \
    { o * 16 + fm4::O_FB, N_PCT, "FEEDBACK" }, { o * 16 + fm4::O_VEL, N_PCT, "VELOCITY" }, { o * 16 + fm4::O_KEY, N_SIGNED, "KEY" } }
#define ENV_SECTION(o) { { o * 16 + fm4::E_ATT, N_TIME, "ATTACK" }, { o * 16 + fm4::E_DEC, N_TIME, "DECAY" }, \
    { o * 16 + fm4::E_SUS, N_PCT, "SUSTAIN" }, { o * 16 + fm4::E_REL, N_TIME, "RELEASE" }, { o * 16 + fm4::E_INIT, N_PCT, "INITIAL" }, \
    { o * 16 + fm4::E_PEAK, N_PCT, "PEAK" }, { o * 16 + fm4::E_LOOP, N_LOOP, "LOOP" }, { o * 16 + fm4::E_PHASE, N_PHASE, "PHASE" } }
static const Entry TABLE[SECTIONS][8] = {
    { { KNB(K_ALGO), N_ALGO, "ALGO" }, { KNB(K_FM), N_PCT, "FM" }, { KNB(K_CUT), N_CUT, "CUTOFF" }, { KNB(K_RES), N_PCT, "RES" },
      { KNB(K_TIME), N_SIGNED, "TIME" }, { KNB(K_TONE), N_PCT, "TONE" }, { KNB(K_VOLUME), N_PCT, "VOLUME" }, { KNB(K_PATCH), N_PATCH, "PATCH" } },
    OSC_SECTION(0), ENV_SECTION(0), OSC_SECTION(1), ENV_SECTION(1), OSC_SECTION(2), ENV_SECTION(2), OSC_SECTION(3), ENV_SECTION(3),
    { { fm4::F_TYPE, N_FTYPE, "TYPE" }, { fm4::F_SLOPE, N_SLOPE, "SLOPE" }, { fm4::F_DRIVE, N_PCT, "DRIVE" }, { fm4::F_KEY, N_PCT, "KEY" },
      { fm4::F_ENV, N_SIGNED, "ENVELOPE" }, { fm4::F_VEL, N_PCT, "VELOCITY" }, { fm4::F_LFO, N_PCT, "LFO" }, { 0, N_NONE, 0 } },
    { { fm4::FE_ATT, N_TIME, "ATTACK" }, { fm4::FE_DEC, N_TIME, "DECAY" }, { fm4::FE_SUS, N_PCT, "SUSTAIN" }, { fm4::FE_REL, N_TIME, "RELEASE" },
      { fm4::FE_INIT, N_PCT, "INITIAL" }, { fm4::FE_PEAK, N_PCT, "PEAK" }, { fm4::FE_LOOP, N_LOOP, "LOOP" }, { 0, N_NONE, 0 } },
    { { fm4::L_WAVE, N_LWAVE, "WAVE" }, { fm4::L_RATE, N_LRATE, "RATE" }, { fm4::L_SYNC, N_SYNC, "SYNC" }, { fm4::L_RETRIG, N_ONOFF, "RETRIG" },
      { fm4::L_PITCH, N_PCT, "PITCH" }, { fm4::L_FILT, N_PCT, "FILTER" }, { fm4::L_AMP, N_PCT, "LEVELS" }, { fm4::L_DEST, N_DEST, "TO OSC" } },
    { { fm4::P_AMT, N_SEMI, "AMOUNT" }, { fm4::P_ATT, N_TIME, "ATTACK" }, { fm4::P_DEC, N_TIME, "DECAY" }, { fm4::P_INIT, N_SIGNED, "INITIAL" },
      { fm4::P_END, N_SIGNED, "END" }, { fm4::P_DEST, N_DEST, "TO OSC" }, { fm4::G_TRANS, N_SEMI, "TRANSPOSE" }, { fm4::G_FINE, N_CENTS, "FINE" } },
};
static const char* const SECTION_NAMES[SECTIONS] = { "MAIN", "OSC A", "ENV A", "OSC B", "ENV B", "OSC C", "ENV C", "OSC D", "ENV D",
                                                     "FILTER", "F ENV", "LFO", "PITCH" };
static const char* const WAVE_NAMES[fm4::WAVES] = { "SIN", "SIN4", "SIN8", "SAW3", "SAW4", "SAW6", "SAW8", "SAW16", "SAW32", "SAW64", "SAW D",
    "SQR3", "SQR4", "SQR6", "SQR8", "SQR16", "SQR32", "SQR64", "SQR D", "TRI", "TRI D", "NOISE L", "NOISE" };
static const char* const LOOP_NAMES[fm4::LOOPS] = { "NONE", "LOOP", "BEAT", "SYNC", "TRIG" };
static const char* const FTYPE_NAMES[fm4::FTYPES] = { "OFF", "LOW", "HIGH", "BAND", "NOTCH" };
static const char* const LWAVE_NAMES[fm4::LWAVES] = { "SINE", "SQUARE", "TRI", "SAW UP", "SAW DN", "S+H", "NOISE" };
static const char* const SYNC_NAMES[fm4::SYNCS] = { "FREE", "1/16", "1/8", "1/4", "1/2", "1 BEAT", "2 BEATS", "1 BAR", "2 BARS" };
static const char* const DEST_NAMES[fm4::DESTS] = { "ALL", "A", "B", "C", "D", "MODS", "CARRIERS" };

// the value an entry shows, as text; frac: 0..1024 of its slider
static void value_text(char* t, const Entry& e, int v, const int* x, int* frac) {
    const Kinds& k = KINDS[e.kind];
    *frac = k.hi > k.lo ? sdiv((v - k.lo) * 1024, k.hi - k.lo) : 0;
    switch (e.kind) {
        case N_PCT: { char* q = put_number(t, v); put(q, "%"); break; }
        case N_SIGNED: put_signed(t, v); break;
        case N_TIME: { const u32 ms10 = fm4::ENV_MS10[held(v, 0, 127)]; char* q;
                       if (ms10 < 100u) { q = put_dec(t, (int)ms10, 1); put(q, "MS"); }
                       else if (ms10 < 10000u) { q = put_number(t, sdiv((int)ms10, 10)); put(q, "MS"); }
                       else { q = put_dec(t, sdiv((int)ms10, 100), 2); put(q, "S"); } break; }
        case N_WAVE: put(t, WAVE_NAMES[held(v, 0, fm4::WAVES - 1)]); break;
        case N_COARSE: {
            const int op = e.at >> 4;
            if (x[op * 16 + fm4::O_FIXED]) { char* q = put_number(t, (int)fm4::FIX_HZ[held(v, 0, 48)]); put(q, "HZ"); }
            else if (v == 0) put(t, "0.5"); else put_number(t, v);
            break;
        }
        case N_FINE: put_dec(t, v, 3); break;
        case N_ONOFF: put(t, v ? "ON" : "OFF"); break;
        case N_LOOP: put(t, LOOP_NAMES[held(v, 0, fm4::LOOPS - 1)]); break;
        case N_FTYPE: put(t, FTYPE_NAMES[held(v, 0, fm4::FTYPES - 1)]); break;
        case N_SLOPE: put(t, v ? "24 DB" : "12 DB"); break;
        case N_LWAVE: put(t, LWAVE_NAMES[held(v, 0, fm4::LWAVES - 1)]); break;
        case N_SYNC: put(t, SYNC_NAMES[held(v, 0, fm4::SYNCS - 1)]); break;
        case N_DEST: put(t, DEST_NAMES[held(v, 0, fm4::DESTS - 1)]); break;
        case N_LEVEL: { if (v <= 0) put(t, "-INF"); else { char* q = put_dec(t, (v - 100) * 6, 1); put(q, "DB"); } break; }
        case N_SEMI: { char* q = put_signed(t, v); put(q, "ST"); break; }
        case N_CENTS: { char* q = put_signed(t, v); put(q, "CT"); break; }
        case N_ALGO: put_number(t, v + 1); break;
        case N_CUT: { const u32 hz = fm4::CUT_HZ[held(v, 0, 127)]; char* q;
                      if (hz < 1000u) { q = put_number(t, (int)hz); put(q, "HZ"); } else { q = put_dec(t, sdiv((int)hz, 100), 1); put(q, "K"); } break; }
        case N_LRATE: { const u32 h = fm4::LFO_HZ100[held(v, 0, 127)]; char* q = h < 1000u ? put_dec(t, (int)h, 2) : put_dec(t, sdiv((int)h, 10), 1); put(q, "HZ"); break; }
        case N_PATCH: put(t, fm4::PATCHES[held(v, 0, fm4::PATCH_COUNT - 1)].name); break;
        case N_PHASE: { if (v >= 100) put(t, "FREE"); else { char* q = put_number(t, sdiv(v * 36, 10)); put(q, "DEG"); } break; }
        default: t[0] = 0; break;
    }
}

// ---------------------------------------------------------------- the kept values (level 7)
static volatile u32 reread, fresh_engine;
static u32 unsaved, unsaved_age;
static int last_patch[SLOTS];
extern "C" void veffop4_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("veffop4_changed");
extern "C" void veffop4_changed(unsigned where, unsigned which, unsigned how) {
    if (where != (unsigned)OP1F_KEEP_SYNTH || which >= (unsigned)SLOTS) return;
    reread |= 1u << which;
    if (how == (unsigned)OP1F_KEPT_ENGINE) fresh_engine |= 1u << which;
}
static int knob_get(u32 slot, int k, int fallback) { int v; return op1f_param_get(CARD, ASK_ENGINE, slot, (unsigned)k, &v) == 0 ? v : fallback; }
static void load_patch(u32 slot, int n, int set_knobs) {
    int x[fm4::EXTRAS], k[fm4::KNOBS];
    fm4::patch_load(n, x, k);
    for (int i = 0; i < fm4::EXTRAS; ++i) X[slot][i] = x[i];
    ready |= 1u << slot;
    if (set_knobs) for (int i = 0; i < fm4::KNOBS; ++i) op1f_param_set(CARD, ASK_ENGINE, slot, (unsigned)i, k[i]);
    last_patch[slot] = n;
    unsaved |= 1u << slot;
    op1f_log(3, LOG_FILE, 2, "veffop4: synth %u: patch %s", slot + 1, fm4::PATCHES[held(n, 0, fm4::PATCH_COUNT - 1)].name);
}
static void kept_read(u32 slot) {
    char text[fm4::EXTRAS * 6 + 16];
    const int patch = knob_get(slot, fm4::K_PATCH, 0);
    last_patch[slot] = patch;
    if (!(fresh_engine >> slot & 1u) && op1f_value_get(CARD, OP1F_KEEP_SYNTH, slot, KEY, text, sizeof text) > 0) {
        int vals[fm4::EXTRAS], n = 0;
        const char* p = text;
        while (*p && n < fm4::EXTRAS) {
            while (*p && *p != '-' && (*p < '0' || *p > '9')) ++p;
            if (!*p) break;
            int neg = 0; if (*p == '-') { neg = 1; ++p; }
            int v = 0; while (*p >= '0' && *p <= '9') { if (v < 100000) v = v * 10 + (*p - '0'); ++p; }
            vals[n++] = neg ? -v : v;
        }
        if (n == fm4::EXTRAS) {
            for (int i = 0; i < fm4::EXTRAS; ++i) X[slot][i] = vals[i];
            ready |= 1u << slot;
            return;
        }
        op1f_log(2, LOG_FILE, 3, "veffop4: synth %u: kept list has %d values, the patch is loaded", slot + 1, n);
    }
    fresh_engine &= ~(1u << slot);
    load_patch(slot, patch, 0);       // a sound of ours, or a fresh pick: the patch its knob names
}
static void kept_write(u32 slot) {
    char text[fm4::EXTRAS * 6 + 4], * q = text;
    *q++ = '[';
    for (int i = 0; i < fm4::EXTRAS; ++i) { if (i) *q++ = ','; q = put_number(q, X[slot][i]); }
    *q++ = ']'; *q = 0;
    if (op1f_value_set(CARD, OP1F_KEEP_SYNTH, slot, KEY, text) == 0) unsaved &= ~(1u << slot);
}

// ---------------------------------------------------------------- the keys (input thread)
static volatile int pending_turn[2][4];
static volatile u32 pending_click, pending_t1;
extern "C" int veffop4_input(const Op1fInput* e) OP1F_NAMED("veffop4_input");
extern "C" int veffop4_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine) return 0;
    if (e->what == (u32)OP1F_DOWN && e->key == (u32)KEY_T1 && !e->shift) { pending_t1 = pending_t1 + 1u; return 1; }
    if (e->what == (u32)OP1F_TURN && e->key < 4u) {
        if (section == (u32)S_MAIN) return 0;                       // MAIN: the unit's own values
        const int steps = e->turn >> 10;
        if (steps) pending_turn[e->shift ? 1 : 0][e->key] += steps;
        return 1;
    }
    if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)CLICK_FIRST && e->key <= (u32)CLICK_LAST) {
        pending_click |= 1u << (e->key - (u32)CLICK_FIRST);
        return 1;
    }
    if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)PRESS_FIRST && e->key <= (u32)PRESS_LAST) return 1;
    return 0;
}

// ---------------------------------------------------------------- the page
using namespace veffui;
static struct { u32 note_seen, flash; int last_changed; u32 changed_at, frames; } pg;

static void dots(void* c, u32 s) {
    const int x0 = 316, y = 22;
    for (int i = 0; i < SECTIONS; ++i) {
        const int x = x0 + i * 8;
        if ((u32)i == s) disc(c, x, y, 3, VEFF_PINK); else op1f_paint_box(c, x - 1, y - 1, 3, 3, VEFF_GREY);
    }
}

// the algorithm: four boxes A..D, lines from each modulator down to what it modulates, carriers on the floor
static int PEN = 2;   // the plan's line width
static void hline(void* c, int x0, int x1, int y, unsigned col) { if (x1 < x0) { const int t = x0; x0 = x1; x1 = t; } op1f_paint_box(c, x0, y, x1 - x0 + PEN, PEN, col); }
static void vline(void* c, int x, int y0, int y1, unsigned col) { if (y1 < y0) { const int t = y0; y0 = y1; y1 = t; } op1f_paint_box(c, x, y0, PEN, y1 - y0 + PEN, col); }
static void outline(void* c, int x, int y, int w, int h, unsigned col) {
    op1f_paint_box(c, x, y, w, PEN, col); op1f_paint_box(c, x, y + h - PEN, w, PEN, col);
    op1f_paint_box(c, x, y, PEN, h, col); op1f_paint_box(c, x + w - PEN, y, PEN, h, col);
}
// The algorithm as Operator draws it: the carriers on the floor, over a bus to OUT; each modulator above what it
// modulates, joined by square lines with an arrow; a feedback loop on the box's right. Boxes: outlined (pink a carrier,
// white a modulator), the letter inside, filled from below as the oscillator's envelope sounds. Small: the same plan in
// little boxes, the section's oscillator pink.
static void art_algo(void* c, int algo, const int* x, int on, int cx = 240, int cy = 120, int big = 1, int lit = -1) {
    const fm4::Algo& A = fm4::ALGO[held(algo, 0, fm4::ALGOS - 1)];
    PEN = big ? 2 : 1;
    const int W = big ? 44 : 10, GAP = big ? 64 : 14;
    int H = big ? 28 : 7;
    // depth: modulations down to a carrier; what each oscillator modulates
    int depth[4], targets[4];
    for (int o = 0; o < 4; ++o) { depth[o] = 0; targets[o] = 0; }
    for (int o = 0; o < 4; ++o) for (int m = 0; m < 4; ++m) if (A.mod[o] >> m & 1) targets[m] |= 1 << o;
    for (int pass = 0; pass < 4; ++pass)
        for (int o = 0; o < 4; ++o) for (int m = 0; m < 4; ++m) if (A.mod[o] >> m & 1) if (depth[m] < depth[o] + 1) depth[m] = depth[o] + 1;
    int deepest = 0; for (int o = 0; o < 4; ++o) if (depth[o] > deepest) deepest = depth[o];
    // the rows: as tall as the band lets them (big: from the band's top to the bus), the plan centred in it
    int ROW = big ? 40 : 11;
    if (big) {
        const int room = cy - (VEFF_ART_TOP + 10) - 9;                     // the floor row's centre to the top row's
        if (deepest && ROW * deepest > room) ROW = sdiv(room, deepest);
        if (H > ROW - 6) H = ROW - 6;                                      // a deep plan: lower boxes
        // the whole plan (top box to OUT) centred a little above the band's middle
        const int whole = deepest * ROW + H + 12;
        cy = VEFF_ART_TOP + 4 + ((VEFF_ART_BOTTOM - 10 - VEFF_ART_TOP - whole) >> 1) + deepest * ROW + (H >> 1);
    }
    int bx[4], by[4];
    for (int d = 0; d < 4; ++d) {
        int ids[4], want[4], n = 0;
        for (int o = 0; o < 4; ++o) if (depth[o] == d) {
            int w = 0;
            if (d == 0) w = o * 1000;                                       // carriers: A, B, C, D from the left
            else { int sum = 0, k = 0; for (int t = 0; t < 4; ++t) if (targets[o] >> t & 1) { sum += bx[t]; ++k; } w = k ? sdiv(sum, k) : cx; }
            int i = n++;                                                    // in order of the place wanted
            while (i > 0 && want[i - 1] > w) { want[i] = want[i - 1]; ids[i] = ids[i - 1]; --i; }
            want[i] = w; ids[i] = o;
        }
        if (!n) continue;
        if (d == 0) for (int i = 0; i < n; ++i) want[i] = cx + (i * 2 - (n - 1)) * GAP / 2;
        // keep them GAP apart, then centred where they wanted to be
        int pos[4], sum_w = 0, sum_p = 0;
        for (int i = 0; i < n; ++i) { pos[i] = i && pos[i - 1] + GAP > want[i] ? pos[i - 1] + GAP : want[i]; sum_w += want[i]; sum_p += pos[i]; }
        const int shift = sdiv(sum_w - sum_p, n);
        for (int i = 0; i < n; ++i) { bx[ids[i]] = pos[i] + shift; by[ids[i]] = cy - d * ROW; }
    }
    const unsigned line = on ? (big ? VEFF_WHITE : white(150)) : VEFF_GREY;
    // modulator -> target: down, across, down, an arrow
    for (int m = 0; m < 4; ++m) for (int t = 0; t < 4; ++t) if (targets[m] >> t & 1) {
        const int y0 = by[m] + H / 2, y1 = by[t] - H / 2 - 1, ym = (y0 + y1) >> 1;
        vline(c, bx[m], y0, ym, line); hline(c, bx[m], bx[t], ym, line); vline(c, bx[t], ym, y1, line);
        if (big) { op1f_paint_line(c, bx[t] - 4, y1 - 4, bx[t], y1, 2, line); op1f_paint_line(c, bx[t] + 5, y1 - 4, bx[t] + 1, y1, 2, line); }
    }
    // the carriers' bus and OUT
    int lo = 9999, hi = -9999;
    for (int o = 0; o < 4; ++o) if (A.car >> o & 1) { if (bx[o] < lo) lo = bx[o]; if (bx[o] > hi) hi = bx[o]; }
    const int bus = cy + H / 2 + (big ? 7 : 3);
    for (int o = 0; o < 4; ++o) if (A.car >> o & 1) vline(c, bx[o], cy + H / 2, bus, on ? VEFF_PINK : VEFF_GREY);
    hline(c, lo, hi, bus, on ? VEFF_PINK : VEFF_GREY);
    if (big) { vline(c, (lo + hi) >> 1, bus, bus + 4, on ? VEFF_PINK : VEFF_GREY); text(c, ((lo + hi) >> 1) - (text_width("OUT", 2, 1) >> 1), bus + 7, "OUT", on ? VEFF_PINK : VEFF_GREY, 2, 1); }
    // the boxes
    for (int o = 0; o < 4; ++o) {
        const int lvl = x[o * 16 + fm4::O_LEVEL];
        const int car = A.car >> o & 1;
        const int x0 = bx[o] - W / 2, y0 = by[o] - H / 2;
        op1f_paint_box(c, x0, y0, W, H, OP1F_COLOUR(0, 0, 0));
        if (!big) {
            op1f_paint_box(c, x0, y0, W, H, on ? (o == lit ? VEFF_PINK : car ? pink(lvl ? 120 : 50) : white(lvl ? 150 : 50)) : VEFF_GREY);
            continue;
        }
        const int env = lvl ? (int)(vis_env[o] >> 23) : 0;                  // 0..255
        const int fill = ((H - 2) * env) >> 8;
        if (fill > 0) op1f_paint_box(c, x0 + 1, y0 + H - 1 - fill, W - 2, fill, on ? pink(car ? 150 : 90) : VEFF_DARK);
        const unsigned edge = on ? (car ? VEFF_PINK : (lvl ? VEFF_WHITE : VEFF_GREY)) : VEFF_GREY;
        outline(c, x0, y0, W, H, edge);
        if (o == lit) outline(c, x0 - 3, y0 - 3, W + 6, H + 6, VEFF_PINK);
        const char name[2] = { (char)('A' + o), 0 };
        { const int sz = H >= 24 ? 4 : 3; text(c, bx[o] - (sz == 4 ? 4 : 3), by[o] - (sz == 4 ? 6 : 4), name, on ? (lvl ? VEFF_WHITE : VEFF_GREY) : VEFF_GREY, sz, 1, 2); }
        if (x[o * 16 + fm4::O_FB]) {                                        // feedback: out of the right side, back in on top
            const int r = x0 + W - 1, top = y0 - 4;
            hline(c, r, r + 6, by[o], line); vline(c, r + 6, top, by[o], line); hline(c, bx[o] + 6, r + 6, top, line); vline(c, bx[o] + 6, top, y0, line);
        }
    }
    if (big) { char t[12], * q = put(t, "ALGO "); put_number(q, algo + 1); text(c, VEFF_AXIS_R - text_width(t, 2, 2), VEFF_ART_TOP, t, VEFF_GREY, 2, 2); }
    else { char t[4]; put_number(t, algo + 1); text(c, cx + 2 * GAP + 4, cy - 4, t, VEFF_GREY, 2, 1); }
}

// one oscillator's wave, one cycle across the band
static void art_wave(void* c, int w, int level, int on) {
    axis(c, VEFF_DARK);
    const int L = VEFF_AXIS_L + 40, W = VEFF_AXIS_R - VEFF_AXIS_L - 80, Y = VEFF_AXIS_Y;
    const int amp = level ? 12 + sdiv(level * 34, 100) : 4;
    int px = L, py = Y;
    for (int i = 0; i <= 96; ++i) {
        const u32 ph = (u32)i * 44739242u;                             // 2^32 / 96
        const i32 s = w == fm4::W_NOISE ? fm4::table_read(fm4::WAVE[16], ph) : fm4::wave(w, ph);
        const int nx = L + sdiv(i * W, 96), ny = Y - (int)(((long)(s >> 16) * amp) >> 15);
        if (i) op1f_paint_line(c, px, py, nx, ny, 2, on ? VEFF_PINK : VEFF_GREY);
        px = nx; py = ny;
    }
    sparkles(c);
}

static const short E[9] = { 0, 145, 255, 330, 383, 420, 446, 460, 470 };   // 1 - e^-x, x 470
// an envelope: attack to the peak, decay to the sustain, a held part, the release
static void art_env(void* c, int att, int dec, int sus, int rel, int init, int peak, int loop, int on, int signed_levels) {
    const int L = VEFF_AXIS_L + 20, R = VEFF_AXIS_R - 20, base = signed_levels ? VEFF_AXIS_Y : VEFF_ART_BOTTOM - 14, H = signed_levels ? 44 : 88;
    axis(c, VEFF_DARK);
    // widths grow with the times' indices, the total held to the band
    const int wa = 8 + att * 2, wd = 8 + dec * 2, ws = 60, wr = 8 + rel * 2;
    const int total = wa + wd + ws + wr, span = R - L;
    const int xa = L + sdiv(wa * span, total), xd = xa + sdiv(wd * span, total), xs = xd + sdiv(ws * span, total);
    const int y0 = base - sdiv(init * H, 100), yp = base - sdiv(peak * H, 100), ys = base - sdiv(sus * H, 100);
    const unsigned col = on ? VEFF_PINK : VEFF_GREY;
    op1f_paint_line(c, L, y0, xa, yp, 2, col);
    // the decay and release as curves (eight pieces each)
    int px = xa, py = yp;
    for (int i = 1; i <= 8; ++i) {
        const int nx = xa + (((xd - xa) * i) >> 3), ny = yp + sdiv((ys - yp) * E[i], 470);
        op1f_paint_line(c, px, py, nx, ny, 2, col); px = nx; py = ny;
    }
    op1f_paint_line(c, xd, ys, xs, ys, 2, col);
    px = xs; py = ys;
    for (int i = 1; i <= 8; ++i) {
        const int nx = xs + (((R - xs) * i) >> 3), ny = ys + sdiv((base - ys) * E[i], 470);
        op1f_paint_line(c, px, py, nx, ny, 2, col); px = nx; py = ny;
    }
    dashed_v(c, xs, VEFF_ART_TOP + 6, VEFF_ART_BOTTOM - 4, VEFF_GREY);
    if (loop) { op1f_paint_line(c, xa, VEFF_ART_TOP + 4, xd, VEFF_ART_TOP + 4, 1, VEFF_WHITE); text(c, xd + 4, VEFF_ART_TOP, LOOP_NAMES[held(loop, 0, fm4::LOOPS - 1)], VEFF_WHITE, 2, 1); }
    sparkle(c, xa, yp - 6, 4, VEFF_WHITE);
}

// the filter's curve: low, high, band or notch around the cutoff, a peak for the resonance
static void art_filter(void* c, int type, int cut, int res, int slope, int on) {
    axis(c, VEFF_DARK);
    const int L = VEFF_AXIS_L, R = VEFF_AXIS_R, top = VEFF_ART_TOP + 18, bot = VEFF_ART_BOTTOM - 6;
    const int xc = L + sdiv(cut * (R - L), 127);
    const int bump = sdiv(res * 30, 100);
    int px = L, py = top;
    for (int x = L; x <= R; x += 4) {
        int y = top;
        const int d = x - xc;
        switch (type) {
            case fm4::FT_LP: y = d < 0 ? top - (d > -40 ? sdiv(bump * (40 + d), 40) : 0) : top + (slope ? d * 2 : d) - (d < 30 ? sdiv(bump * (30 - d), 30) : 0); break;
            case fm4::FT_HP: y = d > 0 ? top - (d < 40 ? sdiv(bump * (40 - d), 40) : 0) : top - (slope ? d * 2 : d) - (d > -30 ? sdiv(bump * (30 + d), 30) : 0); break;
            case fm4::FT_BP: { const int ad = d < 0 ? -d : d; y = top + (slope ? ad * 2 : ad) - (ad < 30 ? sdiv(bump * (30 - ad), 30) : 0); break; }
            case fm4::FT_NOTCH: { const int ad = d < 0 ? -d : d; y = ad < 40 ? bot - sdiv(ad * (bot - top), 40) : top; break; }
            default: y = top; break;
        }
        y = held(y, VEFF_ART_TOP + 4, bot);
        if (x > L) op1f_paint_line(c, px, py, x, y, 2, on ? VEFF_PINK : VEFF_GREY);
        px = x; py = y;
    }
    dashed_v(c, xc, VEFF_ART_TOP + 4, VEFF_ART_BOTTOM - 4, VEFF_WHITE);
}

static void art_lfo(void* c, int w, int on) {
    axis(c, VEFF_DARK);
    const int L = VEFF_AXIS_L + 40, W = VEFF_AXIS_R - VEFF_AXIS_L - 80, Y = VEFF_AXIS_Y;
    int px = L, py = Y; u32 seed = 77u; int held_v = 0;
    for (int i = 0; i <= 96; ++i) {
        const u32 ph = (u32)i * 89478485u;                             // two cycles
        int s;
        switch (w) {
            case fm4::LW_SIN: s = fm4::table_read(fm4::WAVE[0], ph) >> 16; break;
            case fm4::LW_SQR: s = ph < 0x80000000u ? 32767 : -32767; break;
            case fm4::LW_TRI: s = fm4::tri_of(ph) >> 16; break;
            case fm4::LW_UP: s = (i32)(ph ^ 0x80000000u) >> 16; break;
            case fm4::LW_DOWN: s = (i32)(~ph ^ 0x80000000u) >> 16; break;
            case fm4::LW_SH: if ((i == 0 || i == 12 || i == 24 || i == 36 || i == 48 || i == 60 || i == 72 || i == 84)) { seed = seed * 1664525u + 1013904223u; held_v = (i32)seed >> 16; } s = held_v; break;
            default: seed = seed * 1664525u + 1013904223u; s = (i32)seed >> 17; break;
        }
        const int nx = L + sdiv(i * W, 96), ny = Y - ((s * 40) >> 15);
        if (i) op1f_paint_line(c, px, py, nx, ny, 2, on ? VEFF_PINK : VEFF_GREY);
        px = nx; py = ny;
    }
    sparkles(c);
}

static void paint(void* c, u32 where, u32 how, int shift) {
    const int on = !(how & (u32)OP1F_SHOWN_OFF);
    op1f_paint_box(c, 0, 0, VEFF_W, VEFF_H, OP1F_COLOUR(0, 0, 0));
    int k[fm4::KNOBS];
    for (u32 i = 0; i < (u32)fm4::KNOBS; ++i) { int v = 0; if (op1f_param_heard(CARD, ASK_ENGINE, where, i, &v) != 0) v = 0; k[i] = v; }
    int x[fm4::EXTRAS];
    for (int i = 0; i < fm4::EXTRAS; ++i) x[i] = X[where][i];
    const u32 s = section < (u32)SECTIONS ? section : 0u;
    // the art
    if (s == S_MAIN) {
        art_algo(c, k[fm4::K_ALGO], x, on);
        text(c, VEFF_AXIS_L, VEFF_ART_TOP, fm4::PATCHES[held(k[fm4::K_PATCH], 0, fm4::PATCH_COUNT - 1)].name, VEFF_GREY, 2, 2);
    } else if (s <= 8u) {
        const int o = (int)(s - 1u) >> 1;
        const int* p = x + o * 16;
        if ((s - 1u) & 1u) art_env(c, p[fm4::E_ATT], p[fm4::E_DEC], p[fm4::E_SUS], p[fm4::E_REL], p[fm4::E_INIT], p[fm4::E_PEAK], p[fm4::E_LOOP], on, 0);
        else art_wave(c, p[fm4::O_WAVE], p[fm4::O_LEVEL], on);
        const fm4::Algo& A = fm4::ALGO[held(k[fm4::K_ALGO], 0, fm4::ALGOS - 1)];
        text(c, VEFF_AXIS_L, VEFF_ART_TOP, (A.car >> o & 1) ? "CARRIER" : "MODULATOR", VEFF_GREY, 2, 2);
    } else if (s == S_FILTER) art_filter(c, x[fm4::F_TYPE], k[fm4::K_CUT], k[fm4::K_RES], x[fm4::F_SLOPE], on);
    else if (s == S_FENV) art_env(c, x[fm4::FE_ATT], x[fm4::FE_DEC], x[fm4::FE_SUS], x[fm4::FE_REL], x[fm4::FE_INIT], x[fm4::FE_PEAK], x[fm4::FE_LOOP], on, 0);
    else if (s == S_LFO) art_lfo(c, x[fm4::L_WAVE], on);
    else {
        // the pitch envelope: 0, to the initial level, to the end level (signed, around the axis)
        art_env(c, x[fm4::P_ATT], x[fm4::P_DEC], x[fm4::P_END], 0, 0, x[fm4::P_INIT], 0, on, 1);
    }
    if (s != S_MAIN) {   // the algorithm, small, on every section: which oscillator this one is in it
        const int lit = s <= 8u ? (int)(s - 1u) >> 1 : -1;
        art_algo(c, k[fm4::K_ALGO], x, on, 400, VEFF_ART_TOP + 34, 0, lit);
    }
    dots(c, s);
    // the columns: the row of the knobs as they are (with shift or not), the other row small above them
    char t[8][20]; Column col[4];
    const int row = shift ? 4 : 0, other = shift ? 0 : 4;
    for (int i = 0; i < 8; ++i) {
        const Entry& e = TABLE[s][i];
        int frac = 0;
        if (e.kind == N_NONE) { t[i][0] = 0; continue; }
        const int v = e.at >= fm4::KNOB ? k[e.at - fm4::KNOB] : x[e.at];
        value_text(t[i], e, v, x, &frac);
        if (i >= row && i < row + 4) col[i - row] = { e.name, t[i], frac };
    }
    for (int i = 0; i < 4; ++i) if (TABLE[s][row + i].kind == N_NONE) col[i] = { 0, "", 0 };
    // the other row: label and value, small and grey, over each column
    for (int i = 0; i < 4 && s != S_MAIN; ++i) {
        const Entry& e = TABLE[s][other + i];
        if (e.kind == N_NONE) continue;
        char line[40], * q = put(line, e.name); q = put(q, " "); put(q, t[other + i]);
        text(c, VEFF_COL_X + i * VEFF_COL_W + 2, VEFF_ART_BOTTOM - 2, line, VEFF_GREY, 2, 1);
    }
    page(c, "OP-4", -1, col, shift ? (s == S_MAIN ? "SHIFT" : SECTION_NAMES[s]) : SECTION_NAMES[s], on);
    {   // the icon: four little boxes
        const int ix = 432, iy = 12;
        for (int o = 0; o < 4; ++o) op1f_paint_box(c, ix + o * 10, iy + 14 - o * 4, 8, 6, o == 0 ? VEFF_PINK : VEFF_WHITE);
    }
    if (how & (u32)OP1F_SHOWN_OFF) text(c, VEFF_MID_X - 40, VEFF_ART_BOTTOM - 20, "SWITCHED OFF", VEFF_PINK, 2, 2);
}

// ---------------------------------------------------------------- the frame (display thread)
static struct { u32 stood, refusal_said, hello; } fr;
extern "C" void veffop4_frame(const Op1fFrame* now) OP1F_NAMED("veffop4_frame");
extern "C" void veffop4_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    if (!fr.hello) { fr.hello = 1; op1f_log(3, LOG_FILE, 1, "veffop4: v1 start"); }
    if (!fr.stood) {
        if (op1f_page_stand_in(CARD, ASK_ENGINE, 0)) fr.stood = 1;
        else if (!fr.refusal_said) { fr.refusal_said = 1; op1f_log(2, LOG_FILE, 4, "veffop4: the base did not take its page"); }
    }
    const u32 riding = (u32)op1f_riding(CARD, ASK_ENGINE) & 0xffu;
    const u32 todo = reread | (riding & ~ready);
    reread = 0;
    for (u32 p = 0; p < (u32)SLOTS; ++p) if (todo >> p & 1u) kept_read(p);
    const u32 how = shown_how, where = shown_where & 7u;
    if (how & (u32)OP1F_SHOWN_UP) {
        // the patch knob turned: load that patch (the other knobs too)
        const int patch = knob_get(where, fm4::K_PATCH, last_patch[where]);
        if (patch != last_patch[where] && (ready >> where & 1u)) load_patch(where, patch, 1);
        // T1: the next section
        const u32 t1 = pending_t1;
        if (t1) { pending_t1 = 0; { u32 n = section + t1; while (n >= (u32)SECTIONS) n -= (u32)SECTIONS; section = n; } }
        // presses
        const u32 clicks = pending_click;
        pending_click &= ~clicks;
        if (clicks) {
            if (section == (u32)S_MAIN) {
                static const unsigned char GO[4] = { 1, 3, S_FILTER, S_LFO };
                u32 kn = 0; while (!(clicks >> kn & 1u)) ++kn;
                section = GO[kn];
            } else section = S_MAIN;
        }
        // turns on the pack's sections
        for (int sh = 0; sh < 2; ++sh) for (int kn = 0; kn < 4; ++kn) {
            const int t = pending_turn[sh][kn];
            if (!t) continue;
            pending_turn[sh][kn] -= t;
            const Entry& e = TABLE[section < (u32)SECTIONS ? section : 0][sh * 4 + kn];
            if (e.kind == N_NONE || e.at >= fm4::KNOB || !(ready >> where & 1u)) continue;
            const Kinds& kd = KINDS[e.kind];
            X[where][e.at] = held(X[where][e.at] + t * kd.step, kd.lo, kd.hi);
            unsaved |= 1u << where;
            unsaved_age = 0;
        }
    } else { pending_click = 0; pending_t1 = 0; for (int sh = 0; sh < 2; ++sh) for (int kn = 0; kn < 4; ++kn) pending_turn[sh][kn] = 0; }
    // the kept values are written once the turning has paused a few frames (a long list: not every notch)
    if (unsaved && ++unsaved_age >= 8u) { for (u32 p = 0; p < (u32)SLOTS; ++p) if (unsaved >> p & 1u) kept_write(p); unsaved_age = 0; }
    if (now->page == CARD && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP)) paint(now->canvas, where, how, now->shift != 0);
}
VEFF_FAST
