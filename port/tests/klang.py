"""Second opinion on sound.c: builds the expected wave straight from the original sample bytes (own arithmetic, no shared code)
and compares it with the raw files of 'soundtest <daten> raw <dir>'.  python klang.py <unpacked data> <dir>"""
import sys, math, struct, array
D, R = sys.argv[1], sys.argv[2]
CLOCK, OUT = 3546895.0, 48000
T = [("Game/GameChip.dat", 8, 330, 0), ("Game/GameChip.dat", 5, 428, 1), ("Game/GameFast.dat", 7, 550, 0), ("Game/ExtraSfx.dat", 19, 300, 1), ("Game/ExtraSfx.dat", 9, 412, 1), ("Game/GameChip.dat", 3, 683, 1)]
def sample(f, n):
    b = open(D + "/" + f, "rb").read(); o = struct.unpack(">I", b[(n - 1) * 4:n * 4])[0]
    h = b.index(b"VHDR", o); one, rep = struct.unpack(">II", b[h + 8:h + 16]); d = b.index(b"BODY", h)
    return array.array("b", b[d + 8:d + 8 + one + rep]), one & ~1, rep & ~1
def band(x, f, rate, n):                         # strength of one frequency
    w = 2 * math.pi * f / rate; c = 2 * math.cos(w); a = b = 0.0
    for i in range(n): a, b = x[i] * (.5 - .5 * math.cos(2 * math.pi * i / n)) + c * a - b, a
    return math.sqrt(max(0, a * a + b * b - c * a * b)) / n
worst = 0
for k, (f, n, per, side) in enumerate(T):
    raw = array.array("h", open(f"{R}/fx{k}.raw", "rb").read()); mine = raw[side::2]; other = raw[1 - side::2]
    s, one, rep = sample(f, n)
    rate = CLOCK / per
    # impulse responses: RC 4421 Hz, then two pole 3090.5 Hz Q .66, evaluated per sample step in closed form on a fine grid
    OS = 8; fs = OUT * OS; dt = 1 / fs; wc = 2 * math.pi * 4421; w0 = 2 * math.pi * 3090.5; q = .660225
    y1 = v = x = hp = 0.0; exp = []; N = int(min(1.0, (one + (rep * 3 if rep else 0)) / rate + .02) * OUT)
    kk = 1 - math.exp(-wc * dt); acc = 0
    for i in range(N * OS):
        p = int(i * dt * rate)
        u = s[p] if p < len(s) and (p < one or rep) else (s[one + (p - one) % rep] if rep else 0)
        y1 += (u - y1) * kk
        v += (w0 * w0 * (y1 - x) - w0 / q * v) * dt; x += v * dt      # semi-implicit integration, other method than the biquad
        hp += (x - hp) * 2 * math.pi * 5.2 * dt; acc += x - hp         # output capacitor of the Amiga: blocks direct current, 5.2 Hz
        if i % OS == OS - 1: exp.append(acc / OS); acc = 0
    g = 63 / 16384 * .8 * 32767                  # volume 63, one channel
    best = None                                  # find the delay of start wait + filter
    for lag in range(0, 60):
        m = min(N, len(mine) - lag, 6000); c = sum(mine[i + lag] * exp[i] for i in range(0, m, 3))
        if best is None or c > best[0]: best = (c, lag)
    lag = best[1]; m = min(N, len(mine) - lag)
    ee = sum(e * e for e in exp[:m]); me = sum(mine[i + lag] ** 2 for i in range(m)); c = sum(mine[i + lag] * exp[i] for i in range(m))
    corr = c / math.sqrt(ee * me); gain = c / ee / g
    worst = max(worst, 1 - corr, abs(gain - 1))
    print(f"{f.split('/')[1]:13} {n:2d}  Tonhoehe {per:3d}  Aehnlichkeit {corr:.4f}  Lautstaerke {gain:.3f}  Versatz {lag / 48:.2f} ms  andere Seite max {max(map(abs, other))}")
print("ok" if worst < .03 else "ABWEICHUNG")
