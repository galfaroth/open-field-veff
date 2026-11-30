// veffeq: a four-band EQ, as an effect of the unit's own lists (level 8 of open-field's base, with level 7 for the
// values past the four knobs and level 10 for the page). It changes no place of the firmware and names no address
// of it.
//
// What the owner meets:
//   `veffeq` in the unit's lists of effects (shift and T3 on a sound, the master's list on the mixer), and on every
//   wagon of fx train. It stands on the unit's `punch`.
//   The four knobs: the gains of LOW (a shelf), MID1 and MID2 (peaks) and HIGH (a shelf), -12 .. +12 dB, 0 dB at 50.
//   With shift held, the four knobs turn the bands' frequencies (kept with the sound, level 7, `veffeq_set`):
//   LOW 20 .. 630 Hz, MID1 80 Hz .. 2.5 kHz, MID2 320 Hz .. 10 kHz, HIGH 630 Hz .. 20 kHz.
//   A press of a knob: that band to 0 dB. With shift: a press of the 1st or 4th sets the shelf's frequency back, of
//   the 2nd or 3rd steps that peak's width (Q 0.4, 0.7, 1.0, 2.0, 4.0).
//
// The sound: four RBJ biquads in series (veffeq_dsp.h), stereo, direct form I in fixed point. A band at 0 dB is not
// run at all (its history follows the sound, so it comes back without a click); the coefficients are made again only
// when a band's gain, frequency or width changes. On the audio thread: no division, no 64-bit multiply, no float.

#include "build_r6e_card.h"
#include "veff_ui.h"
#include "veffeq_dsp.h"

enum { ASK_EFFECT = 0, ASK_KEEPS = 1, BLOCK_LEVEL_8 = 44, FRAME_LEVEL_4 = 40, INPUT_LEVEL_2 = 36 };
enum { CLICK_FIRST = 54, CLICK_LAST = 57, PRESS_FIRST = 61, PRESS_LAST = 64 };
enum { CHANNELS = 2, BLOCK = 64 };
enum { E_FLOW = 0, E_FM1 = 1, E_FM2 = 2, E_FHIGH = 3, E_Q1 = 4, E_Q2 = 5, EXTRAS = 6 };
enum { PLACES = 17 };
static const int EXTRA_START[EXTRAS] = { 47, 53, 60, 74, 2, 2 };       // 100 Hz, 500 Hz, 2.5 kHz, 8 kHz; Q 1.0
static const int EXTRA_MOST[EXTRAS] = { 100, 100, 100, 100, QS - 1, QS - 1 };
static const char KEY[] = "veffeq_set";
static const char LOG_FILE[] = "op1f/veffeq.cpp";

extern "C" const Op1fCard op1f_card_veffeq OP1F_NAMED("op1f_card_veffeq");

// ---------------------------------------------------------------- the values past the four knobs
// Each wagon instance of the effect (place OP1F_PLACE_HOSTED + n) keeps its own values too, in slots PLACES..,
// saved as one short member "e" (two hex digits a value, +128) in the wagon's kept text.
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

// ---------------------------------------------------------------- the sound (audio thread)
struct State { Band b[BANDS]; u32 ready; };
enum { STATE_BYTES = (sizeof(State) + 31) & ~31 };
static_assert(STATE_BYTES == 256, "the recipe's state_bytes");

static volatile u32 level;
static volatile u32 shown_where, shown_how;
// cycles of the last blocks, for the log: the unit's own counter, read around the work
static volatile u32 cyc_sum, cyc_most, cyc_blocks, cyc_bands;

static inline u32 cycles_now() {
#ifdef OP1F_HOST
    return 0;
#else
    u32 c; __asm__ volatile("%0 = CYCLES;" : "=d"(c)); return c;
#endif
}

static inline int band_q(int band, const int* x) { return band == BAND_MID1 ? x[E_Q1] : band == BAND_MID2 ? x[E_Q2] : 0; }

