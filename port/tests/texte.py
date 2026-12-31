"""Are all texts of the port there in both languages?  python tests/texte.py
Every text in the sources that looks like one for the player must stand in src/text.c; nothing in there may be left over, twice, or have other places for numbers than its partner."""
import re, os, sys
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
LIT = r'"((?:[^"\\]|\\.)*)"'
t = open(R + '/src/text.c', encoding='utf-8').read(); t = t[t.index('TEXT[] = {'):t.index('const char *tr(')]
pairs = re.findall(r'\{\s*' + LIT + r',\s*' + LIT + r'\s*\}', t); de = [a for a, _ in pairs]; bad = 0
def fail(*a):
    global bad
    bad += 1; print(*a)
for d in sorted({x for x in de if de.count(x) > 1}): fail('doppelt:', d)
places = lambda s: re.findall(r'%[-+0-9.]*[a-z]', s)
D = dict(pairs)
for a, b in pairs:
    if places(a) != places(b): fail('andere Platzhalter:', a, '|', b)
    if a.count('\\t') != b.count('\\t'): fail('andere Spalten:', a, '|', b)
    if re.search('[äöüÄÖÜß]', b): fail('Umlaut im Englischen:', b)
    if D.get(b, b) != b: fail('englischer Text ist zugleich ein deutscher mit anderer Bedeutung:', b)
for a, b in re.findall(r'\{\s*' + LIT + r',\s*' + LIT + r'\s*\}', t[t.index('buttons for the fingers'):t.index('---- help')]):
    if max(len(a), len(b)) > 8: fail('zu lang fuer eine Fingertaste:', a, '|', b)
src = ''
for f in ('front.c', 'gen.c', 'main.c', 'orders.c', 'items.c', 'touch.c', 'win.c', 'world.c', 'data.c', 'gfx.c', 'sound.c', 'net.c', 'wan.c', 'sync.c', 'start.c', '../android/src/android.c'):
    s = open(R + '/src/' + f, encoding='utf-8').read()
    if f == 'main.c':                                            # without the self tests
        a = s.index('/* ---------------------------------------------------------------- self test with a virtual controller */'); s = s[:a] + s[s.index('bool start_run(SDL_Window *win'):]
        s = '\n'.join(z for z in s.split('\n') if 'printf(stderr' not in z and 'ARG("--shot")' not in z and 'TRY[]' not in z)
    if f == 'world.c': s = s[:s.index('#ifdef WORLDTEST')]
    if f == 'gen.c': s = re.sub(r'^\s*#\s*(?:pragma|include|define STR).*$', '', s, flags=re.M); s = '\n'.join(z for z in s.split('\n') if 'getenv(' not in z); s = re.sub(r'FAIL\("[^"]*"\)', '', s).replace('"23456789ABCDEFGHJKMNPQRSTUVWXYZ"', '')   # reasons for the self tests, letters of the code
    if f == 'items.c': s = s[:s.index('bool items_test')] if 'bool items_test' in s else s
    if f == 'start.c': s = '\n'.join(z for z in s.split('\n') if not re.search(r'#pragma|\*const [VF] =', z))
    s = re.sub(r'/\*.*?\*/', ' ', s, flags=re.S); s = re.sub(r'^\s*#\s*include.*$', '', s, flags=re.M); s = '\n'.join(z for z in s.split('\n') if not re.search(r'\bLOG\(|method\("|#version|(?<![ns])printf\(|prog\(&|strcmp\(av', z))
    src += s
# the building kit and the places: reasons for a failed attempt, names of rooms and of the parts of a mission are only for the authors. They are written without umlauts ("Fluegel zu nah") and are no
# sentences. Text for the player is what goes through tr() or g_err, and whatever looks like it: an umlaut, or a sentence of four words or more
AUTHORS = re.compile(r'\b(?:FAIL|bad|badat|whyat|b_beat|SAY_|getenv|fprintf\s*\(\s*stderr\s*,|printf|snprintf\s*\(\s*s_why\s*,\s*sizeof s_why\s*,)\s*\(?[^"();]*(?:' + LIT + r'[^"();]*)+')
def visible(s):
    out = set()
    for a in re.findall(r'\btr\s*\(([^;]*)', s) + re.findall(r'\bg_err\b([^;]*)', s): out |= set(re.findall(LIT, a))
    for x in re.findall(LIT, s):
        if re.search('[äöüÄÖÜß]', x) or (len(re.findall(r'[A-Za-z]+', x)) >= 4 and re.search(r'[.!?]$', x)): out.add(x)
    return out
