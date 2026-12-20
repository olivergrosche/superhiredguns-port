"""Steht auf diesem Rechner fuer den Vermittler (web/index.php) und den Adressdienst ein: py -3 -I treff.py <port>   -> HG_TREFF=http://127.0.0.1:<port>/ HG_STUN=127.0.0.1:<port>; <port> <zahl> schickt beiden Seiten unsinnige Pakete mit richtigem Schluessel (nichts darf abstuerzen)"""
import sys, socket, struct, threading, random, time, http.server, urllib.parse
P = int(sys.argv[1]); S = int(sys.argv[2]) if len(sys.argv) > 2 else 0; C = {}; L = threading.Lock()
class H(http.server.BaseHTTPRequestHandler):
    def do_POST(s):
        q = {k: v[0] for k, v in urllib.parse.parse_qs(s.rfile.read(int(s.headers['Content-Length'])).decode()).items()}
        with L: t = act(q).encode()
        s.send_response(200); s.send_header('Content-Length', str(len(t))); s.end_headers(); s.wfile.write(t)
    def log_message(s, *a): pass
def act(q):
    c = q.get('c'); r = C.get(c)
    if q['a'] == 'open': c = str(random.randint(100000, 999999)); C[c] = {'t': f'{random.getrandbits(96):024x}', 'v': q['v'], 'e': q['e'], 'g': []}; return f"OK\n{c}\n{C[c]['t']}\n"
    if not r: return 'NO code\n'
    if q['a'] == 'close': C.pop(c); return 'OK\n'
    if q['a'] == 'wait': r['e'] = q['e']; r['z'] = q.get('z') == '1'; return 'OK\n' + ''.join(f'{i} {k} {e}\n' for i, k, e, t in r['g'] if time.time() - t < 20)
    if q['v'] != r['v']: return 'NO version\n'
    if r.get('z'): return 'NO full\n'
    k = '47' + f'{random.getrandbits(56):014x}'; r['g'].append((len(r['g']) + 1, k, q['e'], time.time())); threading.Thread(target=stoer, args=(bytes.fromhex(k), r['e'], q['e']), daemon=True).start() if S else None; return f"OK\n{len(r['g'])} {k}\n{r['e']}\n"
def stoer(key, *seiten):
    w = random.Random(S); s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(('127.0.0.1', 0)); z = [('127.0.0.1', int(e.split(',')[0].rsplit(':', 1)[1])) for e in seiten]; n = 0; time.sleep(w.random() * 8)
    while n < 60000:
        zahl = lambda: w.choice([0, w.randrange(300000), w.randrange(1 << 32), (1 << 32) - 1 - w.randrange(3000), 1 << 31])
        art = w.choice(b'DDDDDDPX' if n % 997 == 0 else b'DDDDDDDP'); r = w.choice([0, 1, 2, 3, 3, 9, 255]); koerper = struct.pack('<IIB', zahl(), zahl(), r) + b''.join(struct.pack('<I', zahl()) for _ in range(2 * min(r, 3))) + w.randbytes(w.choice([0, 0, 1, 7, 200, 1200]))
        d = key + bytes([art]) + koerper; d = d[:w.randrange(len(d) + 1)] if w.random() < .2 else d
        try: s.sendto(d, w.choice(z))
        except OSError: pass
        n += 1
        if n % 40 == 0: time.sleep(.01)
def stun():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(('127.0.0.1', P))
    while True:
        try: d, a = s.recvfrom(500)
        except OSError: continue
        x = struct.pack('>H', a[1] ^ 0x2112) + bytes(p ^ q for p, q in zip(socket.inet_aton(a[0]), b'\x21\x12\xa4\x42'))
        s.sendto(struct.pack('>HH', 0x101, 12) + d[4:20] + struct.pack('>HHBB', 0x20, 8, 0, 1) + x, a)
threading.Thread(target=stun, daemon=True).start(); http.server.ThreadingHTTPServer(('127.0.0.1', P), H).serve_forever()
