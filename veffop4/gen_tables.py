# Writes operator_tables.h: every table veffop4's DSP reads (the unit has no float, no division).
#   python3 -I veffop4/gen_tables.py
import math, os

RATE = 88200.0
SUB = 32                      # frames between two control steps
out = []

def arr(ctype, name, vals, per=12):
    out.append(f"static const {ctype} {name}[{len(vals)}] = {{")
    for i in range(0, len(vals), per):
        out.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
    out.append("};")

Q31 = 2147483647

# ---- waves: 512 points + a guard, 16-bit. Operator's additive waves (n harmonics), a looped noise.
N = 512
def norm(v):
    m = max(abs(x) for x in v) or 1.0
    return [int(round(x / m * 32767)) for x in v]
waves, names = [], []
def add(name, f):
    v = [f(i / N) for i in range(N)]
    v = norm(v); v.append(v[0]); waves.append(v); names.append(name)
add("SIN", lambda t: math.sin(2 * math.pi * t))
for h in (3, 4, 6, 8, 16, 32, 64):
    add(f"SAW{h}", lambda t, h=h: sum(math.sin(2 * math.pi * k * t) / k for k in range(1, h + 1)))
for h in (3, 4, 6, 8, 16, 32, 64):
    add(f"SQR{h}", lambda t, h=h: sum(math.sin(2 * math.pi * k * t) / k for k in range(1, 2 * h, 2)))
add("TRI", lambda t: sum(((-1) ** ((k - 1) // 2)) * math.sin(2 * math.pi * k * t) / (k * k) for k in range(1, 32, 2)))
seed = 12345
def rnd():
    global seed
    seed = (seed * 1103515245 + 12345) & 0x7fffffff
    return seed / 0x3fffffff - 1.0
noise = [rnd() for _ in range(N)]
add("NOISEL", lambda t: noise[int(t * N) % N])
out.append(f"enum {{ TABLE_WAVES = {len(waves)}, TABLE_POINTS = {N} }};")
out.append(f"static const short WAVE[{len(waves)}][{N + 1}] = {{")
for v in waves:
    out.append("  {" + ",".join(str(x) for x in v) + "},")
out.append("};")

# ---- level: 0..100 -> Q31, -inf then -60 dB .. 0 dB (Operator's oscillator level)
arr("int", "LEVEL", [0] + [int(Q31 * 10 ** ((v - 100) * 0.6 / 20)) for v in range(1, 101)])

# ---- envelope times: index 0..127 -> ms, 0.5 ms .. 30 s, exponential. Two tables a step of SUB frames:
#   LIN: what a linear segment over the whole range moves a step (Q31); EXPC: a one-pole's coefficient so that the
#   level comes within -60 dB of its target in the time (Q31)
def ms_of(i): return 0.5 * (60000.0 ** (i / 127.0))
arr("unsigned", "ENV_LIN", [min(Q31, int(Q31 * SUB / (ms_of(i) * RATE / 1000))) for i in range(128)])
arr("int", "ENV_EXP", [min(Q31, int(Q31 * (1 - math.exp(-SUB * 6.9 / (ms_of(i) * RATE / 1000))))) for i in range(128)])
arr("unsigned", "ENV_MS10", [int(ms_of(i) * 10) for i in range(128)])   # tenths of a ms, for the page

# ---- filter: cutoff by semitone 0..135 from 16.35 Hz (C0): Chamberlin's f = 2 sin(pi fc / fs), Q30, held below 1.15
arr("int", "CUT_F", [int((1 << 30) * min(1.15, 2 * math.sin(math.pi * min(16.35 * 2 ** (s / 12.0), 20000.0) / RATE))) for s in range(136)])
arr("unsigned", "CUT_HZ", [int(round(16.35 * 2 ** (s / 12.0))) for s in range(136)])
# resonance 0..100 -> damping q (2 .. 0.06), Q30
arr("int", "RES_Q", [int((1 << 30) * (1.99 * (1 - (r / 100.0) ** 0.6 * 0.97))) for r in range(101)])
# tone 0..100 -> a one-pole lowpass coefficient (100: open), Q31
arr("int", "TONE_C", [int(Q31 * min(1.0, 1 - math.exp(-2 * math.pi * (400 * 2 ** (t / 100 * 5.6)) / RATE))) if t < 100 else Q31 for t in range(101)])

# ---- pitch: 2^(s/12) for s = -48..48 semitones, Q16
arr("unsigned", "SEMI_Q16", [int(round(65536 * 2 ** ((s - 48) / 12.0))) for s in range(97)])

# ---- LFO rate 0..127 -> phase step a control step (SUB frames), 0.02 Hz .. 40 Hz; and the shown Hz x100
def hz_of(i): return 0.02 * (2000.0 ** (i / 127.0))
arr("unsigned", "LFO_INC", [int(hz_of(i) * 4294967296.0 * SUB / RATE) for i in range(128)])
arr("unsigned", "LFO_HZ100", [int(round(hz_of(i) * 100)) for i in range(128)])

# ---- fixed oscillator frequencies: 0..48 -> 1 Hz .. 16 kHz (Operator's fixed mode), the phase step a frame
def fix_hz(i): return 2 ** (i * 14.0 / 48.0)
arr("unsigned", "FIX_INC", [int(fix_hz(i) * 4294967296.0 / RATE) for i in range(49)])
arr("unsigned", "FIX_HZ", [int(round(fix_hz(i))) for i in range(49)])

# ---- log2(1 + i/64), Q16, for the note from a phase step
arr("unsigned", "LOG2_64", [int(round(65536 * math.log2(1 + i / 64.0))) for i in range(65)])

here = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(here, "operator_tables.h"), "w") as f:
    f.write("// Written by gen_tables.py: do not edit.\n#pragma once\nnamespace fm4 {\n")
    f.write("\n".join(out))
    f.write("\n}  // namespace fm4\n")
print("waves:", " ".join(names))
