"""Prueft den Vermittler auf dem Webserver: py -3 -I webtest.py https://server/ordner/ [slow] [lang]    (slow = auch die Bremse, danach eine Minute warten; lang = wartet, bis Gaeste vergessen sind)"""
import sys, time, urllib.request, urllib.parse, urllib.error, concurrent.futures as F
U = sys.argv[1]; bad = 0
def q(kopf={}, **k):
    r = urllib.request.Request(U, urllib.parse.urlencode(k).encode(), {'User-Agent': 'SuperHiredGuns', **kopf})
    try: return urllib.request.urlopen(r, timeout=15).read().decode()
    except urllib.error.HTTPError as e: return f'HTTP {e.code}'
def ok(n, b, x=''):
    global bad; bad += not b; print(('ok      ' if b else 'FEHLER  ') + n, '' if b else repr(x)[:300])
H4, H6, HL = '203.0.113.5:50001', '[2a00:1:2:3::5]:50001', '192.168.1.2:50001'; H = f'{H6},{H4},{HL}'; OUT = f'{H6},{H4}'
G = '198.51.100.7:40000,10.0.0.4:40000'; NEAR = '203.0.113.5:40001,192.168.1.9:40001'
t0 = time.time(); r = q(a='open', v='abc1', e=H); l = r.split('\n'); ms = (time.time() - t0) * 1000; ok('Code geholt', l[0] == 'OK' and len(l[1]) == 6 and l[1].isdigit() and len(l[2]) == 24, r); c, t = l[1], l[2]
ok('noch niemand da', q(a='wait', c=c, t=t, e=H) == 'OK\n'); ok('falscher Schluessel', q(a='wait', c=c, t='0' * 24, e=H) == 'NO code\n')
r = q(a='join', c=c, v='abc1', e=G); l = r.split('\n'); ok('Fremder Gast: nur die Internetadressen, nicht die im Heimnetz', l[0] == 'OK' and l[1].startswith('1 47') and len(l[1]) == 18 and l[2] == OUT, r); k = l[1].split()[1] if len(l) > 1 and ' ' in l[1] else ''
r = q(a='wait', c=c, t=t, e=H); ok('Gastgeber erfaehrt davon, gleicher Schluessel, ohne dessen Heimnetz', r == f'OK\n1 {k} 198.51.100.7:40000\n', r)
r = q(a='join', c=c, v='abc1', e=NEAR); ok('Gast am selben Anschluss: auch die im Heimnetz', r.split('\n')[2:3] == [H], r); r = q(a='wait', c=c, t=t, e=H); ok('und umgekehrt', r.split('\n')[2].endswith(NEAR), r)
ok('andere Fassung', q(a='join', c=c, v='abc2', e=G) == 'NO version\n'); ok('unbekannter Code', q(a='join', c='999999' if c != '999999' else '999998', v='abc1', e=G) == 'NO code\n')
r = q(a='join', c=c, v='abc1', e='1.2.3.4:80,abc,999.1.1.1:5000,[zz]:6000,8.8.8.8:53,<script>:1,127.0.0.1:5000,224.0.0.251:5353,0.0.0.0:5000,255.255.255.255:9999,169.254.1.1:5000,[::1]:5000,[ff02::1]:5000,[fe80::1]:5000'); ok('unsinnige Adressen', r == 'NO address\n', r)
ok('nur eine Adresse im Heimnetz', q(a='join', c=c, v='abc1', e='192.168.178.1:49152') == 'NO address\n'); ok('Unsinn als Aktion', q(a='x') == 'NO request\n'); ok('Zeilenende an der Aktion', q(a='open\n', v='abc1', e=H) == 'NO request\n'); ok('Unsinn als Code', q(a='join', c="1' OR 1", v='abc1', e=G) == 'NO request\n')
ok('Anfrage von einer fremden Webseite', q({'Origin': 'https://example.org'}, a='join', c=c, v='abc1', e=G) == 'NO request\n' and q({'Sec-Fetch-Site': 'cross-site'}, a='join', c=c, v='abc1', e=G) == 'NO request\n')
ok('alle da: Code gesperrt', q(a='wait', c=c, t=t, e=H, z='1').startswith('OK\n') and q(a='join', c=c, v='abc1', e=G) == 'NO full\n'); q(a='wait', c=c, t=t, e=H)
with F.ThreadPoolExecutor(6) as p: R = list(p.map(lambda i: q(a='join', c=c, v='abc1', e=f'198.51.100.{i}:4000{i}'), range(1, 5)))
ids = sorted(int(x.split('\n')[1].split()[0]) for x in R if x.startswith('OK')); r = q(a='wait', c=c, t=t, e=H); ok('vier gleichzeitig: hoechstens vier je Anschluss, keiner doppelt, keiner verloren', ids == [3, 4] and R.count('NO full\n') == 2 and r.count('\n') == 5, (ids, R, r))
for f in (f'daten/c_{c}.php', 'daten/salz.php', 'daten/', 'daten'):
    try: x = urllib.request.urlopen(U + f, timeout=10); ok('von aussen gesperrt: ' + f.replace(c, '...'), False, x.read())
    except urllib.error.HTTPError as e: ok(f'von aussen gesperrt ({e.code}): ' + f.replace(c, '...'), e.code in (403, 404), e.code)
x = urllib.request.urlopen(U, timeout=10); h = x.read().decode(); ok('Hinweisseite', 'SuperHiredGuns' in h and 'Deutsch' in h and 'text/html' in x.headers['Content-Type'], h[:80])
if 'lang' in sys.argv: time.sleep(23); r = q(a='wait', c=c, t=t, e=H); ok('Gaeste nach gut 20 Sekunden vergessen', r == 'OK\n', r)
ok('zurueckgeben mit falschem Schluessel', q(a='close', c=c, t='0' * 24) == 'OK\n' and q(a='wait', c=c, t=t, e=H).startswith('OK\n')); ok('zurueckgegeben: sofort weg', q(a='close', c=c, t=t) == 'OK\n' and q(a='wait', c=c, t=t, e=H) == 'NO code\n' and q(a='join', c=c, v='abc1', e=G) in ('NO code\n', 'NO slow\n'))
if 'slow' in sys.argv:
    n = [q(a='join', c='123456', v='abc1', e=G) for _ in range(16)]; ok('Durchprobieren wird gebremst', 'NO slow\n' in n, n)
print(f'Antwortzeit {ms:.0f} ms, {bad} Fehler')
