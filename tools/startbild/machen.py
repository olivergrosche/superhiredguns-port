"""Makes the files of the start page (port/start/) from the computed picture and two free fonts. Needs numpy and Pillow.
   machen.py bild <picture.pfm> [<part.pfm>,x0,y0,x1,y1 ...]   -> bild.jpg: tone curve and glow; parts = regions computed again with finer steps (fractions of the picture). No grain: the program adds it
                                                                  ~,x0,y0,x1,y1 = region to be smoothed (reflections)
   machen.py schrift <AlegreyaSans-Medium.ttf> <AlegreyaSans-Bold.ttf> <LiberationSerif-Regular.ttf>   -> medium.ttf, fett.ttf: only the letters the page needs; titel.png: the lettering as a picture
The picture itself:  gcc -O3 -march=native -ffast-math -fopenmp -DNS=72 -std=gnu11 -include stdbool.h -w halle.c -o halle && ./halle 1920 1080 1 x.pfm 4      (AUS=x0,y0,x1,y1 computes a region only)"""
import os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
Z = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'port', 'start')

def lies(p):
    f = open(p, 'rb'); f.readline(); w, h = map(int, f.readline().split()); f.readline(); return np.frombuffer(f.read(), np.float32).reshape(h, w, 3).copy()
def ton(b, ex):
    h, w = b.shape[:2]; k = np.minimum(b * ex, 4); g = np.zeros_like(k)
    for r, a in ((w / 220, .10), (w / 60, .07), (w / 22, .04)):
        g += np.asarray(Image.fromarray(np.clip(np.maximum(k - .35, 0) * 90, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))).astype(np.float32) / 90 * a
    x = k + g; x = x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14); return np.clip(np.clip(x, 0, 1) ** (1 / 2.2) * 255 + .5, 0, 255).astype(np.uint8)
def bild(a):
    b = lies(a[0]); h, w = b.shape[:2]
    for t in [t for t in a[1:] if t[:2] != '~,']:                                                  # soft edges, so that no seam shows
        n, *r = t.split(','); x0, y0, x1, y1 = (round(float(v) * s) for v, s in zip(r, (w, h, w, h))); c = lies(n); m = Image.new('L', (w, h), 0)
        q = (x0 + 10, y0 + 10, x1 - 10 if x1 < w else w, y1 - 10 if y1 < h else h); ImageDraw.Draw(m).rectangle(q, fill=255); m = np.asarray(m.filter(ImageFilter.GaussianBlur(3))).astype(np.float32)[..., None] / 255
        z = np.zeros((h, w, 1), np.float32); z[y0 + 1:y1 - 1 if y1 < h else h, x0 + 1:x1 - 1] = 1; m = m * z; b = b * (1 - m) + c * m
    i = Image.fromarray(ton(b, 1.9))
    for t in [t for t in a[1:] if t[:2] == '~,']:                    # grainy reflections: smoothed
        x0, y0, x1, y1 = (round(float(v) * s) for v, s in zip(t[2:].split(','), (w, h, w, h))); m = Image.new('L', (w, h), 0); ImageDraw.Draw(m).rectangle((x0, y0, x1, y1), fill=255); i.paste(i.filter(ImageFilter.MedianFilter(9)).filter(ImageFilter.GaussianBlur(3)), (0, 0), m.filter(ImageFilter.GaussianBlur(9)))
    i.save(Z + '/bild.jpg', quality=90, subsampling=0, optimize=True); print('bild.jpg', i.size, os.path.getsize(Z + '/bild.jpg'))

