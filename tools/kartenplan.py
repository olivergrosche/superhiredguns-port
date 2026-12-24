"""ASCII plan of map levels, for original and generated maps: kartenplan.py <map number or .map file> [level ...]
# wall  . floor  ' ' nothing  ~ water (digit = depth 1..4 without floor)  = border  D door  K key door  R door by switch  B button
E exit  T teleporter  / stairs (lower half)  ^ stairs (upper half)  e egg  o open egg  c container  * container with key  X crate  1-4 start"""
import struct, sys, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
a = sys.argv[1]
p = a if a.endswith('.map') else R + '/bin/hd/Maps/%02d.map' % int(a)
b = open(p, 'rb').read(); h = b[542:]
c, c2, c3 = [struct.unpack('>10580I', b[o:o + 42320]) for o in (28478, 71718, 114958)]
start = [tuple(h[128 + k * 3:131 + k * 3]) for k in range(4)]
doors = {}
for k in range(32):
    d = h[9616 + k * 12:9628 + k * 12]; q = struct.unpack('>H', d[:2])[0]
    if q: doors[q // 4] = 'R' if d[11] == 255 else 'K' if d[3] == 3 else 'D'
levels = [int(x) for x in sys.argv[2:]] or [z for z in range(20) if any(c[z * 529:(z + 1) * 529])]
print('%s  Stil %d Himmel %d Monster %d,%d' % (os.path.basename(p), b[533], b[532], b[530], b[531]))
for z in levels:
    print('Ebene', z)
    for y in range(23):
        row = ''
        for x in range(23):
            i = z * 529 + y * 23 + x; v = c[i]; ch = ' '
            blk = v >> 11 & 63 if v & 2 else -1
            aux = v >> 28 & 15 if v & 32 else -1
            if v & 1: ch = '.'
            if v & 4: ch = '~' if v & 1 else str((v >> 17 & 3) + 1)
            if v & 64 and not v & 2: ch = '='
            if blk == 0: ch = 'B' if v & 8 and v >> 19 & 3 else '#'
            elif blk == 1: ch = 'X'
            elif blk == 3: ch = 'E'
            elif blk == 6: ch = 'T'
            elif blk == 4: ch = 'Y'
            elif blk == 7: ch = '|'
            elif 16 <= blk <= 19: ch = '^'
            elif blk in (20, 21): ch = doors.get(i, 'D')
            elif blk >= 0: ch = '?'
            if aux == 0: ch = 'e'
            elif aux == 1: ch = 'o'
            elif 2 <= aux <= 7: ch = '*' if 67 <= (c3[i] & 255) <= 76 else 'c'
            elif 8 <= aux <= 11: ch = '/'
            for k, s in enumerate(start):
                if s == (x, y, z): ch = str(k + 1)
            row += ch
        print('  ' + row)
