// veffop4 host test: renders every patch, every algorithm and every wave through operator_core.h on a computer
// (address and undefined-behaviour sanitizers), checks the sound, and writes WAV files (88,200 Hz, mono, 16-bit) into
// the folder given as the first argument. Exits non-zero on a failure. Build and run with tests/run_tests.sh.
#define OP1F_HOST 1
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <string>
#include "../patches.h"

using namespace fm4;
static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const u32 STEP_A4 = 21426141u;
static u32 step_of(double midi) { return (u32)std::lround(STEP_A4 * std::pow(2.0, (midi - 69) / 12.0)); }
static const u32 PERIOD_120 = (u32)((44100.0 * 60 / 120 / 96) * 262144);   // a 96th of a beat at 120 BPM

static void write_wav(const std::string& path, const std::vector<short>& d) {
    FILE* f = std::fopen(path.c_str(), "wb"); if (!f) return;
    const u32 bytes = (u32)d.size() * 2, rate = 88200;
    auto w32 = [&](u32 x) { std::fwrite(&x, 4, 1, f); };
    auto w16 = [&](unsigned short x) { std::fwrite(&x, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(1);
    w32(rate); w32(rate * 2); w16(2); w16(16); std::fwrite("data", 1, 4, f); w32(bytes);
    std::fwrite(d.data(), 2, d.size(), f); std::fclose(f);
}

struct Result { double peak, rms_on, rms_tail; u32 zero_cross; std::vector<short> wav; };
// one note: `on` seconds held, `off` seconds after
static Result play(const int* x, const int* k, double midi, double on, double off, int vel = 0x60000000) {
    Voice v{}; clear(v);
    Result r{}; i32 out[FRAMES];
    const int on_blocks = (int)(on * 88200 / FRAMES), all = on_blocks + (int)(off * 88200 / FRAMES);
    double s_on = 0, s_tail = 0; int n_on = 0, n_tail = 0; i32 last = 0;
    for (int bk = 0; bk < all; ++bk) {
        u32 ev = bk == 0 ? (EV_FRESH | EV_BEGINS) : bk == on_blocks ? EV_ENDS : 0;
        Block b{ k, x, step_of(midi), vel, ev, PERIOD_120, out };
        render(v, b);
        for (int i = 0; i < FRAMES; ++i) {
            const double s = out[i] / 2147483648.0;
            r.peak = std::max(r.peak, std::fabs(s));
            if (bk < on_blocks) { s_on += s * s; ++n_on; } else if (bk > all - 40) { s_tail += s * s; ++n_tail; }
            if ((out[i] ^ last) < 0) ++r.zero_cross;
            last = out[i];
            r.wav.push_back((short)(out[i] >> 16));
        }
    }
    r.rms_on = std::sqrt(s_on / std::max(1, n_on)); r.rms_tail = std::sqrt(s_tail / std::max(1, n_tail));
    return r;
}

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : ".";
    int x[EXTRAS], k[KNOBS];

    // 1. the note's pitch from the step
    for (int m = 24; m <= 108; m += 7) {
        const int q = note_q8(step_of(m));
        CHECK(std::abs(q - m * 256) < 40, "note_q8 for %d gave %.2f", m, q / 256.0);
    }

    // 2. a plain sine at A4 sounds at 440 Hz
    patch_load(0, x, k);
    {
        Result r = play(x, k, 69, 1.0, 0.3);
        const double hz = r.zero_cross / 2.0 / 1.04;
        CHECK(std::fabs(hz - 440) < 440 * 0.08, "init's A4 counts %.1f Hz (zero crossings)", hz);
        CHECK(r.peak > 0.2 && r.peak <= 1.0, "init's peak %.3f", r.peak);
        CHECK(r.rms_tail < 0.001, "init's release leaves %.4f", r.rms_tail);
    }

    // 3. every patch at three notes: sound, no overload, a release that ends
    for (int p = 0; p < (int)PATCH_COUNT; ++p) {
        patch_load(p, x, k);
        std::vector<short> all;
        for (int m : { 36, 60, 84 }) {
            Result r = play(x, k, m, 1.2, 2.5);
            CHECK(r.rms_on > 0.005, "%s note %d is silent (rms %.4f)", PATCHES[p].name, m, r.rms_on);
            CHECK(r.peak < 1.0, "%s note %d peaks at %.3f", PATCHES[p].name, m, r.peak);
            all.insert(all.end(), r.wav.begin(), r.wav.end());
        }
        std::string n = PATCHES[p].name; for (char& c : n) c = c == ' ' ? '_' : (char)std::tolower(c);
        write_wav(dir + "/patch_" + std::to_string(p) + "_" + n + ".wav", all);
        std::printf("patch %-8s ok\n", PATCHES[p].name);
    }

    // 4. every algorithm, with all four oscillators on, sounds and stays in range
    for (int a = 0; a < ALGOS; ++a) {
        patch_load(0, x, k);
        k[K_ALGO] = a;
        for (int o = 0; o < OPS; ++o) { x[o * PER_OP + O_LEVEL] = 80; x[o * PER_OP + O_COARSE] = o + 1; x[o * PER_OP + O_FB] = o == 3 ? 40 : 0; }
        Result r = play(x, k, 57, 0.5, 0.5);
        CHECK(r.rms_on > 0.01 && r.peak < 1.0, "algorithm %d: rms %.4f peak %.3f", a + 1, r.rms_on, r.peak);
    }

    // 5. every wave, as carrier and as modulator, and every filter, slope, LFO wave, loop mode and dest
    for (int w = 0; w < WAVES; ++w) {
        patch_load(1, x, k);
        x[O_WAVE] = w; x[PER_OP + O_WAVE] = w;
        Result r = play(x, k, 60, 0.3, 0.2);
        CHECK(r.rms_on > 0.003 && r.peak < 1.0, "wave %d: rms %.4f peak %.3f", w, r.rms_on, r.peak);
    }
    for (int ft = 0; ft < FTYPES; ++ft) for (int sl = 0; sl < 2; ++sl) for (int res : { 0, 60, 100 }) {
        patch_load(5, x, k);
        x[F_TYPE] = ft; x[F_SLOPE] = sl; k[K_RES] = res; x[F_ENV] = 100; x[FE_DEC] = 70; x[F_DRIVE] = 60;
        for (int cut : { 10, 70, 127 }) {
            k[K_CUT] = cut;
            Result r = play(x, k, 48, 0.4, 0.1);
            CHECK(r.peak <= 1.0, "filter %d/%d res %d cut %d peaks %.3f", ft, sl, res, cut, r.peak);
        }
    }
    for (int lw = 0; lw < LWAVES; ++lw) for (int sy : { 0, 3, 8 }) for (int d = 0; d < DESTS; ++d) {
        patch_load(7, x, k);
        x[L_WAVE] = lw; x[L_SYNC] = sy; x[L_DEST] = d; x[L_AMP] = 100; x[L_PITCH] = 100; x[L_FILT] = 100; x[F_TYPE] = FT_BP;
        Result r = play(x, k, 64, 0.3, 0.1);
        CHECK(r.peak <= 1.0, "lfo %d sync %d dest %d peaks %.3f", lw, sy, d, r.peak);
    }
    for (int lp = 0; lp < LOOPS; ++lp) {
        patch_load(1, x, k);
        for (int o = 0; o < OPS; ++o) x[o * PER_OP + E_LOOP] = lp;
        Result r = play(x, k, 60, 2.0, 1.0);
        CHECK(r.rms_on > 0.003 && r.peak < 1.0, "loop mode %d: rms %.4f peak %.3f", lp, r.rms_on, r.peak);
        write_wav(dir + "/loop_" + std::to_string(lp) + ".wav", r.wav);
    }
    // 6. fixed frequency, extremes of every value
    patch_load(0, x, k);
    x[O_FIXED] = 1; x[O_COARSE] = 48; x[O_FINE] = 1000;
    { Result r = play(x, k, 60, 0.2, 0.1); CHECK(r.peak < 1.0, "fixed top peaks %.3f", r.peak); }
    patch_load(2, x, k);
    k[K_TIME] = -100; k[K_FM] = 100; x[G_TRANS] = 48; x[P_AMT] = 48; x[P_INIT] = 100;
    { Result r = play(x, k, 108, 0.2, 0.1); CHECK(r.peak < 1.0, "extremes up peak %.3f", r.peak); }
    k[K_TIME] = 100; x[G_TRANS] = -48; x[P_AMT] = -48;
    { Result r = play(x, k, 0, 0.2, 0.1); CHECK(r.peak < 1.0, "extremes down peak %.3f", r.peak); }

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
