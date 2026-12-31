"""Everything a player may choose or drop on the page of the first start, and what the page must say:  py -3 -I tests/erststart.py <program> <folder with the five ADF> <installed game>
Works with copies in a temporary folder; the program stays invisible and writes to "erststart_<n>daten" beside itself, which is removed again. Several cases run at the same time."""
import hashlib, os, re, shutil, struct, subprocess, sys, tempfile, time, zipfile
from concurrent.futures import ThreadPoolExecutor
EXE, ADF, HD = (os.path.abspath(p) for p in sys.argv[1:4]); T = tempfile.mkdtemp(prefix='shg_erst_'); HOME = os.path.dirname(EXE)
DONE, MISSING, BAD, ALIEN, PACKED, NOROOM, NOTHING, BROKEN, TORN = 2, 3, 4, 5, 6, 7, 8, 14, 15
D = [open(os.path.join(ADF, f), 'rb').read() for f in sorted(os.listdir(ADF)) if f.lower().endswith('.adf')]; assert len(D) == 5
def put(name, data):
    p = os.path.join(T, name); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(data); return p
def zipped(name, items):
    p = put(name, b'')
    with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, b in items: z.writestr(n, b)
    return p
def fix(b, k): b[k * 512 + 20:k * 512 + 24] = bytes(4); b[k * 512 + 20:k * 512 + 24] = struct.pack('>I', -sum(struct.unpack('>128I', b[k * 512:k * 512 + 512])) & 0xffffffff)
def tree(d): return {os.path.relpath(os.path.join(x, f), d).replace('\\', '/'): hashlib.sha1(open(os.path.join(x, f), 'rb').read()).hexdigest() for x, _, fs in os.walk(d) for f in fs}
def flipped(b, what):                                                    # one wrong byte in the middle of a block of data
    b = bytearray(b); k = [i for i in range(1760) if b[i * 512:i * 512 + 4] == struct.pack('>I', what)][30]; b[k * 512 + 200] ^= 4; return bytes(b)
def looped(b):                                                           # a chain of names that leads back to its beginning
    b = bytearray(b); r = 880; n = next(struct.unpack('>I', b[r * 512 + 24 + 4 * i:r * 512 + 28 + 4 * i])[0] for i in range(72) if b[r * 512 + 24 + 4 * i:r * 512 + 28 + 4 * i] != bytes(4)); b[n * 512 + 496:n * 512 + 500] = struct.pack('>I', n); fix(b, n); return bytes(b)
