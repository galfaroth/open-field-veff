# Writes veffeq_tables.h: python3 -I veff/veffeq/make_tables.py > veff/veffeq/veffeq_tables.h
import math
SR = 44100.0
G = 201                                   # the frequency axis: 20 Hz * 1000^(g/200), g 0..200 (20 Hz .. 20 kHz)
def freq(g): return 20.0 * 1000.0 ** (g / 200.0)
def q(v, bits): return max(-2**31, min(2**31 - 1, round(v * 2**bits)))
def arr(t, name, vals, per=8):
    out = [f"static const {t} {name}[{len(vals)}] = {{"]
    for i in range(0, len(vals), per): out.append("    " + ", ".join(str(v) for v in vals[i:i + per]) + ",")
    out.append("};"); return "\n".join(out)
def db(v): return (v - 50) * 0.24                  # a gain knob 0..100: -12 .. +12 dB, 0 dB at 50
QS = [0.4, 0.7, 1.0, 2.0, 4.0]

print("// Made by veff/veffeq/make_tables.py: do not edit by hand.")
print("// COS_G, SIN_G: cos and sin of w0 = 2 pi f / 44100 on the frequency axis g (Q30). FREQ_HZ: f rounded.")
print("// A_Q28, IA_Q28: 10^(dB/40) and its inverse; SA2_Q28: sqrt(2 A) (a shelf's 2 sqrt(A) alpha over sin). DB_X10: dB x 10.")
print("// HALF_INV_Q: 1/(2Q) of the peaks' five widths (Q30). PEAK_SH, SHELF_SH: the drawn response, dB over 12 dB, Q15.")
w = [2 * math.pi * freq(g) / SR for g in range(G)]
print(arr("int", "COS_G", [q(math.cos(x), 30) for x in w]))
print(arr("int", "SIN_G", [q(math.sin(x), 30) for x in w]))
print(arr("int", "FREQ_HZ", [round(freq(g)) for g in range(G)], 12))
print(arr("int", "A_Q28", [q(10 ** (db(v) / 40), 28) for v in range(101)]))
print(arr("int", "IA_Q28", [q(10 ** (-db(v) / 40), 28) for v in range(101)]))
print(arr("int", "SA2_Q28", [q(math.sqrt(2 * 10 ** (db(v) / 40)), 28) for v in range(101)]))
print(arr("short", "DB_X10", [round(db(v) * 10) for v in range(101)], 20))
print(arr("int", "HALF_INV_Q", [q(1 / (2 * x), 30) for x in QS]))
print(arr("short", "Q_X10", [round(x * 10) for x in QS]))

def peak_db(r, Q, A):                      # analog peak at w/w0 = r
    s = 1j * r
    return 20 * math.log10(abs((s * s + s * A / Q + 1) / (s * s + s / (A * Q) + 1)))
def lshelf_db(r, A):
    s = 1j * r; Q = 1 / math.sqrt(2)
    return 20 * math.log10(abs(A * (s * s + math.sqrt(A) / Q * s + A) / (A * s * s + math.sqrt(A) / Q * s + 1)))
A12 = 10 ** (12 / 40)
rows = []
for Q in QS: rows += [round(peak_db(1000 ** (d / 200), Q, A12) / 12 * 32767) for d in range(G)]
print(arr("short", "PEAK_SH", rows, 16).replace("PEAK_SH[%d]" % len(rows), "PEAK_SH[%d][%d]" % (len(QS), G)))
print(arr("short", "SHELF_SH", [round(lshelf_db(1000 ** (d / 200), A12) / 12 * 32767) for d in range(-200, 201)], 16))
