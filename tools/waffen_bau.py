"""waffen/roh/<id>_<variant>.jpg -> game sprites: cuts the green away, reduces to whole game pixels, only colours of the game palette, magenta = gloves.
python -I tools/waffen_bau.py <out.dat> <id>:<variant>[:key=value,...]  ...     also writes waffen/vorschau_<id>_<variant>.png
  mx my = muzzle in the source picture (scaled to a width of 1024; found by itself at the left end of the gun otherwise), wi = direction of the barrel on the screen,
  180 = level to the left, 157 = rises by 23 degrees (standard), g = size (1 = standard), grau=1: grey gloves (picture 25_f4)
file: 'HGW2', count.w, then per gun: id.w, wi.w, 2 x (w.w, h.w, muzzle x.w, muzzle y.w, w*h palette numbers, 32..35 glove from dark to light, 255 = clear), big (168 lines) first
Guns held in the middle (ox = muzzle right of the centre, vis, ax, ay) were dropped on 19.12.2026."""
import sys, subprocess, struct, zlib, math
PAL = [tuple(int(c, 16) * 17 for c in h) for h in "000 EDC A98 654 432 000 55C 251 371 F00 130 620 841 962 400 300 122 8BA 487 255 033 122 D70 052 072 B23 032 444 554 654 333 222".split()]
N = 1024; SCALE = 11.41                                             # source pixels per game pixel at 84 lines, the size of the first gun
def png(p, w, h, rgb):
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(p, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(b''.join(b'\0' + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h)))) + ch(b'IEND', b''))
def near(r, g, b):
    best = 1e9; k = 0; m = max(r, g, b); plain = m - min(r, g, b) < 14
    for i, (R, G, B) in enumerate(PAL):
        if (i == 9 and not (r > 150 and g < 70 and b < 70)) or (plain and i not in (0, 1, 2, 27, 30, 31)): continue       # signal red only for lights, grey stays grey
        q = (r + R) / 2; d = (2 + q / 256) * (r - R) ** 2 + 4 * (g - G) ** 2 + (2 + (255 - q) / 256) * (b - B) ** 2
        if d < best: best = d; k = i
    return k
