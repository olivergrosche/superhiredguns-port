"""Original picture of every gun as a template for the image service: waffen/vorlage/<id>_<name>.png, whole pixels x 12 on grey.
python -I tools/waffen_vorlage.py"""
import sys, struct, re, os
sys.path.insert(0, 'tools')
from gfx import *
d = open('bin/hd/Game/Items.gfx', 'rb').read(); g = open('bin/hd/Game/GameFast.dat', 'rb').read(); B = 103308
class I(Style):
    def __init__(s): s.d = d; s.t = [0]
st = I(); K = 12
for i in range(1, 115):
    t = g[B + (i - 1) * 286:B + i * 286]
    if t[254] not in (0, 15, 16, 20) or not t[284] : continue
    m = st.bitmap(0, t[255])
    if not m: continue
    name = re.split(rb'\0', t[:16])[0].decode('latin1', 'replace').strip() + ' ' + re.split(rb'\0', t[16:32])[0].decode('latin1', 'replace').strip()
    w, h, x, y, c, rows = m
    pad = 4; W = w + 2 * pad; H = h + 2 * pad
    buf = [[None] * W for _ in range(H)]
    for j, r in enumerate(rows):
        for a, v in enumerate(r): buf[j + pad][a + pad] = v
    png(f'waffen/vorlage/{i:02d}.png', W * K, H * K, scale(buf, K, (118, 118, 118)))
    print(i, name.strip(), f'{w}x{h}', 'Art', t[254], 'Feuerform', t[264], 'Farbe %03x' % (t[262] << 8 | t[263]), 'Magazin', t[284])
