"""Fills the small holes in the pictures of the guns: waffen_rechts.dat was cut out of a green backdrop, and now and then a green pixel of a gun went with it.
A hole is a clear area of at most 6 pixels that is closed all round (4 neighbours) and does not touch the edge; it takes the colour most of its neighbours have.
py -3 -I tools/waffen_loecher.py waffen/waffen_rechts.dat   (writes in place, the size stays the same)"""
import struct, sys
from collections import Counter
path = sys.argv[1]; d = bytearray(open(path, 'rb').read()); assert d[:4] == b'HGW2'
n = d[4] << 8 | d[5]; p = 6; filled = 0; guns = set()
for _ in range(n):
    gid = d[p] << 8 | d[p + 1]; p += 4
    for q in range(2):
        w, h = struct.unpack('>2H', d[p:p + 4]); p += 8; base = p; p += w * h
        seen = set()
        for s in range(w * h):
            if d[base + s] < 36 or s in seen: continue
            area = [s]; seen.add(s); edge = False; i = 0; rim = Counter()
            while i < len(area):
                c = area[i]; i += 1; x, y = c % w, c // w
                for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if not (0 <= nx < w and 0 <= ny < h): edge = True; continue
                    t = ny * w + nx
                    if d[base + t] >= 36:
                        if t not in seen: seen.add(t); area.append(t)
                    else: rim[d[base + t]] += 1
            if edge or len(area) > 6: continue
            colour = rim.most_common(1)[0][0]
            for c in area: d[base + c] = colour
            filled += len(area); guns.add(gid)
open(path, 'wb').write(bytes(d)); print(f'{filled} Pixel gefuellt in {len(guns)} Waffen')