def backdrop(raw, M):
    """What is green screen and what is green paint? The screen is pure bright green that reaches the edge of the picture or fills a real opening (trigger guard, handle); bright
    green with plain green all around it is a highlight on the gun. Returns two masks: the screen with a soft edge of 4 pixels, and the green that belongs to the gun."""
    pure = bytearray(N * M); green = bytearray(N * M)
    for p in range(N * M):
        r, g, b = raw[p * 3], raw[p * 3 + 1], raw[p * 3 + 2]
        if g > 80 and g > 1.45 * max(r, b): green[p] = 1
        if g > 185 and r < 110 and b < 110: pure[p] = 1
    back = bytearray(N * M); seen = bytearray(N * M)
    for p0 in range(N * M):
        if not pure[p0] or seen[p0]: continue
        area = [p0]; seen[p0] = 1; edge = False
        for p in area:
            x, y = p % N, p // N
            if x in (0, N - 1) or y in (0, M - 1): edge = True
            for q in ((p - 1) if x else -1, (p + 1) if x < N - 1 else -1, p - N, p + N):
                if 0 <= q < N * M and pure[q] and not seen[q]: seen[q] = 1; area.append(q)
        if not edge:                                                # look at the pixels 5 and 6 further out
            mine = set(area); ring = set()
            for p in area:
                x, y = p % N, p // N
                for dx, dy in ((-6, 0), (6, 0), (0, -6), (0, 6), (-5, 0), (5, 0), (0, -5), (0, 5), (-4, -4), (4, 4), (-4, 4), (4, -4)):
                    if 0 <= x + dx < N and 0 <= y + dy < M: ring.add((y + dy) * N + x + dx)
            ring -= mine
            if ring and sum(green[q] and not pure[q] for q in ring) * 2 > len(ring): continue       # a highlight
        for p in area: back[p] = 1
    for axis in (1, N):                                             # widen by 4 pixels, first across, then down
        src = bytes(back)
        for p in range(N * M):
            if src[p]:
                for k in range(-4, 5):
                    q = p + k * axis
                    if 0 <= q < N * M and (axis == N or q // N == p // N): back[q] = 1
    return back, bytes(1 if green[p] and not back[p] else 0 for p in range(N * M))
def build(i, var, o):
    f = f"waffen/roh/{i:02d}_{var}.jpg"; w, h = map(int, subprocess.run(["ffprobe", "-v", "error", "-show_entries", "stream=width,height", "-of", "csv=p=0", f], stdout=subprocess.PIPE, check=True, text=True).stdout.strip().split(',')[:2]); M = round(N * h / w)
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", f, "-vf", f"scale={N}:{M}", "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE, check=True).stdout
    back, paint = backdrop(raw, M)
    kind = bytearray(N * M)                                         # 0 clear, 1 gun, 2 glove
    for p in range(N * M):
        r, g, b = raw[p * 3], raw[p * 3 + 1], raw[p * 3 + 2]
        if not paint[p] and g > 80 and g > 1.45 * max(r, b): continue
        kind[p] = 2 if 'grau' not in o and min(r, b) > 1.45 * g + 8 and abs(r - b) < .5 * max(r, b) else 1
    rows = [N - kind[y * N:(y + 1) * N].count(0) for y in range(M)]; y0 = next(y for y in range(M) if rows[y] > 6)
    cols = [any(kind[y * N + x] for y in range(y0, M, 3)) for x in range(N)]; x0 = cols.index(True); x1 = N - cols[::-1].index(True)
    if 'mx' in o: MX, MY = int(o['mx']), int(o['my'])
    else:
        gx = next(x for x in range(N) if sum(kind[y * N + x] == 1 for y in range(M)) > 7); ys = [y for y in range(M) for x in range(gx + 2, gx + 14) if kind[y * N + x] == 1]; MX, MY = gx + 4, sum(ys) // len(ys)
    out = []
    for f2 in (2, 1):
        c = SCALE / f2 / float(o.get('g', 1)); L = round((M - y0) / c); l = int((MX - x0) / c + .999); W = l + int((x1 - MX) / c + .999); left = MX - l * c; px = bytearray(); tone = []
        for j in range(L):
            for k in range(W):
                xa, xb, ya, yb = int(math.floor(left + k * c)), int(math.floor(left + (k + 1) * c)), int(y0 + j * c), min(M, int(y0 + (j + 1) * c)); n = 0; s = [0, 0, 0]; a = 0; t = 0; q = 0
                for y in range(ya, yb, 2 if f2 == 1 else 1):
                    for x in range(xa, xb, 2 if f2 == 1 else 1):
                        n += 1
                        if not 0 <= x < N or not kind[y * N + x]: continue
                        p = (y * N + x) * 3
                        if kind[y * N + x] == 2: q += 1; t += (raw[p] + raw[p + 2]) / 2
                        else: a += 1; m = max(raw[p], raw[p + 2]); g = raw[p + 1] if paint[y * N + x] or (not back[y * N + x] and raw[p + 1] > 1.2 * m + 4) else min(raw[p + 1], m); s[0] += raw[p]; s[1] += g; s[2] += raw[p + 2]
                if not n or (a + q) * 2 < n: px.append(255); tone.append(0)
                elif q > a: v = t / q; tone.append(v); px.append(0 if v < 48 else 32 if v < 112 else 33 if v < 160 else 34 if v < 214 else 35)
                else: tone.append(sum(s) / (3 * a)); px.append(near(*(v / a for v in s)))
        if 'grau' in o:                                             # large grey areas are the gloves
            if f2 == 2:
                seen = set(); dark = [p for p in range(W * L) if px[p] in (27, 30, 31)]
                for p0 in dark:
                    if p0 in seen: continue
                    area = [p0]; seen.add(p0)
                    for p in area:
                        for q in (p - 1, p + 1, p - W, p + W):
                            if 0 <= q < W * L and abs(q % W - p % W) < 2 and q not in seen and px[q] in (27, 30, 31): seen.add(q); area.append(q)
                    if len(area) > 60:
                        for p in area: px[p] = 32 if tone[p] < 46 else 33 if tone[p] < 66 else 34 if tone[p] < 92 else 35
            else:
                BW, BL, bl, _, bpx = out[0]
                keep = [p for p in range(W * L) if px[p] in (27, 30, 31) and sum(32 <= bpx[(p // W * 2 + b) * BW + (p % W - l) * 2 + bl + a] < 36 for a in (0, 1) for b in (0, 1) if 0 <= (p % W - l) * 2 + bl + a < BW and p // W * 2 + b < BL) >= 2]
                for p in keep: px[p] = 32 if tone[p] < 46 else 33 if tone[p] < 66 else 34 if tone[p] < 92 else 35
        out.append((W, L, l, round((MY - y0) / c), bytes(px)))
    W, L, mx, my, px = out[0]; K = 5; rgb = bytearray()
    for y in range(L * K):
        for x in range(W * K): v = px[(y // K) * W + x // K]; rgb += bytes((255, 255, 0) if (abs(x // K - mx) + abs(y // K - my)) == 2 else (70, 90, 110) if v == 255 else PAL[v] if v < 32 else (v * 60 - 1880, 40, v * 60 - 1880))
    png(f"waffen/vorschau_{i:02d}.png", W * K, L * K, bytes(rgb)); print(i, var, 'Muendung', MX, MY, 'rechts bis', x1, [p[:4] for p in out], flush=True)
    return out
if __name__ == "__main__":
    res = []
    for a in sys.argv[2:]:
        q = a.split(':'); o = dict(x.split('=') for x in q[2].split(',')) if len(q) > 2 and q[2] else {}
        res.append((int(q[0]), int(o.get('wi', 157)), build(int(q[0]), q[1], o)))
    with open(sys.argv[1], 'wb') as f:
        f.write(b'HGW2' + struct.pack('>H', len(res)))
        for i, wi, o in res:
            f.write(struct.pack('>Hh', i, wi))
            for W, L, mx, my, px in o: f.write(struct.pack('>4H', W, L, mx, my) + px)
