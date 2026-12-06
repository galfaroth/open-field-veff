#define HOST_EXTRAS 2
// Host test of vefftransient's sound and page, on a computer (not a unit). Built by run_tests.sh with -DOP1F_HOST: the
// Blackfin builtins are replaced by the fallbacks in vefftransient.cpp, the base's helpers by the stand-ins below. Run it
// under the address and undefined-behaviour sanitizers. It renders test sounds through several settings into WAV
// files in the folder given as the first argument, checks each render (no runaway values, no unexpected clipping,
// silence in gives silence out, the same input gives the same output) and the checks of the effect below, and
// writes the page (and the shift page) as PPM there. It ends with "ALL PASSED" or the failures, one a line.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <string>
#include <vector>

#include "../vefftransient.cpp"

// ---------------------------------------------------------------- the base's helpers, stood in
extern "C" const Op1fCard op1f_card_vefftransient = {};
static int host_values[4];
extern "C" int op1f_param_heard(const Op1fCard*, unsigned, unsigned, unsigned index, int* out) { *out = host_values[index & 3]; return 0; }
extern "C" int op1f_param_set(const Op1fCard*, unsigned, unsigned, unsigned index, int value) { host_values[index & 3] = value; return 0; }
extern "C" int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char*, unsigned) { return 0; }
extern "C" int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char*) { return 0; }
extern "C" void* op1f_picture(const Op1fCard*, const char*) { return 0; }
extern "C" int op1f_page_stand_in(const Op1fCard*, unsigned, void*) { return 0; }
extern "C" unsigned op1f_riding(const Op1fCard*, unsigned) { return 1u; }
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}

enum { SS = 2, CW = 480 * SS, CH = 224 * SS };
static std::vector<uint8_t> canvas_rgb;
static long paint_outside = 0;
static void plot(int x, int y, unsigned c) {
    if (x < 0 || y < 0 || x >= CW || y >= CH) { ++paint_outside; return; }
    uint8_t* p = &canvas_rgb[(size_t)(y * CW + x) * 3];
    p[0] = (uint8_t)(((c >> 11) & 31) * 255 / 31); p[1] = (uint8_t)(((c >> 5) & 63) * 255 / 63); p[2] = (uint8_t)((c & 31) * 255 / 31);
}
extern "C" void op1f_paint_box(void*, int x, int y, int w, int h, unsigned c) {
    for (int j = y * SS; j < (y + h) * SS; ++j) for (int i = x * SS; i < (x + w) * SS; ++i) plot(i, j, c);
}
extern "C" void op1f_paint_line(void*, int x0, int y0, int x1, int y1, int width, unsigned c) {
    const double ax = (x0 + 0.5) * SS, ay = (y0 + 0.5) * SS, bx = (x1 + 0.5) * SS, by = (y1 + 0.5) * SS;
    const double r = width * SS * 0.5;
    const int lx = (int)std::floor(std::fmin(ax, bx) - r), hx = (int)std::ceil(std::fmax(ax, bx) + r);
    const int ly = (int)std::floor(std::fmin(ay, by) - r), hy = (int)std::ceil(std::fmax(ay, by) + r);
    const double dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    for (int y = ly; y <= hy; ++y) for (int x = lx; x <= hx; ++x) {
        const double px = x + 0.5, py = y + 0.5;
        double t = len2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / len2 : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        const double qx = ax + t * dx - px, qy = ay + t * dy - py;
        if (qx * qx + qy * qy <= r * r) plot(x, y, c);
    }
}

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

#ifndef HOST_EXTRAS
#define HOST_EXTRAS 1
#endif
struct Setting { const char* name; int v[4]; int x[HOST_EXTRAS]; };

typedef std::vector<int> Wave;
static const int SR = 44100;
static int round_blocks(int n) { return (n + 63) & ~63; }

struct Runner {
    void* mem;
    int values[4];
    bool first = true, on = true;
    explicit Runner(const Setting& s) {
        mem = std::calloc(1, STATE_BYTES);
        std::memcpy(values, s.v, sizeof values);
#if EXTRAS
        for (int k = 0; k < EXTRAS; ++k) extra[0][k] = s.x[k];
        bit_on(extra_ready, 0);
#endif
        vefftransient_reset(0, mem);
    }
    ~Runner() { std::free(mem); }
    void block(int* l, int* r) {
        Op1fEffectBlock b = {};
        b.bytes = 44; b.place = 0; b.frames = 64; b.left = l; b.right = r; b.values = values;
        b.on = on ? 1u : 0u; b.fresh = first ? 1u : 0u; b.period = 60214886u; b.playing = 1; b.state = mem;
        first = false;
        vefftransient_process(&b);
    }
    void run(Wave& l, Wave& r) { for (size_t n = 0; n + 64 <= l.size(); n += 64) block(&l[n], &r[n]); }
};