seen_gen = 0
for f in sorted(os.listdir(R + '/src/gen')):
    if not f.endswith(('.c', '.h')): continue
    s = open(R + '/src/gen/' + f, encoding='utf-8').read(); seen_gen += 1
    s = re.sub(r'/\*.*?\*/', ' ', s, flags=re.S); s = re.sub(r'//.*', '', s); s = re.sub(r'^\s*#.*$', '', s, flags=re.M)
    for name in set(re.findall(r'\bb_beat\s*\(\s*(\w+)\s*\[', s)): s = re.sub(r'\b' + name + r'\s*\[[^=;]*=\s*\{[^;]*;', ' ', s)      # names of parts in a table
    src += ' '.join('"' + x + '"' for x in sorted(visible(AUTHORS.sub(' ', s))))
if not seen_gen: fail('src/gen ist leer')
lits = set(re.findall(LIT, src))
for d in de:
    if d not in lits: fail('unbenutzt:', d)
OK = re.compile(r'^(?:[A-Za-z]+/.*|.*\.(?:dat|ger|eng|pic|sav|gfx|map|font|neu|cpr|txt|zip)|[^A-Za-zäöüÄÖÜ]*|(?:[^A-Za-zäöüÄÖÜ]*%[-+0-9.]*l*[a-zX])+[^A-Za-zäöüÄÖÜ]*|P%d|[ABXY]|rb|wb|[rw]|--.*|u[A-Z]\w*(?:\[%d\])?|[äöüÄÖÜ]|/storage.*|%s(?:daten|spielstaende|\.alt%ld)|%dx%d|%d x %s|OpenGL %s: %\.200s|modus .*| ?taste .*|egl.*|\s*(?:\\[rn])+)$')
SAME = {'%.*s', '%s%02d_%d.png', '.adf', 'HG_STARTBILD', 'HG_PAD', 'erststart_', 'alle', '%s/daten', 'HG_ENDE', 'HG_NR', 'Datei defekt: Maps/01.map', '%s%d_%02d.png', ', \\r\\n', 'a=join&c=%s&v=%x&e=%s', 'a=open&v=%x&e=%s', 'a=wait&c=%s&t=%s&e=%s%s', 'a=close&c=%s&t=%s', 'a=open', 'OK %7s %31s', '&z=1', '/dev/urandom', 'POST %s HTTP/1.0\\r\\nHost: %s\\r\\nUser-Agent: SuperHiredGuns\\r\\nContent-Type: application/x-www-form-urlencoded\\r\\nContent-Length: %d\\r\\nConnection: close\\r\\n\\r\\n%s', '(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;', 'post', 'POST', 'HG_', 'HG_TREFF', 'HG_ADRESSE', ' sturz %d wasser %d', 'HG_PROBE', 'HG_DREH', 'HG_NAH', 'HG_HOCH', 'HG_STREU', 'HG_LEER', 'HG_STAND', 'HG_ZEIG', 'HG_TEAM', 'HG_STUN', 'HG_LEITUNG', 'HG_WELT', 'HTTP/1.', 'https://', 'http://', 'OK\\n', 'NO ', 'code', 'version', 'slow', 'full', 'Content-Type: application/x-www-form-urlencoded\\r\\n', 'stun.sipgate.net', 'stun.nextcloud.com', 'stun.cloudflare.com', 'Super', 'SuperHiredGuns', 'SUPERHIREDGUNS', 'WER1', 'KART', 'zuletzt', 'gespielt', 'Nano', 'START', 'START:', 'PAUSE:', 'F1', 'Space', 'English', 'Deutsch', 'SPRACHE: DEUTSCH', 'LANGUAGE: ENGLISH', 'LB  RB', 'X SHOTS', 'RNC\\1', 'ES 3', 'Framebuffer %d', 'HGW2', 'Hired Guns', 'IDAT', 'IEND', 'IHDR', 'SDL_AUDIODRIVER', 'SDL_WINDOW_ACTIVATE_WHEN_SHOWN', 'SDL_MAC_BACKGROUND_APP', '\\x89PNG\\r\\n\\x1a\\n', 'aaudio', 'de', 'dummy', 'figure checksum %02x', 'gl', 'hiredguns', 'libGLESv3.so', 'mitte', 'rechts', 'permonitorv2', 'test_', 'HG_OFFEN', 'HG_SUCHE', '_superhiredguns._tcp', 'HG_LAHM', 'HG_STARR', 'HG_HANDY', 'pixelwahl %d\\n', 'pixelwahl %d', ' pixelwahl %d', 'front_state() needs more room', 'HG_STILL', 'HG_NETZ', 'BODY', 'VHDR', 'MMD0',
        '%3d Felder, Ebenen %d-%d, angestossen %d, in der Wand %d', 'Figur %d kaputt: %.2f %.2f %.2f'}       # names of things and messages of tests
for x in sorted(lits - set(de) - SAME):
    if not OK.match(x): fail('ohne englischen Text:', x)
print(len(pairs), 'Texte,', bad, 'Fehler'); sys.exit(bad > 0)