one = [put('einzeln/%d/Disk%d.adf' % (i, i), D[i - 1]) for i in range(1, 6)]; dirs = [os.path.dirname(p) for p in one]; side = [put('beisammen/HG%d.adf' % i, D[i - 1]) for i in range(1, 6)]
wb = bytearray(D[0]); wb[880 * 512 + 433:880 * 512 + 443] = b'Workbench1'; fix(wb, 880); wb = put('fremd/wb.adf', bytes(wb))
for i in (1, 2, 4, 5): put('kurz/%d.adf' % i, D[i - 1])
short = put('kurz/3.adf', D[2][:600000])
for i in (2, 3, 4, 5): put('byte/%d.adf' % i, D[i - 1])
byte = put('byte/1.adf', flipped(D[0], 8))
for i in (1, 3, 4): put('zwei/%d.adf' % i, D[i - 1])
put('zwei/2.adf', D[1]); put('zwei/2 kaputt.adf', D[1][:700000])
loop = put('schleife/1.adf', looped(D[0]))
az = [zipped('zips/%d.zip' % i, [('x/HG%d.adf' % i, D[i - 1])]) for i in range(1, 6)]; allz = zipped('gepackt/alle.zip', [('HG%d.adf' % i, D[i - 1]) for i in range(1, 6)])
torn = bytearray(open(allz, 'rb').read()); torn[len(torn) // 2] ^= 255; torn = put('riss/alle.zip', bytes(torn))
hd = os.path.join(T, 'hd'); shutil.copytree(HD, hd); hz = zipped('gepackt2/hd.zip', [('HiredGuns/' + os.path.relpath(os.path.join(x, f), HD).replace('\\', '/'), open(os.path.join(x, f), 'rb').read()) for x, _, fs in os.walk(HD) for f in fs])
part = os.path.join(T, 'teil'); shutil.copytree(HD, part); os.remove(os.path.join(part, 'Maps', '21.map'))
sick = os.path.join(T, 'krank'); shutil.copytree(HD, sick); b = bytearray(open(sick + '/Game/Misc.gfx', 'rb').read()); b[len(b) // 2] ^= 255; open(sick + '/Game/Misc.gfx', 'wb').write(b)
lha, txt = put('sonst/HiredGuns.lha', b'x' * 5000), put('sonst/brief.txt', b'hallo')
CASES = [('Textdatei', [[txt]], [NOTHING]), ('LHA', [[lha]], [PACKED]), ('fremde Diskette', [[wb]], [ALIEN]), ('abgeschnittene Diskette', [[short]], [BAD]), ('ein falsches Byte', [[byte]], [BAD]), ('Namen im Kreis', [[loop]], [BAD]),
    ('fuenf Dateien', [one], [DONE]), ('eine von fuenf daneben', [[side[2]]], [DONE]), ('drei, dann zwei', [one[:3], one[3:]], [MISSING, DONE]), ('je Diskette ein Ordner, darueber', [[os.path.join(T, 'einzeln')]], [DONE]),
    ('fuenf Ordner zusammen', [dirs], [DONE]), ('fuenf Ordner nacheinander', [[d] for d in dirs], [MISSING] * 4 + [DONE]), ('heile und kaputte 2, keine 5', [[os.path.join(T, 'zwei')]], [MISSING]), ('dann die 5', [[os.path.join(T, 'zwei')], [one[4]]], [MISSING, DONE]),
    ('kaputte 1, dann heile', [[byte], [one[0]]], [BAD, DONE]), ('fuenf ZIP', [az], [DONE]), ('eine ZIP', [[allz]], [DONE]), ('ZIP mit Riss', [[torn]], [TORN]), ('installierter Ordner', [[hd]], [DONE]), ('Datei daraus', [[os.path.join(hd, 'Maps', '07.map')]], [DONE]),
    ('ZIP des Ordners', [[hz]], [DONE]), ('Ordner mit Luecke', [[part]], [NOTHING]), ('Ordner mit kaputter Datei, dann heil', [[sick], [hd]], [BROKEN, DONE])]
want = tree(HD); sums = {}
def run(k):
    name, tries, say = CASES[k]; nr = '%d_' % k; own = os.path.join(HOME, 'erststart_' + nr + 'daten'); t = time.time()
    for p in (own, own + '.neu'): shutil.rmtree(p, ignore_errors=True)
    r = subprocess.run([EXE, '--erststart', ';'.join('|'.join(x) for x in tries)], capture_output=True, timeout=60, env=dict(os.environ, SDL_AUDIODRIVER='dummy', HG_NR=nr)); o = r.stdout.decode('utf-8', 'replace')
    got = [int(x) for x in re.findall(r'^Versuch: Seite (\d+)', o, re.M)]; files = tree(own) if os.path.isdir(own) else {}; bad = []
    if got != say: bad.append('Seiten %s statt %s' % (got, say))
    if (say[-1] == DONE) != (r.returncode == 0): bad.append('Ende %d' % r.returncode)
    if say[-1] == DONE:
        if len(files) != 142: bad.append('%d Dateien' % len(files))
        bad += ['anders: ' + f for f, h in files.items() if f != 'Hired Guns' and want.get(f, want.get(next((w for w in want if w.lower() == f.lower()), ''))) != h][:3]      # the program itself differs a little between disks and hard disk
    elif files: bad.append('Ordner angelegt')
    if os.path.isdir(own + '.neu'): bad.append('halber Ordner liegt noch da')
    if time.time() - t > 20: bad.append('%.0f s' % (time.time() - t))
    for p in (own, own + '.neu'): shutil.rmtree(p, ignore_errors=True)
    return name, bad, o
fail = 0
with ThreadPoolExecutor(4) as x:
    for name, bad, o in x.map(run, range(len(CASES))):
        if bad: fail += 1; print('FEHLER', name + ':', '; '.join(bad))
e = subprocess.run([EXE, '--erststart', hd], capture_output=True, timeout=60, env=dict(os.environ, SDL_AUDIODRIVER='dummy', HG_NR='q_', HG_ENDE='1')); shutil.rmtree(os.path.join(HOME, 'erststart_q_daten'), ignore_errors=True)
if e.returncode == 0: fail += 1; print('FEHLER Beenden auf der letzten Seite startet das Spiel')
for name, env, clicks in (('Klicks', {}, '@100,558;@100,558;@700,300;@100,594;@100,558'), ('Antippen', {'HG_HANDY': '1'}, '@100,575;@100,575;@100,628;@100,575')):      # other language, back, beside everything, quit; nothing after that
    r = subprocess.run([EXE, '--size', '1600x900', '--erststart', clicks], capture_output=True, timeout=60, env=dict(os.environ, SDL_AUDIODRIVER='dummy', HG_NR='k_', **env)); o = r.stdout.decode('utf-8', 'replace')
    say = ['To play' in z for z in o.splitlines() if z.startswith('Startseite 0')]
    if say != [False, True, False] or r.returncode == 0: fail += 1; print('FEHLER', name + ':', say, r.returncode)
shutil.rmtree(T, ignore_errors=True); print(len(CASES) + 3, 'Faelle,', fail, 'Fehler'); sys.exit(fail > 0)
