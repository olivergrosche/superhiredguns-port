"""Bilder der GitHub-Seite aus Aufnahmen des Spiels zusammensetzen: seite_bilder.py <ordner mit aufnahmen> <ziel>   (braucht Pillow)
Aufnahmen: kh_05.png (Kampf, 2560x1440), titel.png (Titelseite, 2560x1440), koop.png, tablet.png, phone.png, o_*.ppm / n_*.png (Original und Port vom selben Punkt)"""
import sys, re, os
from PIL import Image, ImageDraw, ImageFilter, ImageChops
A, Z = sys.argv[1] + '/', sys.argv[2] + '/'; H = os.path.dirname(os.path.abspath(__file__)) + '/../port/src/font5x7.h'
F = [[int(v, 0) for v in re.findall(r'0x[0-9A-Fa-f]+|\d+', r)] for r in re.findall(r'\{([^{}]*)\}', open(H, encoding='utf-8').read())]
def text(im, x, y, s, c, t):
    d = ImageDraw.Draw(im)
    for ch in t.upper():
        for r, v in enumerate(F[ord(ch) - 32]):
            for b in range(5):
                if v >> (4 - b) & 1: d.rectangle((x + b * s, y + r * s, x + b * s + s - 1, y + r * s + s - 1), fill=c)
        x += 6 * s
