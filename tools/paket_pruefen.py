"""Is there anything in the packages (or a folder) that must not leave this machine?  python tools/paket_pruefen.py <package or folder> ...
Compares every file inside, and every stretch of 32 bytes, with the original game and the box picture, and looks for the signing password."""
import hashlib, io, os, sys, tarfile, zipfile
N = 32; R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..') + os.sep; whole = {}; part = {}
def files(r):
    for d, dirs, fs in os.walk(r):
        if '.git' in dirs: dirs.remove('.git')
        for f in fs: yield os.path.join(d, f)
for r in ('orig/hd', 'bin/hd'):
    for p in files(R + r):
        b = open(p, 'rb').read(); whole[hashlib.md5(b).hexdigest()] = p
        for i in range(0, len(b) - N, N):
            k = b[i:i + N]
            if len(set(k)) > 10: part.setdefault(k, p)
box = R + 'port/android/res/mipmap-xxxhdpi/ic_launcher_fg.png'
if os.path.exists(box): whole[hashlib.md5(open(box, 'rb').read()).hexdigest()] = 'Schachtelbild'
pw = R + 'port/android/keystore/passwort.txt'; secret = [open(pw, 'rb').read().strip()] if os.path.exists(pw) else []
assert whole and part, 'Originaldateien fehlen, nichts zu vergleichen'; bad = n = 0
PERIODS = b''.join(v.to_bytes(2, 'little') for v in (254, 240, 226, 214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113) + (214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113) * 3)      # tone periods of the Amiga, the same in every player
def look(name, b):
    global bad, n
    n += 1
    if b[:2] == b'PK':
        with zipfile.ZipFile(io.BytesIO(b)) as z:
            for i in z.infolist(): look(name + ' > ' + i.filename, z.read(i))
        return
    if b[:2] == b'\x1f\x8b':
        with tarfile.open(fileobj=io.BytesIO(b)) as z:
            for i in z.getmembers():
                if i.isfile(): look(name + ' > ' + i.name, z.extractfile(i).read())
        return
    h = whole.get(hashlib.md5(b).hexdigest())
    if h: bad += 1; print('ORIGINAL:', name, '=', h); return
    if any(s and s in b for s in secret): bad += 1; print('PASSWORT:', name)
    if name.lower().endswith(('.png', '.jpg', '.dll')): return
    b = b.replace(PERIODS, b'')
    hit = [(i, part[b[i:i + N]]) for i in range(len(b) - N) if b[i:i + N] in part]
    if hit: bad += 1; print('STUECK AUS DEM ORIGINAL:', name, len(hit), hit[0])
for a in sys.argv[1:]:
    for p in files(a) if os.path.isdir(a) else [a]: look(p, open(p, 'rb').read())
print(n, 'Dateien geprueft,', bad, 'Funde'); sys.exit(bad > 0)