// ---------------------------------------------------------------- test sounds (Q31)
static uint32_t rng = 12345u;
static int noise() { rng = rng * 1664525u + 1013904223u; return (int)rng; }
static int q31(double x) { x = x > 0.999999 ? 0.999999 : x < -0.999999 ? -0.999999 : x; return (int)std::lrint(x * 2147483647.0); }
static void make_drums(Wave& l, Wave& r, int frames) {                 // kick, hat, snare at 120 bpm, about -6 dB peaks
    l.assign(frames, 0); r.assign(frames, 0);
    const int step = SR / 4;                                           // eighth notes
    for (int n = 0; n < frames; ++n) {
        const int k = n % (2 * step), s = n % (4 * step), h = n % (step / 2 > 0 ? step / 2 : 1);
        double x = 0;
        x += 0.45 * std::exp(-k / 2500.0) * std::sin(2 * M_PI * (55.0 * k / SR + 2.0 * (1 - std::exp(-k / 600.0))));
        if (s >= 2 * step) { const int t = s - 2 * step; x += 0.25 * std::exp(-t / 1800.0) * (noise() / 2147483648.0) + 0.15 * std::exp(-t / 3000.0) * std::sin(2 * M_PI * 190.0 * t / SR); }
        x += 0.07 * std::exp(-h / 300.0) * (noise() / 2147483648.0);
        l[n] = q31(x); r[n] = q31(x * 0.9);
    }
}
static void make_chord(Wave& l, Wave& r, int frames) {                 // a saw chord with a slow swell, about -6 dB
    l.assign(frames, 0); r.assign(frames, 0);
    static const double F[4] = { 110.0, 164.8, 220.0, 277.2 };
    for (int n = 0; n < frames; ++n) {
        double x = 0;
        for (int i = 0; i < 4; ++i) { const double ph = std::fmod(F[i] * n / SR, 1.0); x += 0.12 * (2 * ph - 1); }
        x *= 0.6 + 0.4 * std::sin(2 * M_PI * 0.5 * n / SR);
        l[n] = q31(x); r[n] = q31(x * 0.95 + 0.01 * std::sin(2 * M_PI * 3000.0 * n / SR));
    }
}
static void make_voice(Wave& l, Wave& r, int frames) {                 // a buzzy "vowel": pulse train through two resonances
    l.assign(frames, 0); r.assign(frames, 0);
    double y1 = 0, y2 = 0, z1 = 0, z2 = 0, most = 1e-9;
    std::vector<double> buf(frames);
    const double f1 = 700, f2 = 1200, rr = 0.995;
    const double c1 = 2 * rr * std::cos(2 * M_PI * f1 / SR), c2 = 2 * rr * std::cos(2 * M_PI * f2 / SR);
    for (int n = 0; n < frames; ++n) {
        const double pitch = 130.0 * (1 + 0.02 * std::sin(2 * M_PI * 5.0 * n / SR));
        const double e = std::fmod(pitch * n / SR, 1.0) < pitch / SR ? 1.0 : 0.0;
        const double a = e + c1 * y1 - rr * rr * y2; y2 = y1; y1 = a;
        const double b = e + c2 * z1 - rr * rr * z2; z2 = z1; z1 = b;
        buf[n] = a + 0.6 * b;
        if (std::fabs(buf[n]) > most) most = std::fabs(buf[n]);
    }
    for (int n = 0; n < frames; ++n) { l[n] = q31(0.5 * buf[n] / most); r[n] = l[n]; }   // peaks at -6 dB
}

static void write_wav(const std::string& path, const Wave& l, const Wave& r) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t frames = (uint32_t)l.size(), bytes = frames * 4;
    auto u32w = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16w = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32w(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32w(16); u16w(1); u16w(2); u32w(SR); u32w(SR * 4); u16w(4); u16w(16);
    std::fwrite("data", 1, 4, f); u32w(bytes);
    for (uint32_t n = 0; n < frames; ++n) { u16w((uint16_t)(int16_t)(l[n] >> 16)); u16w((uint16_t)(int16_t)(r[n] >> 16)); }
    std::fclose(f);
}

