"""app symbols made only from the gun pictures of the port: app_symbol_frei.py <output folder>  -> symbol_A.png ... (432 x 432, the middle two thirds are visible on Android) and an overview
needs waffen/vorschau_<nr>.png of the guns 9, 16, 17 and 25 (tools/waffen_bau.py)"""
import sys, math
from PIL import Image, ImageDraw, ImageFilter
W = sys.argv[1]; N = 432
HANDS = {'stahl': (150, 172, 190), 'weiss': (232, 222, 208), 'schwarz': (84, 86, 96), 'braun': (158, 104, 62)}
def gun(nr, hand):                                              # one game pixel per point, clear background, gloves in a colour
    im = Image.open('waffen/vorschau_%02d.png' % nr).convert('RGB'); im = im.resize((im.width // 5, im.height // 5), Image.NEAREST); bg = im.getpixel((im.width - 1, 0)); o = im.convert('RGBA'); p = o.load(); h = HANDS[hand]; mark = []
    for y in range(o.height):
        for x in range(o.width):
            r, g, b, _ = p[x, y]
            if abs(r - bg[0]) + abs(g - bg[1]) + abs(b - bg[2]) < 12: p[x, y] = (0, 0, 0, 0)
            elif r > 200 and g > 200 and b < 60: mark.append((x, y))
            elif r > g * 1.35 and b > g * 1.35 and abs(r - b) < 70: v = (r + b) / 2 / 200; p[x, y] = tuple(min(255, int(c * v)) for c in h) + (255,)
    cx = sum(a for a, _ in mark) / len(mark); cy = sum(b for _, b in mark) / len(mark)
    for a, b in mark: p[a, b] = (0, 0, 0, 0)
    return o, cx, cy
def back(top, low, size=N):
    im = Image.new('RGB', (size, size)); d = ImageDraw.Draw(im)
    for y in range(size): k = y / size; d.line((0, y, size, y), fill=tuple(int(a + (b - a) * k) for a, b in zip(top, low)))
    return im
def star(im, x, y, r, col):                                     # the muzzle flash: light and eight rays in coarse points
    g = Image.new('RGB', im.size); d = ImageDraw.Draw(g); d.ellipse((x - r, y - r, x + r, y + r), fill=tuple(c // 2 for c in col)); g = g.filter(ImageFilter.GaussianBlur(r * .45)); a = im.load(); b = g.load()
    for j in range(im.height):
        for i in range(im.width): a[i, j] = tuple(min(255, u + v) for u, v in zip(a[i, j], b[i, j]))
    q = 6; d = ImageDraw.Draw(im)
    for j in range(int(y - r), int(y + r), q):
        for i in range(int(x - r), int(x + r), q):
            dx, dy = i - x, j - y; n = math.hypot(dx, dy) / r; w = abs(math.sin(math.atan2(dy, dx) * 4)); lim = .28 + .62 * (1 - w) ** 3
            if n < lim * .55: d.rectangle((i, j, i + q - 1, j + q - 1), fill=(255, 250, 225))
            elif n < lim: d.rectangle((i, j, i + q - 1, j + q - 1), fill=col)
def place(im, g, f, x, y):                                      # muzzle at x, y
    o, cx, cy = g; b = o.resize((o.width * f, o.height * f), Image.NEAREST); sh = Image.new('RGBA', b.size, (0, 0, 0, 0)); sh.putalpha(b.getchannel('A').point(lambda v: v * 150 // 255)); at = (round(x - cx * f), round(y - cy * f))
    im.paste(sh, (at[0] + f * 2, at[1] + f * 2), sh); im.paste(b, at, b)
def cross(im, x, y, u, col=(255, 255, 255)):                    # the crosshair of the game
    d = ImageDraw.Draw(im)
    for c, w in (((0, 0, 0), u), (col, 0)):
        for s in (-1, 1):
            for a in ((x + s * 3 * u, y, x + s * 7 * u, y), (x, y + s * 3 * u, x, y + s * 7 * u)): d.rectangle((min(a[0], a[2]) - u // 2 - w // 2, min(a[1], a[3]) - u // 2 - w // 2, max(a[0], a[2]) + u // 2 + w // 2, max(a[1], a[3]) + u // 2 + w // 2), fill=c)
out = {}
a = back((20, 26, 44), (74, 30, 18)); star(a, 136, 148, 92, (255, 150, 40)); place(a, gun(16, 'stahl'), 4, 140, 156); out['A'] = a
b = Image.new('RGB', (N, N), (10, 10, 14)); s = N // 6; T = [(0, 16, 'weiss', (214, 150, 40)), (1, 17, 'stahl', (62, 170, 200)), (2, 9, 'schwarz', (96, 176, 60)), (3, 25, 'braun', (196, 84, 150))]
for k, nr, hand, c in T:
    t = back(tuple(v * 8 // 10 for v in c), tuple(v * 3 // 10 for v in c), N // 2 - 4); place(t, gun(nr, hand), 2, (62 if k % 2 == 0 else 40) + (0 if nr != 9 else 2), 84 if k < 2 else 62); b.paste(t, ((k % 2) * (N // 2 + 4), (k // 2) * (N // 2 + 4)))
cross(b, N // 2, N // 2, 8); out['B'] = b
c = back((62, 14, 30), (226, 122, 44)); d = ImageDraw.Draw(c); d.ellipse((216, 96, 356, 236), fill=(255, 214, 120)); d.rectangle((0, 292, N, N), fill=(30, 12, 22))
for i, h in enumerate((30, 62, 44, 86, 52, 38, 72, 48, 90, 34, 58, 40)): d.rectangle((i * 36, 292 - h, i * 36 + 35, 292), fill=(44, 16, 28))
place(c, gun(25, 'weiss'), 3, 118, 196); cross(c, 118, 150, 6); out['C'] = c
for k, v in out.items(): v.save('%s/symbol_%s.png' % (W, k))
B = Image.new('RGB', (1080, 520), (40, 54, 80)); D = ImageDraw.Draw(B)
def shown(im, size, rund):
    q = im.crop((N // 6, N // 6, N * 5 // 6, N * 5 // 6)).resize((size * 2, size * 2), Image.LANCZOS); m = Image.new('L', q.size, 0); e = ImageDraw.Draw(m); box = (0, 0, size * 2 - 1, size * 2 - 1)
    e.ellipse(box, fill=255) if rund else e.rounded_rectangle(box, radius=int(size * .5), fill=255); return q.resize((size, size), Image.LANCZOS), m.resize((size, size), Image.LANCZOS)
for i, k in enumerate(sorted(out)):
    x = 40 + i * 345; im, m = shown(out[k], 290, False); B.paste(im, (x, 50), m); im, m = shown(out[k], 110, True); B.paste(im, (x, 370), m); im, m = shown(out[k], 64, False); B.paste(im, (x + 140, 392), m); im, m = shown(out[k], 32, False); B.paste(im, (x + 235, 408), m); D.text((x + 4, 14), k, fill='white', font_size=26)
B.save(W + '/symbole.png')