extern "C" void veffeq_process(const Op1fEffectBlock* now) OP1F_NAMED("veffeq_process");
extern "C" void veffeq_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || now->state == 0) return;
    const u32 t0 = cycles_now();
    State& st = *(State*)now->state;
    if (now->fresh || !st.ready || !now->on) {                         // a clean start: no history, coefficients anew
        u32* w = (u32*)&st;
        for (u32 i = 0; i < (u32)(sizeof(State) >> 2); ++i) w[i] = 0;
        st.ready = now->on ? 1u : 0u;
        if (!now->on) return;                                          // off: the sound as it came
    }
    const u32 frames = now->frames > (u32)BLOCK ? (u32)BLOCK : now->frames;
    if (frames < 2u) return;
    const int* v = now->values;
    const volatile int* e = extras_of(now->place);
    int x[EXTRAS];
    for (int k = 0; k < EXTRAS; ++k) x[k] = e ? e[k] : EXTRA_START[k];
    int* bus[CHANNELS] = { now->left, now->right };
    u32 ran = 0;
    for (int b = 0; b < BANDS; ++b) {
        Band& bd = st.b[b];
        const int gain = held(v[b], 0, 100);
        if (gain == GAIN_FLAT) {                                       // not run: its history follows the sound
            for (int ch = 0; ch < CHANNELS; ++ch) {
                const int* s = bus[ch];
                bd.z[ch][0] = bd.z[ch][2] = s[frames - 1];
                bd.z[ch][1] = bd.z[ch][3] = s[frames - 2];
            }
            continue;
        }
        const int g = BAND_G0[b] + held(x[b], 0, 100), q = band_q(b, x);
        const i32 key = band_key(gain, g, q);
        if (key != bd.key) { band_coef(bd.c, b, gain, g, q); bd.key = key; }
        band_run(bd.c, bd.z[0], bus[0], frames);
        band_run(bd.c, bd.z[1], bus[1], frames);
        ++ran;
    }
    const u32 sw = shown_where, pl = now->place;
    if (pl == sw || (pl >= 32u && sw >= 32u)) {                        // the page's glow: the peak out, while it is shown
        i32 peak = 0;
        const int* l = bus[0];
        for (u32 n = 0; n < frames; n += 4) { const i32 a = l[n] < 0 ? -(l[n] + 1) : l[n]; if (a > peak) peak = a; }
        level = (u32)peak;
    }
    const u32 dt = cycles_now() - t0;
    cyc_sum += dt; ++cyc_blocks; cyc_bands += ran;
    if (dt > cyc_most) cyc_most = dt;
}

extern "C" void veffeq_reset(unsigned place, void* state) OP1F_NAMED("veffeq_reset");
extern "C" void veffeq_reset(unsigned place, void* state) {
    (void)place;
    if (state == 0) return;
    u32* w = (u32*)state;
    for (u32 i = 0; i < (u32)(STATE_BYTES >> 2); ++i) w[i] = 0;
}

// ---------------------------------------------------------------- told by the base (display thread)
static volatile u32 reread[SLOT_WORDS];

extern "C" void veffeq_shown(unsigned where, unsigned how) OP1F_NAMED("veffeq_shown");
extern "C" void veffeq_shown(unsigned where, unsigned how) { shown_where = where; shown_how = how; }

static u32 place_of(unsigned where, unsigned which) {
    if (where == (unsigned)OP1F_KEEP_SYNTH) return which & 7u;
    if (where == (unsigned)OP1F_KEEP_DRUM) return 8u + (which & 7u);
    if (where == (unsigned)OP1F_KEEP_MASTER) return 16u;
    if (where == (unsigned)OP1F_KEEP_HOSTED) return (u32)OP1F_PLACE_HOSTED + which;
    return 0xffffffffu;
}

extern "C" void veffeq_changed(unsigned where, unsigned which, unsigned how) OP1F_NAMED("veffeq_changed");
extern "C" void veffeq_changed(unsigned where, unsigned which, unsigned how) {
    (void)how;
    const u32 p = place_of(where, which);
    { const u32 s = slot_of(p); if (s < (u32)SLOTS) bit_on(reread, s); }
}

// ---------------------------------------------------------------- the keys (input thread)
static volatile int pending_turn[4];
static volatile u32 pending_click;                                     // bits 0..3: a press; bits 4..7: shift and a press