struct Stats { double peak, rms; long clipped; };
static Stats stats(const Wave& l, const Wave& r, size_t from = 0, size_t to = (size_t)-1) {
    Stats s = { 0, 0, 0 };
    double sum = 0; size_t count = 0;
    if (to > l.size()) to = l.size();
    for (size_t n = from; n < to; ++n) for (int c = 0; c < 2; ++c) {
        const double x = (c ? r[n] : l[n]) / 2147483648.0;
        const double a = std::fabs(x);
        if (a > s.peak) s.peak = a;
        if (a >= 0.9999) ++s.clipped;
        sum += x * x; ++count;
    }
    s.rms = count ? std::sqrt(sum / count) : 0;
    return s;
}
static double db(double x) { return x > 0 ? 20 * std::log10(x) : -999; }

static void save_page(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    std::fprintf(f, "P6\n%d %d\n255\n", CW, CH);
    std::fwrite(canvas_rgb.data(), 1, canvas_rgb.size(), f);
    std::fclose(f);
}
static void paint_pages(const std::string& out, const Setting& s, Wave l, Wave r) {
    for (int shift = 0; shift < 2; ++shift) {
        Runner rn(s);
        std::memcpy(host_values, s.v, sizeof host_values);
        vefftransient_shown(0, OP1F_SHOWN_UP);
        rn.run(l, r);
        Op1fFrame fr = {}; fr.bytes = sizeof fr; fr.page = &op1f_card_vefftransient; fr.canvas = &fr; fr.shift = (unsigned)shift;
        canvas_rgb.assign((size_t)CW * CH * 3, 0);
        for (int k = 0; k < 8; ++k) { canvas_rgb.assign((size_t)CW * CH * 3, 0); vefftransient_frame(&fr); }
        save_page(out + (shift ? "/page-shift.ppm" : "/page.ppm"));
    }
    CHECK(paint_outside == 0, "the page painted %ld pixels outside the screen", paint_outside);
}

// renders one setting over one sound; the generic checks
typedef void (*Maker)(Wave&, Wave&, int);
static Wave last_in_l, last_in_r, last_l, last_r;
static void render(const std::string& out, const Setting& s, const char* sound, Maker make, int frames, double clip_allowed) {
    Wave l, r; rng = 12345u; make(l, r, frames);
    last_in_l = l; last_in_r = r;
    Wave l2 = l, r2 = r;
    Runner a(s); a.run(l, r);
    Runner b(s); b.run(l2, r2);
    CHECK(l == l2 && r == r2, "%s / %s: the same input gave different output", s.name, sound);
    const Stats st = stats(l, r);
    CHECK(st.peak <= 1.0 && std::isfinite(st.rms), "%s / %s: runaway values", s.name, sound);
    const double clipped = (double)st.clipped / (2.0 * l.size());
    CHECK(clipped <= clip_allowed, "%s / %s: %.3f%% of samples at full scale (allowed %.3f%%)", s.name, sound, clipped * 100, clip_allowed * 100);
    std::printf("  %-14s %-7s peak %6.1f dB  rms %6.1f dB  clipped %.3f%%\n", s.name, sound, db(st.peak), db(st.rms), clipped * 100);
    write_wav(out + "/" + s.name + "-" + sound + ".wav", l, r);
    last_l = l; last_r = r;
    // silence in, silence out (after the effect has settled from a start on silence)
    Wave zl((size_t)round_blocks(SR), 0), zr((size_t)round_blocks(SR), 0);
    Runner z(s); z.run(zl, zr);
    bool silent = true;
    for (size_t n = 0; n < zl.size(); ++n) if (zl[n] || zr[n]) { silent = false; break; }
    CHECK(silent, "%s: silence in did not give silence out", s.name);
}

