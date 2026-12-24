"""One sheet per map of the builder: plans of all levels in use with everything that matters, and eight views from the game.
   py -3 tools/kartenbogen.py <out.png> <CODE> [CODE ...]        several codes: out-<CODE>.png each
Views: the arrival, the landmark (or the largest hall), five places with a wide view spread evenly over the way of the solver, the exit. The numbers are on the plans, too.
HG_EXE=<program>    game to take the pictures with (default: build-win/ort-<place>-spiel.exe, which tests/ort.sh builds, else the newest *-dev.exe)
HG_PRUEF=<folder>   where gentest and loeser of the same kit are (default: build-win/ort-<place>, else build-win)
Needs Pillow; without it the script starts itself again with HG_PYTHON or the Python of the hermes venv. No window, no sound."""
import glob, math, os, re, struct, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError:
    other = os.environ.get('HG_PYTHON') or os.path.expanduser('~/AppData/Local/hermes/hermes-agent/venv/Scripts/python.exe')
    if os.environ.get('BOGEN_AGAIN') or not os.path.exists(other): sys.exit('Pillow fehlt: HG_PYTHON=<python mit Pillow> setzen')
    sys.exit(subprocess.run([other, '-I', '-X', 'utf8', os.path.abspath(__file__)] + sys.argv[1:], env=dict(os.environ, BOGEN_AGAIN='1')).returncode)
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'); B = os.path.abspath(R + '/port/build-win'); DATA = os.path.abspath(os.environ.get('DATEN') or R + '/bin/hd')
PLACES = ['Rangerposten', 'Insel', 'Burg', 'Tempel', 'Schlucht', 'Bunker', 'Reaktor', 'Festung', 'Tiefbau', 'Brut', 'Schiff', 'Gruft', 'Hafen', 'Hangar', 'Fracht']
ABC = '23456789ABCDEFGHJKMNPQRSTUVWXYZ'; N = 529; DX, DY = (0, 1, 0, -1), (-1, 0, 1, 0)
ENV = dict(os.environ, SDL_AUDIODRIVER='dummy'); FLAGS = getattr(subprocess, 'CREATE_NO_WINDOW', 0)
idx = lambda x, y, z: z * N + y * 23 + x
pos = lambda i: (i % N % 23, i % N // 23, i // N)

def run(args, **k):
    return subprocess.run(args, cwd=B, env=dict(ENV, **k), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=FLAGS, timeout=60).stdout.decode('utf-8', 'replace')
def font(size, bold=False):
    for f in (('arialbd.ttf', 'DejaVuSans-Bold.ttf') if bold else ('arial.ttf', 'DejaVuSans.ttf')):
        try: return ImageFont.truetype(f, size)
        except OSError: pass
    return ImageFont.load_default()

class Map:
    def __init__(self, path, reach, trace):
        d = open(path, 'rb').read(); self.c, self.c2, self.c3 = [struct.unpack('>10580I', d[o:o + 42320]) for o in (28478, 71718, 114958)]
        h = d[542:]; self.start = [tuple(h[128 + k * 3:131 + k * 3]) for k in range(4)]; self.reach = reach; self.trace = trace; c = self.c
        self.exits = [i for i in range(10580) if self.blk(i) == 3]
        self.sw, self.door, self.lift, self.mark = {}, {}, {}, {}                    # mark: cell -> list of (text, colour) for things that belong together
        for k in range(32):
            p = struct.unpack('>H', h[9616 + k * 12:9618 + k * 12])[0]
            if p: self.door[p // 4] = (k, h[9619 + k * 12] == 3, h[9626 + k * 12], h[9627 + k * 12] == 255)
            p = struct.unpack('>H', h[9294 + k * 10:9296 + k * 10])[0]
            if p: l = h[9294 + k * 10:9304 + k * 10]; x, y, z = pos(p // 4); self.lift[k] = (x, y, z + l[3] - l[2], z + l[4] - l[2])
        by = {}
        for i in range(10580):
            if self.blk(i) == 0 and c[i] & 8 and c[i] >> 19 & 3: by.setdefault(c[i] >> 23 & 31, []).append((i, 'K'))
            elif i >= N and c[i] & 0x601 == 0x201: by.setdefault(c[i - N] >> 23 & 31, []).append((i, 'P'))
        num = 0
        for k in sorted(by):
            r = h[8398 + k * 28:8426 + k * 28]
            if not r[0]: continue
            goal = []; lifts = []; wakes = False
            for o in (0, 1):
                a, v = r[1 + o], int.from_bytes(r[4 + o * 4:8 + o * 4], 'big')
                if 1 <= a <= 6 and 0 <= (v - 27936) // 4 < 10580: goal.append((v - 27936) // 4)
                elif a == 7: wakes = True
                elif 14 <= a <= 18: q = struct.unpack('>H', h[v:v + 2])[0]; goal.append(q // 4)
                elif 9 <= a <= 12 and (v - 9294) // 10 in self.lift: lifts.append((v - 9294) // 10)
            if goal:
                num += 1
                for i, _ in by[k]: self.mark.setdefault(i, []).append((str(num), (255, 120, 255)))
                for g in set(goal): self.mark.setdefault(g, []).append((str(num), (255, 60, 200)))
            elif wakes:
                for i, _ in by[k]: self.mark.setdefault(i, []).append(('!', (255, 120, 90)))
            elif lifts:
                for i, _ in by[k]: self.mark.setdefault(i, []).append(('L%d' % (lifts[0] + 1), (120, 230, 255)))
        self.nlock = num
        for i, (k, locked, key, remote) in self.door.items():
            if locked: self.mark.setdefault(i, []).append((self.keyname(key), (255, 230, 60)))
        for i in range(10580):
            if self.aux(i) in range(2, 7) and self.iskey(c_ := self.c3[i] & 255): self.mark.setdefault(i, []).append((self.keyname(c_), (255, 230, 60)))
        self.shaft = {(x, y, z) for x, y, lo, hi in self.lift.values() for z in range(lo, hi + 1)}
    def blk(self, i): v = self.c[i]; return v >> 11 & 63 if v & 2 else -1
    def aux(self, i): v = self.c[i]; return v >> 28 & 15 if v & 32 else -1
    @staticmethod
    def iskey(k): return k == 29 or 67 <= k <= 76
    @staticmethod
    def keyname(k): return 'S%d' % (k - 70) if k > 70 else 'S?'
    def rim(self, i): v = self.c[i]; return v & 66 == 64
    def solid(self, x, y, z):                                                       # stops the eye (force fields do not)
        if not (0 <= x < 23 and 0 <= y < 23 and 0 <= z < 20): return True
        i = idx(x, y, z); b = self.blk(i); return self.rim(i) or b in (0, 1, 3) or b >= 16
    def top(self, x, y):                                                            # height of what stands in this column, up to the open sky
        z = 19
        while z > 0 and not (self.c[idx(x, y, z)] & 3) and not self.rim(idx(x, y, z)): z -= 1
        return z
    def screen(self, x, y, z, w, far=2.6):                                          # a tree or a pillar right before the eyes
        return any(self.blk(idx(int(x + .5 + math.sin(w + o) * q), int(y + .5 - math.cos(w + o) * q), z)) in (4, 7) for o in (-.35, -.17, 0, .17, .35) for q in (.8, 1.4, 2.0, far) if 0 <= int(x + .5 + math.sin(w + o) * q) < 23 and 0 <= int(y + .5 - math.cos(w + o) * q) < 23)
    def ray(self, x, y, z, w, far=14.0):
        s, t = math.sin(w), -math.cos(w); d = .3
        while d < far:
            u, v = int(x + .5 + s * d), int(y + .5 + t * d)
            if self.solid(u, v, z): return d, (u, v)
            d += .25
        return far, None
    def rank(self, cell, deg):                                                      # how much there is to see from here
        x, y, z = pos(cell); w0 = math.radians(deg); s = 0.0; seen = set(); air = 0
        for k in range(-6, 7):
            w = w0 + math.radians(k * 6); d, hit = self.ray(x, y, z, w); s += min(d, 12) * (1.25 if abs(k) < 3 else 1); q = 1.0
            while q < min(d, 10):
                u, v = int(x + .5 + math.sin(w) * q), int(y + .5 - math.cos(w) * q); i = idx(u, v, z); q += .5
                if i in seen: continue
                seen.add(i); a, b = self.aux(i), self.blk(i)
                if 0 <= a <= 7 or a == 13: s += 1.2
                if 8 <= a <= 11 or b in (4, 7): s += 2.0
                if self.c[i] & 4: s += .5
                if not self.c[i] & 1 and z and not self.solid(u, v, z - 1): air += 1; s += .5 if not self.c[i - N] & 4 else .9
        near, _ = self.ray(x, y, z, w0); s -= 14 if near < 2.5 else 0; s -= 12 if self.screen(x, y, z, w0) else 0
        up = z
        while up < 19 and not self.c[idx(x, y, up + 1)] & 3: up += 1
        return s + min(up - z, 5) * 1.5, air, seen
    def free(self):                                                                 # per column: height of what stands free, not grown together with the edge of the map
        t = [[self.top(x, y) for x in range(23)] for y in range(23)]; out = [[0] * 23 for _ in range(23)]
        for z in range(19, 0, -1):
            left = {(x, y) for y in range(23) for x in range(23) if t[y][x] >= z and not self.rim(idx(x, y, z))}
            while left:
                q = [left.pop()]; part = []
                while q:
                    x, y = q.pop(); part.append((x, y))
                    for e in range(4):
                        n = (x + DX[e], y + DY[e])
                        if n in left: left.discard(n); q.append(n)
                if len(part) > 1 and all(1 < x < 21 and 1 < y < 21 for x, y in part):
                    for x, y in part: out[y][x] = t[y][x] - z + 1
        return out

def pitch(air): return -14 if air > 14 else -8 if air > 4 else -3

def views(m):
    """[(title, cell or None for the arrival, angle, pitch)]"""
    way = [i for i in m.trace if m.reach[i] and pos(i) not in m.shaft and m.aux(i) not in range(8, 12) and not m.c[i] & 4 and m.blk(i) < 0] or [idx(*m.start[0])]
    out = [('Ankunft', None, 0, 0)]; shown = set()
    stand = [i for i in range(10580) if m.reach[i] and m.blk(i) < 0 and pos(i) not in m.shaft and m.aux(i) not in range(8, 12) and not m.c[i] & 4]
    # the landmark: what rises free and high above people in the open; if nothing does, the largest hall
    openair = [i for i in stand if m.top(i % N % 23, i % N // 23) <= i // N and not (m.c[i] & 1 == 0 and m.blk(i - N) < 0)]; best = None
    ground = min((z for z in range(20) if sum(i // N == z for i in openair) >= 15), default=None)
    if ground is not None:
        free = m.free()
        for i in openair:
            x, y, z = pos(i)
            if z != ground: continue
            for deg in range(0, 360, 15):
                if m.screen(x, y, z, math.radians(deg)): continue
                s = 0.0; hs = []; ds = []; near = 9
                for k in range(-6, 7):
                    d, hit = m.ray(x, y, z, math.radians(deg + k * 6), 16); near = min(near, d)
                    if not hit: continue
                    h = min(free[hit[1]][hit[0]], m.top(*hit) - z + 1)
                    # behind the first step there may be a higher one
                    for q in range(1, 9):
                        u, v = int(x + .5 + math.sin(math.radians(deg + k * 6)) * (d + q)), int(y + .5 - math.cos(math.radians(deg + k * 6)) * (d + q))
                        if 0 < u < 22 and 0 < v < 22 and free[v][u]: h = max(h, min(m.top(u, v) - z + 1, 9))
                    if h < 2: continue
                    hs.append(h); ds.append(d); s += min(h, 8) * (1.5 if abs(k) < 2 else 1) * (1 if h * .9 <= d <= h * 2.5 else .3 if d < h * .5 else .6)
                s *= .5 if near < 1.8 else 1
                if hs and (best is None or s > best[0]): best = (s, i, deg, min(16, math.degrees(math.atan2(max(hs) * .45 - 1, sum(ds) / len(ds)))), 'Wahrzeichen')
    if best is None or best[0] < 14:
        best = None
        for i in stand:
            for deg in range(0, 360, 45):
                s, air, _ = m.rank(i, deg)
                if best is None or s > best[0]: best = (s, i, deg, pitch(air), 'Größter Raum')
    out.append((best[4], best[1], best[2], round(best[3]))); shown |= m.rank(best[1], best[2])[2]
    # five parts of the way, in each the widest view with something new in it; a side room belongs to the place of the way next to it
    n = len(way); owner = {}; when = {}; q = []
    for k, i in enumerate(way): when.setdefault(i, []).append(k)
    for i in when: owner[i] = i; q.append(i)
    for i in q:
        for e in range(4):
            j = i + DX[e] + 23 * DY[e]
            if j not in owner and m.reach[j] and j // N == i // N and m.blk(j) in (-1, 20, 21) and m.aux(j) not in range(8, 12) and not m.c[j] & 4: owner[j] = owner[i]; q.append(j)
    ranked = {i: [(deg, *m.rank(i, deg)) for deg in range(0, 360, 45)] for i in owner if m.blk(i) < 0 and pos(i) not in m.shaft}
    for k in range(5):
        lo = int(n * (.06 + k * .176)); hi = max(int(n * (.06 + (k + 1) * .176)), lo + 1); best = None
        for i, l in ranked.items():
            t = [a for a in when[owner[i]] if lo <= a < hi]
            if not t: continue
            for deg, s, air, seen in l:
                s *= .1 + .9 * len(seen - shown) / max(len(seen), 1)
                if best is None or s > best[0]: best = (s, i, deg, air, seen, t[0], i in when)
        if best: out.append(('%s %d %%' % ('Weg' if best[6] else 'Neben dem Weg', round(100 * best[5] / max(n - 1, 1))), best[1], best[2], pitch(best[3]))); shown |= best[4]
    # the exit, from as far away as it can be seen; behind a closed door from right in front of it
    best = None
    for e in m.exits:
        ex, ey, ez = pos(e)
        for i in stand:
            x, y, z = pos(i)
            if z != ez or not 1 <= math.hypot(ex - x, ey - y) <= 8: continue
            w = math.atan2(ex - x, -(ey - y)); d, hit = m.ray(x, y, z, w)
            if hit != (ex, ey): continue
            q = math.hypot(ex - x, ey - y); s = q if q <= 6 else 12 - q; s -= abs(math.sin(2 * w)) * 2
            if best is None or s > best[0]: best = (s, i, math.degrees(w) % 360)
    if best is None or best[0] < 2.6:                                                # shut in: what stands before it, from as far away as possible
        gate = None
        for e in m.exits:
            ex, ey, ez = pos(e)
            for i in stand:
                x, y, z = pos(i); q = math.hypot(ex - x, ey - y)
                if z != ez or not 2 <= q <= 8: continue
                w = math.atan2(ex - x, -(ey - y)); d, hit = m.ray(x, y, z, w)
                if not hit or math.hypot(hit[0] - ex, hit[1] - ey) > 3.1 or (hit != (ex, ey) and not (idx(*hit, z) in m.mark or q - d <= 2.2)): continue
                s = (q if q <= 6 else 12 - q) - abs(math.sin(2 * w)) * 3 - (3 if d < 2 else 0) + (2 if idx(*hit, z) in m.mark else 0)
                if gate is None or s > gate[0]: gate = (s, i, math.degrees(w) % 360)
        if gate: out.append(('Ausgang, noch verschlossen', gate[1], round(gate[2]), -2)); return out
    out.append(('Ausgang', best[1], round(best[2]), -2) if best else ('Ausgang nicht zu sehen', way[-1], 0, 0))
    return out

GROUND, FLOOR, FAR, WALL, NOTHING = (104, 128, 84), (150, 152, 158), (74, 74, 80), (46, 38, 34), (16, 15, 20)
def plan(m, z, F, shots):
    im = Image.new('RGB', (23 * F, 23 * F), NOTHING); d = ImageDraw.Draw(im); small, mid = font(max(9, F * 6 // 10), True), font(max(10, F * 8 // 10), True)
    for a in range(N):
        i = z * N + a; x, y = a % 23, a // 23; v = m.c[i]; b, u = m.blk(i), m.aux(i); X, Y = x * F, y * F; box = (X, Y, X + F - 1, Y + F - 1); r = m.reach[i]
        sky = m.top(x, y) <= z; col = NOTHING
        if b == 0: col = WALL if any(0 <= x + e < 23 and 0 <= y + f < 23 and not (m.blk(idx(x + e, y + f, z)) == 0 or m.rim(idx(x + e, y + f, z))) for e in (-1, 0, 1) for f in (-1, 0, 1)) else (30, 26, 26)
        elif v & 4: col = (52, 132, 206) if v & 1 or not z or m.c[i - N] & 4 == 0 else (28, 84, 158)
        elif v & 1 or r: col = (GROUND if sky else FLOOR) if r else FAR
        elif m.rim(i): col = NOTHING
        elif z and m.blk(i - N) >= 0: col = (88, 84, 78)                              # top of a wall
        else: col = (26, 28, 48)                                                      # air
        d.rectangle(box, fill=col)
        if b == 1:
            d.rectangle((X + 1, Y + 1, X + F - 2, Y + F - 2), fill=(176, 130, 66), outline=(90, 60, 26))
            if v & 256: d.line((X + 2, Y + 2, X + F - 3, Y + F - 3), fill=(70, 40, 10), width=2); d.line((X + F - 3, Y + 2, X + 2, Y + F - 3), fill=(70, 40, 10), width=2)
        elif b == 4: d.ellipse((X + 2, Y + 2, X + F - 3, Y + F - 3), fill=(38, 104, 46))
        elif b == 7: d.ellipse((X + 3, Y + 3, X + F - 4, Y + F - 4), fill=(66, 66, 74), outline=(20, 20, 20))
        elif b in (2, 5): d.rectangle(box, fill=(120, 40, 190) if b == 5 else (60, 190, 90))
        elif b == 6: d.rectangle(box, fill=(150, 40, 200)); d.text((X + F // 2, Y + F // 2), 'T', font=mid, fill='white', anchor='mm')
        elif b == 3: d.rectangle(box, fill=(255, 30, 30)); d.text((X + F // 2, Y + F // 2), 'A', font=mid, fill='white', anchor='mm')
        elif b in (20, 21):
            k = m.door.get(i); d.rectangle(box, fill=(196, 60, 30) if k and k[1] else (190, 40, 150) if k and k[3] else (160, 100, 46))
            if not (k and (k[1] or k[3])): d.rectangle((X + (F * 2 // 5 if b == 21 else 1), Y + (F * 2 // 5 if b == 20 else 1), X + (F * 3 // 5 if b == 21 else F - 2), Y + (F * 3 // 5 if b == 20 else F - 2)), fill=(236, 190, 120))
        if 16 <= b <= 19 or 8 <= u <= 11:
            e = b - 16 if b >= 16 else u - 8; d.rectangle(box, fill=(214, 186, 92) if b < 0 else (170, 144, 66)); cx, cy = X + F / 2, Y + F / 2; ax, ay = DX[e] * F * .36, DY[e] * F * .36
            d.polygon([(cx + ax, cy + ay), (cx - ax * .7 - ay * .8, cy - ay * .7 + ax * .8), (cx - ax * .7 + ay * .8, cy - ay * .7 - ax * .8)], fill=(70, 50, 10))
        if v & 0x601 == 0x201 and b < 0: d.rectangle((X + 2, Y + 2, X + F - 3, Y + F - 3), outline=(255, 60, 220), width=2)
        if (x, y, z) in m.shaft and b < 0:
            d.rectangle((X + 1, Y + 1, X + F - 2, Y + F - 2), fill=(40, 70, 84), outline=(120, 230, 255), width=2)
            for k, (lx, ly, lo, hi) in m.lift.items():
                if (lx, ly) == (x, y) and lo <= z <= hi: d.text((X + F // 2, Y + F // 2), 'L%d' % (k + 1), font=small, fill=(180, 245, 255), anchor='mm')
        if u == 0: d.ellipse((X + F * .2, Y + F * .2, X + F * .8, Y + F * .8), fill=(226, 50, 50), outline=(110, 0, 0))
        elif u == 1: d.ellipse((X + F * .25, Y + F * .25, X + F * .75, Y + F * .75), outline=(226, 50, 50))
        elif 2 <= u <= 6: d.rectangle((X + F * .24, Y + F * .24, X + F * .76, Y + F * .76), fill=(255, 226, 70), outline=(120, 90, 0))
    # the way of the solver, then what belongs together
    for p, q in zip(m.trace, m.trace[1:]):
        if p // N == z and q // N == z: d.line([(p % N % 23 * F + F // 2, p % N // 23 * F + F // 2), (q % N % 23 * F + F // 2, q % N // 23 * F + F // 2)], fill=(255, 255, 255), width=1)
    for k, s in enumerate(m.start):
        if s[2] == z: d.rectangle((s[0] * F + 1, s[1] * F + 1, s[0] * F + F - 2, s[1] * F + F - 2), fill='white'); d.text((s[0] * F + F // 2, s[1] * F + F // 2), str(k + 1), font=mid, fill='black', anchor='mm')
    for i, l in m.mark.items():
        if i // N != z: continue
        x, y = i % N % 23, i % N // 23; t = ' '.join(dict.fromkeys(a for a, _ in l)); w = d.textlength(t, font=mid); X, Y = min(max(x * F + F / 2, w / 2 + 2), 23 * F - w / 2 - 2), y * F + F / 2
        d.rectangle((X - w / 2 - 2, Y - F * .45, X + w / 2 + 2, Y + F * .45), fill=(20, 10, 30), outline=l[0][1]); d.text((X, Y), t, font=mid, fill=l[0][1], anchor='mm')
    for k, (_, cell, deg, _p) in enumerate(shots):
        if cell is None or cell // N != z: continue
        X, Y = cell % N % 23 * F + F / 2, cell % N // 23 * F + F / 2; w = math.radians(deg); q = F * 1.25
        d.line((X, Y, X + math.sin(w) * q, Y - math.cos(w) * q), fill=(0, 255, 120), width=3); d.ellipse((X - F * .5, Y - F * .5, X + F * .5, Y + F * .5), fill=(0, 110, 50), outline=(0, 255, 120)); d.text((X, Y), str(k + 1), font=mid, fill='white', anchor='mm')
    return im

def sheet(out, code, pool):
    t0 = time.time(); raw = [ABC.index(ch) for ch in code.replace('-', '') if ch in ABC]
    if len(raw) != 10: print(code, ': kein gueltiger Code'); return 1
    # the tools of the place, if tests/ort.sh has built them
    folder = os.environ.get('HG_PRUEF'); game = os.environ.get('HG_EXE'); any_ = next((p for p in [folder] + sorted(glob.glob(B + '/ort-*')) + [B] if p and os.path.exists(os.path.join(p, 'gentest.exe'))), None)
    if not any_: print('kein gentest.exe: erst bash port/tests/ort.sh <ort>'); return 1
    first = run([os.path.join(any_, 'gentest.exe'), DATA, 'ortvon', code]); g = re.match(r'(\d+)\t(.*)', first)
    if not g: print(code, ':', first.strip()[:200]); return 1
    place, about = int(g.group(1)), g.group(2).strip()
    if not folder: folder = B + '/ort-%d' % place if os.path.exists(B + '/ort-%d/gentest.exe' % place) else B
    for what in (game, folder):
        if what and not os.path.exists(what): print('gibt es nicht:', what); return 1
    if not game: game = B + '/ort-%d-spiel.exe' % place
    if not os.path.exists(game): game = max(glob.glob(B + '/*-dev.exe') or [''], key=lambda p: os.path.getmtime(p) if p else 0)
    if not game: print('kein Spielprogramm: HG_EXE setzen oder erst bash port/tests/ort.sh %d' % place); return 1
    game = os.path.abspath(game); gen, sol = os.path.join(folder, 'gentest.exe'), os.path.join(folder, 'loeser.exe')
    with tempfile.TemporaryDirectory(prefix='bogen') as tmp:
        f1 = pool.submit(run, [gen, DATA, 'datei', code, tmp + '/k.map']); f2 = pool.submit(run, [gen, DATA, 'felder', code]); f3 = pool.submit(run, [sol, DATA, 'code', code], WEG='1')
        info = f1.result().strip(); reach = [False] * 10580
        for l in f2.result().splitlines():
            g = re.match(r'(\d+) ([01]{529})', l)
            if g: z = int(g.group(1)) * N; reach[z:z + N] = [q == '1' for q in g.group(2)]
        if not os.path.exists(tmp + '/k.map'): print(code, ':', info[:200]); return 1
        solved = f3.result(); g = re.search(r'^Weg:(.*)', solved, re.M); trace = [idx(*map(int, p.split(','))) for p in g.group(1).split()] if g else []
        m = Map(tmp + '/k.map', reach, trace); shots = views(m); t1 = time.time()
        def shoot(k):
            _, cell, deg, tilt = shots[k]; a = [game, '--shot', '%s/v%d.png' % (tmp, k), '--karte', code, '--mode', '3', '--size', '640x400', '--steps', '3', '--item', '85', '--data', DATA_GAME]
            if cell is not None: x, y, z = pos(cell); a += ['--at', '%.1f,%.1f,%d,%d,%d' % (x + .5, y + .5, z, deg, tilt)]
            return run(a)
        said = list(pool.map(shoot, range(len(shots)))); g = re.search(r'pos ([\d.]+) ([\d.]+) ([\d.]+)', said[0]); warn = ''
        if g and (int(float(g.group(1))), int(float(g.group(2)))) != m.start[0][:2]: warn = 'ACHTUNG: Spielprogramm und Plan stammen aus verschiedenen Staenden des Baukastens'
        pics = [Image.open('%s/v%d.png' % (tmp, k)).convert('RGB') if os.path.exists('%s/v%d.png' % (tmp, k)) else None for k in range(len(shots))]
    if warn: print(code, ':', warn)
    levels = [z for z in range(19, -1, -1) if sum(reach[z * N:z * N + N]) >= 4]; W = 1880; n = len(levels); cols = n if n < 5 else (n + 1) // 2; rows = (n + cols - 1) // max(cols, 1)
    F = max(12, min(22, ((W - 20) // max(cols, 1) - 12) // 23)); ph = 23 * F + 26; vw = (W - 20) // 4 - 8; vh = vw * 400 // 640
    im = Image.new('RGB', (W, 104 + rows * ph + 2 * (vh + 30) + 14), (30, 28, 34)); d = ImageDraw.Draw(im); big, txt = font(26, True), font(16)
    d.text((14, 8), '%s   %s' % (code, about.split('|')[0].strip()), font=big, fill='white'); g = re.search(r'nachgespielt (.*), (\S+) Min', solved)
    d.text((14, 42), about.split('|', 1)[-1].strip() + '   |   ' + (('Lösung %s Schritte, reiner Weg %s Minuten' % (re.search(r'(\d+) Schritte', solved).group(1), g.group(2))) if g and 'bis zum Ausgang' in g.group(1) else 'KEINE LÖSUNG GEFUNDEN'), font=txt, fill=(210, 210, 220))
    x = 14
    for col, t in (((226, 50, 50), 'Ei'), ((255, 226, 70), 'Behälter'), ((176, 130, 66), 'Kiste (X schiebbar)'), ((255, 230, 60), 'S1 Schlüssel und Tür'), ((255, 120, 255), '1 Schalter und was er öffnet, Rahmen = Bodenschalter'), ((255, 120, 90), '! weckt Eier'), ((120, 230, 255), 'L1 Aufzug und Knopf'), ((214, 186, 92), 'Treppe hinauf'), ((255, 30, 30), 'A Ausgang'), ((52, 132, 206), 'Wasser'), (GROUND, 'im Freien'), (FLOOR, 'innen'), (FAR, 'unerreichbar'), ((0, 255, 120), 'Bildstelle')):
        d.rectangle((x, 72, x + 13, 85), fill=col); d.text((x + 18, 78), t, font=font(13), fill=(200, 200, 208), anchor='lm'); x += 30 + int(d.textlength(t, font=font(13)))
    for k, z in enumerate(levels):
        X, Y = 14 + k % cols * (23 * F + 12), 100 + k // cols * ph; r = range(z * N, z * N + N)
        d.text((X, Y), 'Ebene %d' % z, font=font(16, True), fill='white'); d.text((X + 76, Y + 2), '%d Felder, %d Eier, %d Behälter' % (sum(reach[i] for i in r), sum(m.aux(i) == 0 for i in r), sum(2 <= m.aux(i) <= 6 for i in r)), font=font(13), fill=(190, 190, 200))
        im.paste(plan(m, z, F, shots), (X, Y + 20))
    Y0 = 100 + rows * ph + 6
    for k, (title, cell, deg, _) in enumerate(shots):
        X, Y = 14 + k % 4 * (vw + 8), Y0 + k // 4 * (vh + 30)
        d.text((X, Y), '%d  %s%s' % (k + 1, title, '' if cell is None else '   %d,%d Ebene %d, Blick %s' % (*pos(cell), ('Nord', 'Nordost', 'Ost', 'Südost', 'Süd', 'Südwest', 'West', 'Nordwest')[round(deg / 45) % 8])), font=font(15, True), fill=(170, 255, 200))
        if pics[k]: im.paste(pics[k].resize((vw, vh), Image.LANCZOS), (X, Y + 21))
        else: d.text((X + 20, Y + 60), 'KEIN BILD: ' + said[k].strip()[-160:], font=txt, fill='red')
    if warn: d.text((900, 12), warn, font=txt, fill='red')
    im.save(out); missing = sum(p is None for p in pics)
    print('%s: %s  %dx%d, %d Ebenen, %d Bilder%s, %.1f s (davon Bilder %.1f)' % (code, out, *im.size, n, len(pics) - missing, ', %d FEHLEN' % missing if missing else '', time.time() - t0, time.time() - t1)); return missing

DATA_GAME = DATA if os.environ.get('DATEN') else os.path.abspath(R + '/orig/hd')
if __name__ == '__main__':
    if len(sys.argv) < 3: sys.exit(__doc__)
    bad = 0; out = os.path.abspath(sys.argv[1]); codes = [c.upper() for c in sys.argv[2:]]
    with ThreadPoolExecutor(4) as pool:
        for c in codes: bad += bool(sheet(out if len(codes) == 1 else '%s-%s%s' % (*os.path.splitext(out)[:1], c, os.path.splitext(out)[1] or '.png'), c, pool))
    sys.exit(bad)