CHARS = [chr(c) for c in range(32, 127)] + ['\u00a0'] + list('ÄÖÜäöüß„“”‚‘’–…·')
def teil(p, o):
    """keeps the numbers of the glyphs and throws away the outlines of all others, hints and what the program does not read"""
    b = open(p, 'rb').read(); n = struct.unpack('>H', b[4:6])[0]; T = {}
    for i in range(n): t, _, at, ln = struct.unpack('>4sIII', b[12 + 16 * i:28 + 16 * i]); T[t.decode()] = b[at:at + ln]
    num = struct.unpack('>H', T['maxp'][4:6])[0]; lang = struct.unpack('>h', T['head'][50:52])[0]
    loca = struct.unpack('>%dI' % (num + 1), T['loca']) if lang else [2 * v for v in struct.unpack('>%dH' % (num + 1), T['loca'])]
    cm = T['cmap']; sub = [struct.unpack('>HHI', cm[4 + 8 * i:12 + 8 * i]) for i in range(struct.unpack('>H', cm[2:4])[0])]; at = next(a for pl, e, a in sub if pl == 3 and e == 1); f = cm[at:]
    assert struct.unpack('>H', f[:2])[0] == 4; sc = struct.unpack('>H', f[6:8])[0] // 2; g = lambda k: struct.unpack('>%dH' % sc, f[k:k + 2 * sc]); end, start, delta, ro = g(14), g(16 + 2 * sc), g(16 + 4 * sc), g(16 + 6 * sc)
    def glyph(c):
        for i in range(sc):
            if start[i] <= c <= end[i]:
                if not ro[i]: return (c + delta[i]) & 65535
                k = 16 + 6 * sc + 2 * i + ro[i] + 2 * (c - start[i]); v = struct.unpack('>H', f[k:k + 2])[0]; return (v + delta[i]) & 65535 if v else 0
        return 0
    keep = {0}; todo = [glyph(ord(c)) for c in CHARS]; assert all(todo), [c for c, v in zip(CHARS, todo) if not v]
    while todo:
        k = todo.pop()
        if k in keep: continue
        keep.add(k); q = T['glyf'][loca[k]:loca[k + 1]]
        if q and struct.unpack('>h', q[:2])[0] < 0:                    # put together from others
            at = 10; more = True
            while more: fl, k2 = struct.unpack('>HH', q[at:at + 4]); todo.append(k2); at += 4 + (4 if fl & 1 else 2) + (2 if fl & 8 else 4 if fl & 64 else 8 if fl & 128 else 0); more = fl & 32
    gl = b''; lo = []
    for k in range(num):
        lo.append(len(gl))
        if k in keep: q = T['glyf'][loca[k]:loca[k + 1]]; gl += q + b'\0' * (-len(q) % 4)
    lo.append(len(gl)); N = {'glyf': gl, 'loca': struct.pack('>%dI' % (num + 1), *lo), 'head': T['head'][:50] + struct.pack('>h', 1) + T['head'][52:]}
    for t in ('cmap', 'hhea', 'hmtx', 'maxp', 'name', 'GPOS'): N[t] = T[t]
    k = len(N); h = b[:4] + struct.pack('>HHHH', k, 0, 0, 0); d = b''; base = 12 + 16 * k
    for t in sorted(N): h += struct.pack('>4sIII', t.encode(), 0, base + len(d), len(N[t])); d += N[t] + b'\0' * (-len(N[t]) % 4)
    open(o, 'wb').write(h + d); print(os.path.basename(o), len(keep), 'Zeichen', len(h + d), 'Bytes')
def titel(p):
    S = 4; i = Image.new('L', (292 * S, 192 * S), 0); d = ImageDraw.Draw(i); f = lambda s: ImageFont.truetype(p, s * S)      # left upper corner = 56, 68 of the page
    d.text((8 * S, 36 * S), 'Super', font=f(34), fill=255, anchor='ls')
    for y, s in ((108, 'HIRED'), (184, 'GUNS')):
        x = 4 * S; o = f(84)
        for c in s: d.text((x, y * S), c, font=o, fill=255, anchor='ls'); x += o.getlength(c) + 5 * S
    i.save(Z + '/titel.png', optimize=True); print('titel.png', i.size, os.path.getsize(Z + '/titel.png'), 'Rand', i.getbbox())
if sys.argv[1] == 'bild': bild(sys.argv[2:])
else: teil(sys.argv[2], Z + '/medium.ttf'); teil(sys.argv[3], Z + '/fett.ttf'); titel(sys.argv[4])