// ---------------------------------------------------------------- vefftransient's own checks
//   - the neutral settings (attack 0, sustain 0, drive 0, output 100 %, clip off) leave the sound bit for bit;
//   - switched off, the sound passes bit for bit;
//   - attack +100 % raises the drums' crest factor, attack -100 % lowers it;
//   - sustain +100 % raises the level between the hits, sustain -100 % lowers it;
//   - the far ends (attack and sustain +100 %, drive 100 %, output 200 %) stay bounded with each clip mode.
static double crest(const Wave& l, const Wave& r) { const Stats s = stats(l, r); return s.peak / (s.rms + 1e-12); }
static double tails(const Wave& l, const Wave& r) {                   // rms of the later 3/4 of each eighth
    double sum = 0; long count = 0;
    const int step = SR / 4;
    for (size_t n = 0; n < l.size(); ++n) if ((int)(n % step) > step / 4) { const double x = l[n] / 2147483648.0; sum += x * x; ++count; }
    return std::sqrt(sum / (count ? count : 1));
}

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : ".";
    const int frames = round_blocks(4 * SR);
    const Setting NEUTRAL = { "neutral", { 50, 50, 0, 50 }, { 0, 0 } };
    {   // neutral and off: bit for bit
        Wave l, r; rng = 12345u; make_drums(l, r, frames);
        const Wave l0 = l, r0 = r;
        Runner a(NEUTRAL); a.run(l, r);
        CHECK(l == l0 && r == r0, "neutral settings changed the sound");
        Wave l2 = l0, r2 = r0;
        const Setting HOT = { "hot", { 100, 0, 60, 70 }, { 1, 1 } };
        Runner b(HOT); b.on = false; b.run(l2, r2);
        CHECK(l2 == l0 && r2 == r0, "switched off, the sound changed");
    }
    const Setting S[] = {
        { "neutral",        { 50, 50, 0, 50 },  { 0, 0 } },
        { "attack+100",     { 100, 50, 0, 50 }, { 0, 0 } },
        { "attack-100",     { 0, 50, 0, 50 },   { 0, 0 } },
        { "sustain+100",    { 50, 100, 0, 50 }, { 0, 0 } },
        { "sustain-100",    { 50, 0, 0, 50 },   { 0, 0 } },
        { "punchy-slow",    { 90, 30, 20, 50 }, { 2, 1 } },
        { "drive-soft",     { 50, 50, 60, 50 }, { 0, 1 } },
        { "far-hard",       { 100, 100, 100, 100 }, { 0, 2 } },
        { "far-soft",       { 100, 100, 100, 100 }, { 1, 1 } },
        { "far-off",        { 100, 100, 100, 100 }, { 2, 0 } },
    };
    const bool loud[] = { false, true, false, true, false, true, true, true, true, true };   // the shaper boosts up to 4x and clips, as the OP-XY's does
    std::printf("vefftransient renders:\n");
    double c_dry = 0, c_up = 0, c_down = 0, t_dry = 0, t_up = 0, t_down = 0;
    for (size_t i = 0; i < sizeof S / sizeof S[0]; ++i) {
        render(out, S[i], "drums", make_drums, frames, loud[i] ? 1.0 : 0.0);
        if (i == 0) t_dry = tails(last_l, last_r);
        if (i == 3) t_up = tails(last_l, last_r);
        if (i == 4) t_down = tails(last_l, last_r);
        render(out, S[i], "chord", make_chord, frames, loud[i] ? 1.0 : 0.0);
    }
    {   // the crest factor, on the drums 12 dB down (so the attack's boost does not reach full scale)
        double* c[3] = { &c_dry, &c_up, &c_down };
        for (int i = 0; i < 3; ++i) {
            Wave l, r; rng = 12345u; make_drums(l, r, frames);
            for (size_t n = 0; n < l.size(); ++n) { l[n] /= 4; r[n] /= 4; }
            Runner a(S[i]); a.run(l, r);
            *c[i] = crest(l, r);
        }
    }
    { Wave l, r; rng = 12345u; make_drums(l, r, frames); write_wav(out + "/dry-drums.wav", l, r); make_chord(l, r, frames); write_wav(out + "/dry-chord.wav", l, r); }
    std::printf("crest: dry %.2f, attack+100 %.2f, attack-100 %.2f; tails rms: dry %.1f dB, sustain+100 %.1f dB, sustain-100 %.1f dB\n",
                c_dry, c_up, c_down, db(t_dry), db(t_up), db(t_down));
    CHECK(c_up > c_dry * 1.1, "attack +100 %% did not sharpen the hits (crest %.2f vs %.2f)", c_up, c_dry);
    CHECK(c_down < c_dry * 0.95, "attack -100 %% did not soften the hits (crest %.2f vs %.2f)", c_down, c_dry);
    CHECK(t_up > t_dry * 1.2, "sustain +100 %% did not raise the tails");
    CHECK(t_down < t_dry * 0.8, "sustain -100 %% did not lower the tails");
    { Wave l, r; rng = 12345u; make_drums(l, r, round_blocks(SR)); paint_pages(out, S[5], l, r); }
    if (fails) { std::printf("%d FAILED\n", fails); return 1; }
    std::printf("ALL PASSED\n");
    return 0;
}
