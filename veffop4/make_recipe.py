# Writes veffop4's recipe.json and its sounds (one JSON a patch) from the patches' knobs.
#   python3 -I veffop4/make_recipe.py
# The knobs and the longest release of each patch are read from patches.h through a small host program (built here).
import json, math, os, subprocess, tempfile

here = os.path.dirname(os.path.abspath(__file__))
PARAMS = [("algo", 0, 10), ("fm", 0, 100), ("cutoff", 0, 127), ("res", 0, 100),
          ("time", -100, 100), ("tone", 0, 100), ("volume", 0, 100), ("patch", 0, 11)]

src = r'''
#define OP1F_HOST 1
#include <cstdio>
#include "patches.h"
using namespace fm4;
int main() { int x[EXTRAS], k[KNOBS];
  for (int p = 0; p < (int)PATCH_COUNT; ++p) { patch_load(p, x, k); int rel = 0;
    for (int o = 0; o < OPS; ++o) if (x[o * PER_OP + O_LEVEL] && x[o * PER_OP + E_REL] > rel) rel = x[o * PER_OP + E_REL];
    std::printf("%s", PATCHES[p].name); for (int i = 0; i < KNOBS; ++i) std::printf("|%d", k[i]); std::printf("|%d\n", rel); } }
'''
with tempfile.TemporaryDirectory() as d:
    open(os.path.join(d, "dump.cpp"), "w").write(src)
    subprocess.check_call(["c++", "-std=c++20", "-w", "-I", here, os.path.join(d, "dump.cpp"), "-o", os.path.join(d, "dump")])
    rows = subprocess.check_output([os.path.join(d, "dump")]).decode().strip().split("\n")

def unit_release(rel_index):
    ms = 0.5 * 60000 ** (rel_index / 127.0) * 1.3 + 30
    pts = [(24000, 64), (3600, 4096), (1400, 8192), (600, 12288), (200, 15040), (30, 16320)]
    if ms >= pts[0][0]: return 64
    for (m0, v0), (m1, v1) in zip(pts, pts[1:]):
        if m1 <= ms <= m0:
            t = (math.log(m0) - math.log(ms)) / (math.log(m0) - math.log(m1))
            return int(v0 + (v1 - v0) * t)
    return 16320

sounds = []
for row in rows:
    f = row.split("|"); name = f[0]; knobs = [int(v) for v in f[1:9]]; rel = int(f[9])
    words = [int(round((v - lo) * 32767 / (hi - lo))) for v, (_, lo, hi) in zip(knobs, PARAMS)]
    file = name.lower().replace(" ", "_")
    snd = {"op1f_engine": "veffop-4", "adsr": [64, 16320, 32767, unit_release(rel), 4000, 4800, 18432, 22000],
           "fx_active": False, "fx_params": [12000, 9000, 16000, 14000, 0, 0, 0, 0], "fx_type": "spring", "knobs": words,
           "lfo_active": False, "lfo_params": [9280, 32606, 1296, 9200, 0, 0, 0, 0], "lfo_type": "value",
           "name": name.lower(), "octave": 0, "synth_version": 3, "type": "dsynth"}
    open(os.path.join(here, file + ".json"), "w").write(json.dumps(snd))
    sounds.append({"name": name.lower(), "file": file + ".json"})

init = [int(v) for v in rows[1].split("|")[1:9]]   # the engine's starts: the E PIANO patch
recipe = {
    "about": "veffop-4: a four-operator FM synth engine after Ableton's Operator, in the unit's engine list (shift and T1 on a synth sound). Four oscillators (sine, 4- and 8-bit sine, additive saws and squares of 3 to 64 harmonics, digital saw, square and triangle, triangle, looped and white noise; coarse and fine ratio or a fixed frequency; level, feedback, velocity, key), each with its own envelope (attack, decay, sustain, release, initial, peak, loop none, loop, beat, sync, trigger; phase). Eleven algorithms. A filter (low, high, band, notch; 12 or 24 dB) with drive, its own envelope, key, velocity and LFO. An LFO (sine, square, triangle, saws, sample and hold, noise; free or tempo synced) to pitch, the filter and the oscillators' levels. A pitch envelope, transpose, fine. One page in thirteen sections, T1 steps through them: on MAIN the knobs are the unit's eight values (algorithm, FM, cutoff, resonance; with shift: time, tone, volume, patch), on the others the pack's 96. Twelve patches. Pink Veff page. Changes no place of the firmware; needs the base.",
    "name": "veffop4", "version": 1, "interface": 1, "build": "veff_veffop4",
    "sources": ["veff/veffop4/veffop4.cpp", "veff/veffop4/veffop4_card.s"],
    "works_with": [], "serves": [], "exports": [], "pictures": [],
    "card": {
        "level": 10, "frame": "veffop4_frame", "pick": None, "pictures": False, "input": "veffop4_input",
        "folders": [{}],
        "asks": [
            {"kind": "engine", "name": "veffop-4", "stereo": False, "cycles": 40000, "voice_bytes": 0, "voice_align": 4,
             "render": "veffop4_render", "reset": None, "shown": "veffop4_shown",
             "params": [{"name": n, "low": lo, "high": hi, "start": init[i]} for i, (n, lo, hi) in enumerate(PARAMS)],
             "sounds": sounds},
            {"kind": "keeps", "name": "veffop4", "changed": "veffop4_changed",
             "keys": [{"name": "veffop4", "files": ["synth"]}]},
        ],
    },
    "marks": [], "named": True, "sum": True, "path": None,
}
open(os.path.join(here, "recipe.json"), "w").write(json.dumps(recipe, indent=2) + "\n")
print(len(sounds), "sounds")