def width(t, s): return (len(t) * 6 - 1) * s
def save(im, n, q=88): im.convert('RGB').save(Z + n, quality=q, method=6); print(n, im.size, os.path.getsize(Z + n) // 1024, 'KB')
def frame(im, box, e, c):                                        # the open corners of the buttons in the game
    x0, y0, x1, y1 = box; d = ImageDraw.Draw(im)
    for r in ((x0 + 2 * e, y0, x1 - 2 * e, y0 + e - 1), (x0 + 2 * e, y1 - e + 1, x1 - 2 * e, y1), (x0, y0 + 2 * e, x0 + e - 1, y1 - 2 * e), (x1 - e + 1, y0 + 2 * e, x1, y1 - 2 * e)): d.rectangle(r, fill=c)

# ---- title picture
bg = Image.open(A + 'kh_05.png').convert('RGB').crop((0, 345, 2560, 1369)).resize((1600, 640), Image.LANCZOS)
logo = Image.open(A + 'titel.png').convert('RGB').crop((500, 190, 2060, 420)); logo = logo.resize((1120, round(1120 * logo.height / logo.width)), Image.LANCZOS)
a = logo.convert('L').point(lambda v: min(255, int(v * 1.6))); px, py = (1600 - logo.width) // 2 + 10, 14
dark = Image.new('L', bg.size, 0); dark.paste(a, (px, py)); dark = dark.filter(ImageFilter.GaussianBlur(16)).point(lambda v: min(225, int(v * 2.6)))
top = Image.linear_gradient('L').resize((1600, 300)).transpose(Image.FLIP_TOP_BOTTOM).point(lambda v: int(v * .62)); shade = Image.new('L', bg.size, 0); shade.paste(top, (0, 0))
bg = Image.composite(Image.new('RGB', bg.size, (6, 4, 14)), bg, ImageChops.lighter(dark, shade)); bg.paste(logo, (px, py), a)
save(bg, 'banner.webp', 90)

# ---- download buttons
for name in ('Windows', 'Linux', 'Mac', 'Android'):
    b = Image.new('RGB', (400, 112), (16, 22, 34)); frame(b, (0, 0, 399, 111), 4, (184, 196, 216)); s = 6 if len(name) < 8 else 6
    text(b, (400 - width(name, s)) // 2, 35, s, (238, 242, 250), name); b.save(Z + f'get-{name.lower()}.png', optimize=True)

# ---- then and now
P = sorted(f[2:-4] for f in os.listdir(A) if f.startswith('o_') and f.endswith('.ppm')); w, h, g, top = 568, 336, 12, 44
c = Image.new('RGB', (len(P) * w + (len(P) - 1) * g, 2 * (h + top) + 6), (13, 17, 23))
for i, k in enumerate(P):
    c.paste(Image.open(A + f'o_{k}.ppm').convert('RGB').resize((w, h), Image.NEAREST), (i * (w + g), top)); c.paste(Image.open(A + f'n_{k}.png').convert('RGB').resize((w, h), Image.LANCZOS), (i * (w + g), 2 * top + h + 6))
text(c, 2, 9, 4, (255, 204, 102), 'AMIGA, 1993'); text(c, 2, h + top + 15, 4, (155, 255, 200), 'SUPERHIREDGUNS, THE SAME SPOT'); save(c, 'then-and-now.webp')

# ---- together
c = Image.new('RGB', (1600, 800), (6, 8, 16)); d = ImageDraw.Draw(c)
for x in range(1600): k = max(0, 1 - x / 620) ** 1.6; d.line((x, 0, x, 800), fill=(int(6 + 22 * k), int(8 + 46 * k), int(16 + 70 * k)))
for y in range(0, 800, 38): d.rectangle((0, y, 1600, y + 3), fill=(4, 5, 10))
def device(p, x, y, w, edge, r, hole=False, foot=False):
    im = Image.open(A + p).convert('RGB'); hh = round(w * im.height / im.width); im = im.resize((w, hh), Image.LANCZOS); S = 3
    sh = Image.new('L', c.size, 0); ImageDraw.Draw(sh).rounded_rectangle((x - edge - 6, y - edge + 10, x + w + edge + 6, y + hh + edge + 22), r + edge, fill=190); c.paste((0, 0, 0), (0, 0), sh.filter(ImageFilter.GaussianBlur(18)))
    if foot: d.polygon(((x + w // 2 - 90, y + hh + edge), (x + w // 2 + 90, y + hh + edge), (x + w // 2 + 120, y + hh + edge + 66), (x + w // 2 - 120, y + hh + edge + 66)), fill=(30, 34, 44)); d.rounded_rectangle((x + w // 2 - 190, y + hh + edge + 60, x + w // 2 + 190, y + hh + edge + 74), 7, fill=(44, 50, 62))
    m = Image.new('L', ((w + 2 * edge) * S, (hh + 2 * edge) * S), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, m.width - 1, m.height - 1), (r + edge) * S, fill=255); m = m.resize((w + 2 * edge, hh + 2 * edge), Image.LANCZOS)
    o = Image.new('RGB', m.size, (52, 58, 72)); ImageDraw.Draw(o).rounded_rectangle((2, 2, m.width - 3, m.height - 3), r + edge - 2, fill=(17, 19, 26)); c.paste(o, (x - edge, y - edge), m)
    m = Image.new('L', (w * S, hh * S), 0); ImageDraw.Draw(m).rounded_rectangle((0, 0, w * S - 1, hh * S - 1), r * S, fill=255); c.paste(im, (x, y), m.resize((w, hh), Image.LANCZOS))
    if hole: q = w / 2404; d.ellipse((x + 41 * q, y + 501 * q, x + 119 * q, y + 579 * q), fill=(0, 0, 0))
device('koop.png', 70, 62, 960, 16, 4, foot=True); device('tablet.png', 985, 96, 540, 18, 10); device('phone.png', 770, 478, 640, 12, 32, hole=True); save(c, 'together.webp')

# ---- all guns, each at the moment its muzzle is brightest (pa/0001.png ...: every third picture of --parade, 28 per gun)
if os.path.isdir(A + 'pa'):
    L = sorted(os.listdir(A + 'pa')); n = len(L) // 28; W, Hh = Image.open(A + 'pa/' + L[0]).size; C = 5; R = (n + C - 1) // C; c = Image.new('RGB', (C * (W + 6) - 6, R * (Hh + 6) - 6), (13, 17, 23))
    for k in range(n):
        best = max(L[k * 28 + 6:k * 28 + 26], key=lambda f: sum(v * h for v, h in enumerate(Image.open(A + 'pa/' + f).convert('L').crop((20, 40, W - 60, Hh - 40)).histogram()) if v > 235))
        c.paste(Image.open(A + 'pa/' + best), (k % C * (W + 6), k // C * (Hh + 6)))
    save(c, 'guns.webp', 84); print(n, 'Waffen')