extern "C" int veffeq_input(const Op1fInput* e) OP1F_NAMED("veffeq_input");
extern "C" int veffeq_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2 || !e->mine) return 0;
    if (e->what == (u32)OP1F_TURN && e->key < 4 && e->shift) {
        const int steps = e->turn >> 10;
        if (steps) pending_turn[e->key] += steps;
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

// ---------------------------------------------------------------- the frame (display thread)
static char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char* put_number(char* p, int v) {
    if (v < 0) { *p++ = '-'; v = -v; }
    char d[12]; int k = 0; u32 n = (u32)v;
    do { u32 tens = 0; while (n >= 10u) { n -= 10u; ++tens; __asm__("" : "+r"(n)); } d[k++] = (char)('0' + n); n = tens; } while (n && k < 11);
    while (k) *p++ = d[--k];
    *p = 0; return p;
}
static char* put_tenths(char* q, int t) {                              // t x 10 as "w.t"
    if (t < 0) { *q++ = '-'; t = -t; }
    int whole = 0; while (t >= 10) { t -= 10; ++whole; __asm__("" : "+r"(t)); }
    q = put_number(q, whole); *q++ = '.'; *q++ = (char)('0' + t); *q = 0;
    return q;
}

static void extras_start(u32 p) { for (int k = 0; k < EXTRAS; ++k) extra[p][k] = EXTRA_START[k]; }

// Our own form only: {"a":47,"b":53,"c":60,"d":74,"q":2,"r":2,"v":1}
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

static const char NAMES[EXTRAS] = { 'a', 'b', 'c', 'd', 'q', 'r' };

static void extras_read(u32 p) {
    if (p >= (u32)PLACES) {                                            // a wagon's: {"e":"<2 hex a value>"}
        char t[48];
        extras_start(p);
        if (op1f_value_get(&op1f_card_veffeq, OP1F_KEEP_HOSTED, p - (u32)PLACES, "e", t, sizeof t) > 0) {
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
    if (op1f_value_get(&op1f_card_veffeq, where, which, KEY, text, sizeof text) > 0)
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
        if (op1f_value_set(&op1f_card_veffeq, OP1F_KEEP_HOSTED, p - (u32)PLACES, "e", t) == 0) bit_off(unsaved, p);
        return;
    }
    unsigned where, which;
    where_of(p, &where, &which);
    char text[96], * q = text;
    for (int k = 0; k < EXTRAS; ++k) {
        q = put(q, k ? ",\"" : "{\""); *q++ = NAMES[k]; q = put(q, "\":"); q = put_number(q, extra[p][k]);
    }
    put(q, ",\"v\":1}");
    if (op1f_value_set(&op1f_card_veffeq, where, which, KEY, text) == 0) bit_off(unsaved, p);
}

// ---- the page: the common Veff page (veff_ui.h); the picture is the EQ's curve over a log axis of 20 Hz .. 20 kHz,
// pink between 0 dB and the curve, a ring on each band at its frequency and gain.
enum { PTS = 109, PX_STEP = 4 };                                       // 108 steps of 4 px over 24 .. 456
static inline int x_of_g(int g) { return veffui::VEFF_AXIS_L + ((g * 2212) >> 10); }   // g 0..200 over 432 px
static inline int y_of_db10(int d) {                                   // 12 dB is 48 px
    const int y = veffui::VEFF_AXIS_Y - ((d * 26214) >> 16);
    return held(y, veffui::VEFF_ART_TOP + 2, veffui::VEFF_ART_BOTTOM - 2);
}
static int db10_at(int g, const int* gain, const int* gb, const int* q) {
    int s = 0;
    for (int b = 0; b < BANDS; ++b) {
        if (gain[b] == GAIN_FLAT) continue;
        int sh;
        const int d = g - gb[b];
        if (b == BAND_LOW) sh = SHELF_SH[held(d, -200, 200) + 200];
        else if (b == BAND_HIGH) sh = SHELF_SH[held(-d, -200, 200) + 200];
        else sh = PEAK_SH[held(q[b], 0, QS - 1)][d < 0 ? -d : d];
        s += (DB_X10[gain[b]] * sh) >> 15;
    }
    return s;
}

static const char* const KNOB_NAMES[4] = { "LOW", "MID1", "MID2", "HIGH" };

static void icon_eq(void* c, unsigned colour) {                        // three faders, top right
    const int x = 432, y = 10;
    static const int at[3] = { 14, 5, 10 };
    for (int i = 0; i < 3; ++i) {
        const int fx = x + 8 + i * 12;
        op1f_paint_line(c, fx, y + 1, fx, y + 22, 1, colour);
        op1f_paint_box(c, fx - 3, y + at[i], 7, 3, colour);
    }
}

static void paint(void* canvas, u32 where, u32 how, int shift) {
    int v[4];
    for (u32 i = 0; i < 4u; ++i) if (op1f_param_heard(&op1f_card_veffeq, ASK_EFFECT, where, i, &v[i]) != 0) v[i] = GAIN_FLAT;
    for (int i = 0; i < 4; ++i) v[i] = held(v[i], 0, 100);
    int x[EXTRAS];
    for (int k = 0; k < EXTRAS; ++k) x[k] = slot_of(where) < (u32)SLOTS ? extra[slot_of(where)][k] : EXTRA_START[k];
    int gb[BANDS], q[BANDS];
    for (int b = 0; b < BANDS; ++b) { gb[b] = BAND_G0[b] + held(x[b], 0, 100); q[b] = band_q(b, x); }
    static char texts[4][16], labels[4][12];
    veffui::Column col[4];
    for (int c = 0; c < 4; ++c) {
        char* t = texts[c];
        if (!shift) {
            const int d = DB_X10[v[c]];
            if (d > 0) t = put(t, "+");
            t = put_tenths(t, d); put(t, " dB");
            col[c].frac = (v[c] * 10486) >> 10;
            col[c].label = KNOB_NAMES[c];
        } else {
            const int hz = FREQ_HZ[gb[c]];
            if (hz < 1000) { t = put_number(t, hz); put(t, " Hz"); }
            else {
                int h = hz + 50, k10 = 0; while (h >= 100) { h -= 100; ++k10; __asm__("" : "+r"(h)); }   // tenths of a kHz
                if (k10 < 100) t = put_tenths(t, k10);
                else { int k = 0; while (k10 >= 10) { k10 -= 10; ++k; __asm__("" : "+r"(k10)); } t = put_number(t, k); }
                put(t, "k");
            }
            col[c].frac = (held(x[c], 0, 100) * 10486) >> 10;
            if (c == BAND_MID1 || c == BAND_MID2) {
                char* l = labels[c]; l = put(l, c == BAND_MID1 ? "M1 Q" : "M2 Q"); put_tenths(l, Q_X10[q[c]]);
                col[c].label = labels[c];
            } else col[c].label = KNOB_NAMES[c];
        }
        col[c].value = texts[c];
    }
    const int on = (how & (u32)OP1F_SHOWN_OFF) ? 0 : 1;
    veffui::page(canvas, "EQ", -1, col, shift ? "SHIFT" : 0, on);
    icon_eq(canvas, VEFF_WHITE);

    static i32 env;                                                    // Q31, follows the sound's peak, slowly
    env += ((i32)(level >> 4)) - (env >> 4);
    const unsigned white = on ? VEFF_WHITE : VEFF_GREY, grey = VEFF_DARK;
    const int glow = 120 + (int)(((env >> 16) * 120) >> 15);           // the fill's strength: 120 .. 240 of 256
    const unsigned fill = on ? veffui::pink(glow) : veffui::dim(0x85, 0x83, 0x8b, 80);
    // the grid: 100 Hz, 1 kHz, 10 kHz
    static const int GRID[3] = { 47, 113, 180 };
    static const char* const GRID_T[3] = { "100", "1K", "10K" };
    for (int i = 0; i < 3; ++i) {
        const int gx = x_of_g(GRID[i]);
        veffui::dashed_v(canvas, gx, veffui::VEFF_ART_TOP + 4, veffui::VEFF_ART_BOTTOM - 16, grey, 2, 4);
        veffui::text(canvas, gx + 4, veffui::VEFF_ART_BOTTOM - 14, GRID_T[i], VEFF_GREY, 2, 1);
    }
    int ys[PTS];
    for (int i = 0; i < PTS; ++i) {
        const int g = (i * 7585) >> 12;                                // i x 200/108
        ys[i] = y_of_db10(db10_at(g, v, gb, q));
    }
    const int y0 = veffui::VEFF_AXIS_Y;
    for (int i = 1; i < PTS; ++i) {                                    // pink between 0 dB and the curve
        const int xa = veffui::VEFF_AXIS_L + (i - 1) * PX_STEP;
        const int m = (ys[i - 1] + ys[i]) >> 1;
        const int top = m < y0 ? m : y0, h = m < y0 ? y0 - m : m - y0;
        if (h) op1f_paint_box(canvas, xa, top, PX_STEP, h, fill);
    }
    veffui::axis(canvas, white);
    for (int i = 1; i < PTS; ++i)
        op1f_paint_line(canvas, veffui::VEFF_AXIS_L + (i - 1) * PX_STEP, ys[i - 1], veffui::VEFF_AXIS_L + i * PX_STEP, ys[i], 2, white);
    const int r = 5 + (int)(((env >> 16) * 2) >> 15);
    for (int b = 0; b < BANDS; ++b) {                                  // each band's ring, at its frequency and gain
        const int X = x_of_g(gb[b]), Y = y_of_db10(DB_X10[v[b]]);
        const int flat = v[b] == GAIN_FLAT;
        veffui::disc(canvas, X, Y, flat ? 3 : r, OP1F_COLOUR(0, 0, 0));
        veffui::ring(canvas, X, Y, flat ? 3 : r, flat ? 3 : r, flat || !on ? VEFF_GREY : (shift ? VEFF_PINK : white), 2, 3);
    }
    veffui::sparkles(canvas);
}

static struct { u32 asked, logged; } f;

extern "C" void veffeq_frame(const Op1fFrame* now) OP1F_NAMED("veffeq_frame");
extern "C" void veffeq_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    {   // our own black page stands in for the effect page, so the base prints no name over it
        static void* page_doc; static u32 page_tried, page_stood;
        if (!page_tried) { page_tried = 1; page_doc = op1f_picture(&op1f_card_veffeq, "veffeqpage.svg"); }
        if (page_doc && !page_stood) page_stood = (u32)op1f_page_stand_in(&op1f_card_veffeq, ASK_EFFECT, page_doc);
    }
    if (!f.asked) {
        f.asked = 1;
        { for (u32 p = 0; p < (u32)SLOTS; ++p) extras_start(p); for (u32 p = (u32)PLACES; p < (u32)SLOTS; ++p) bit_on(extra_ready, p); }
        op1f_log(3, LOG_FILE, 1, "veffeq: ready");
    }
    if (cyc_blocks >= 4096u) {                                         // every ~6 s of sound through it: the cost, for the log
        const u32 n = cyc_blocks, s = cyc_sum, most = cyc_most, bands = cyc_bands;
        cyc_blocks = 0; cyc_sum = 0; cyc_most = 0; cyc_bands = 0;
        op1f_log(3, LOG_FILE, 2, "veffeq: %u blocks, %u cycles a block on average, %u at most, %u bands run",
                 n, s >> 12, most, bands);
    }
    const u32 riding = (u32)op1f_riding(&op1f_card_veffeq, ASK_EFFECT);
    u32 todo[SLOT_WORDS];
    for (u32 i = 0; i < (u32)SLOT_WORDS; ++i) { todo[i] = reread[i]; reread[i] &= ~todo[i]; }
    todo[0] |= riding & ~extra_ready[0] & ((1u << PLACES) - 1u);
    for (u32 p = 0; p < (u32)SLOTS; ++p) if (bit_of(todo, p)) extras_read(p);
    const u32 how = shown_how, where = shown_where;
    const u32 ws = slot_of(where);
    if ((how & (u32)OP1F_SHOWN_UP) && ws < (u32)SLOTS) {
        for (int k = 0; k < 4; ++k) {
            const int t = pending_turn[k];
            if (!t) continue;
            pending_turn[k] -= t;
            extra[ws][k] = held(extra[ws][k] + t, 0, EXTRA_MOST[k]);
            bit_on(unsaved, ws);
        }
        const u32 clicks = pending_click;
        pending_click &= ~clicks;
        for (int k = 0; k < 4; ++k) {
            if (clicks >> k & 1u) op1f_param_set(&op1f_card_veffeq, ASK_EFFECT, where, (unsigned)k, GAIN_FLAT);
            if (clicks >> (4 + k) & 1u) {
                if (k == BAND_MID1 || k == BAND_MID2) { const int e = k == BAND_MID1 ? E_Q1 : E_Q2; extra[ws][e] = extra[ws][e] >= QS - 1 ? 0 : extra[ws][e] + 1; }
                else extra[ws][k] = EXTRA_START[k];
                bit_on(unsaved, ws);
            }
        }
    } else {
        for (int k = 0; k < 4; ++k) pending_turn[k] = 0;
        pending_click = 0;
    }
    for (u32 p = 0; p < (u32)SLOTS; ++p) if (bit_of(unsaved, p)) extras_write(p);
    if (now->page == &op1f_card_veffeq && now->canvas != 0 && (how & (u32)OP1F_SHOWN_UP))
        paint(now->canvas, where, how, now->shift != 0);
}
