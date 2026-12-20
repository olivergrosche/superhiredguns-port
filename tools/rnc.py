"""RNC ProPack method 1 unpacker (own implementation). usage: rnc.py <in> <out> | rnc.py --all <srcdir> <dstdir>"""
import sys, os, struct

def crc16(data):
    tab = []
    for i in range(256):
        c = i
        for _ in range(8):
            c = (c >> 1) ^ 0xA001 if c & 1 else c >> 1
        tab.append(c)
    c = 0
    for b in data:
        c = (c >> 8) ^ tab[(c ^ b) & 255]
    return c

class Bits:
    def __init__(s, d, p):
        s.d, s.p, s.buf, s.n = d, p, 0, 0
        s.refill()
    def refill(s):
        while s.n <= 16:
            w = s.d[s.p] | (s.d[s.p+1] << 8) if s.p + 1 < len(s.d) else (s.d[s.p] if s.p < len(s.d) else 0)
            s.buf |= w << s.n; s.n += 16; s.p += 2
    def get(s, k):
        s.refill()
        v = s.buf & ((1 << k) - 1); s.buf >>= k; s.n -= k
        return v
    def raw(s, k):
        # literal bytes follow the last 16-bit word loaded: give unused whole words back
        while s.n >= 16:
            s.n -= 16; s.p -= 2
            s.buf &= (1 << s.n) - 1
        r = s.d[s.p:s.p+k]; s.p += k
        return r

def table(b):
    n = b.get(5)
    ln = [b.get(4) for _ in range(n)]
    codes, code = [], 0
    for L in range(1, 17):
        for i, l in enumerate(ln):
            if l == L:
                codes.append((L, int(format(code, '0%db' % L)[::-1], 2), i)); code += 1
        code <<= 1
    return codes

def sym(b, t):
    b.refill()
    for L, c, i in t:
        if b.buf & ((1 << L) - 1) == c:
            b.get(L)
            return i if i < 2 else (1 << (i-1)) | b.get(i-1)
    raise ValueError('bad huffman code')

def unpack(d):
    if d[:3] != b'RNC': return None
    if d[3] != 1: raise ValueError('RNC method %d' % d[3])
    ul, pl, uc, pc, _leeway, chunks = struct.unpack('>IIHHBB', d[4:18])
    body = d[18:18+pl]
    assert crc16(body) == pc, 'packed crc'
    b = Bits(body, 0); b.get(2)
    out = bytearray()
    for _ in range(chunks):
        tl, tp, tm = table(b), table(b), table(b)
        n = b.get(16)
        while n:
            k = sym(b, tl)
            if k: out += b.raw(k)
            n -= 1
            if n:
                off = sym(b, tp) + 1; m = sym(b, tm) + 2
                for _ in range(m): out.append(out[-off])
    assert len(out) == ul, (len(out), ul)
    assert crc16(out) == uc, 'unpacked crc'
    return bytes(out)

if __name__ == '__main__':
    if sys.argv[1] == '--all':
        s, t = sys.argv[2:4]; ok = raw = bad = 0
        for r, _, fs in os.walk(s):
            for f in fs:
                p = os.path.join(r, f); q = os.path.join(t, os.path.relpath(p, s))
                d = open(p, 'rb').read()
                try: u = unpack(d)
                except Exception as e: print('FAIL', p, repr(e)); bad += 1; continue
                if u is None: raw += 1; u = d
                else: ok += 1
                os.makedirs(os.path.dirname(q), exist_ok=True); open(q, 'wb').write(u)
        print('unpacked', ok, 'copied raw', raw, 'failed', bad)
    else:
        open(sys.argv[2], 'wb').write(unpack(open(sys.argv[1], 'rb').read()))
