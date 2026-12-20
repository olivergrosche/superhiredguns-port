<?php
/* SuperHiredGuns: introduces machines that want to play together across the internet. Nothing of the game itself passes through here.
 * Put this folder on any web server with PHP 7.2 or newer. It writes into the folder "daten" beside it (made by itself).
 *
 *   a=open  e=<addresses> v=<version>                the host wants a code          -> OK, code, token
 *   a=wait  c=<code> t=<token> e=<addresses> [z=1]   the host asks who has come     -> OK, then one line per guest: number key addresses     (z=1: all places taken, let nobody in)
 *   a=close c=<code> t=<token>                       the host is done: everything about the code is deleted at once
 *   a=join  c=<code> e=<addresses> v=<version>       a guest brings a code          -> OK, number key, addresses of the host
 * Anything else: NO <reason>. All by POST, plain text. A plain visit shows what is stored and why.
 *
 * Kept: the code (as a hash), the addresses and the time. The host deletes them when the game is closed; if it vanishes without a word, the next request of anybody does, two minutes later.
 * A guest's addresses go after 20 seconds. Against guessing, requests are counted per address, under a hash with a random salt. No log, no cookies.
 * The number of files is limited (COUNTERS + CODES_MAX + 3), so nobody can fill the web space. */
declare(strict_types=1);
ini_set('display_errors', '0');
const HOST_GONE = 30;                           /* seconds without a sign of the host: the code is no longer valid */
const KEEP = 120;                               /* seconds until everything about it is deleted */
const GUEST_NEWS = 20;                          /* seconds a guest is announced to the host, then forgotten */
const GUESTS_MAX = 8;                           /* guests announced at the same time */
const GUESTS_EACH = 4;                          /* of these from one connection, so one person cannot take all places */
const CODES_MAX = 500;                          /* open games at the same time */
const COUNTERS = 64;                            /* files for counting requests */
const COUNTED = 400;                            /* addresses per such file and minute, more have to wait */
const LIMITS = ['open' => [12, 60], 'join' => [12, 60], 'wait' => [90, 60], 'close' => [20, 60], 'wrong' => [40, 3600], 'wrong all' => [240, 60]];      /* requests per address and seconds; "wrong" = codes that do not exist, "wrong all" = those of everybody together, then joining pauses until the minute is over */
const LOCK = '<?php exit; ?>';                  /* at the head of every file: whoever asks the web server for one gets nothing */

$dir = __DIR__ . '/daten';

function out(string $t): void { header('Content-Length: ' . strlen($t)); echo $t; exit; }
function no(string $why): void { out("NO $why\n"); }
function field(string $n, string $pattern): string { $v = $_POST[$n] ?? ''; if (!is_string($v) || !preg_match($pattern, $v)) no('request'); return $v; }
/* "1.2.3.4:5" or "[2001:db8::1]:5", separated by commas. Only real addresses get through, at most one of each kind: 6 = internet (IPv6), 4 = internet (IPv4), h = network at home */
function addresses(): array
{
    $v = $_POST['e'] ?? ''; if (!is_string($v) || strlen($v) > 400) no('request');
    $o = [];
    foreach (array_slice(explode(',', $v), 0, 8) as $a) {
        if (!preg_match('/^(?:(\d{1,3}(?:\.\d{1,3}){3})|\[([0-9a-fA-F:.]{2,45})\]):(\d{1,5})$/D', $a, $m)) continue;
        $p = (int)$m[3]; $six = $m[1] === ''; $ip = $six ? $m[2] : $m[1]; if ($p < 1024 || $p > 65535) continue;
        $flag = $six ? FILTER_FLAG_IPV6 : FILTER_FLAG_IPV4; $open = FILTER_FLAG_NO_PRIV_RANGE | FILTER_FLAG_NO_RES_RANGE;
        if (filter_var($ip, FILTER_VALIDATE_IP, $flag | $open) !== false && ($six ? (ord((string)inet_pton($ip)) & 0xE0) === 0x20 : (int)$ip < 224)) $kind = $six ? '6' : '4';
        elseif (!$six && filter_var($ip, FILTER_VALIDATE_IP, $flag | FILTER_FLAG_NO_RES_RANGE) !== false && filter_var($ip, FILTER_VALIDATE_IP, $flag | FILTER_FLAG_NO_PRIV_RANGE) === false) $kind = 'h';
        else continue;                          /* loopback, multicast and the like */
        if (!isset($o[$kind])) $o[$kind] = ($six ? "[$ip]" : $ip) . ":$p";
    }
    if (!isset($o['4']) && !isset($o['6'])) no('address');      /* the game always knows at least one on the internet */
    return $o;
}
/* the addresses $of for somebody with the addresses $for: the one in the network at home only if both name the same internet address, as machines behind one connection do */
function shown(array $of, array $for): string
{
    $ip = function (array $x, string $k): string { $a = $x[$k] ?? ''; $a = trim(substr($a, 0, (int)strrpos($a, ':')), '[]'); return $k === '6' && $a !== '' ? substr((string)@inet_pton($a), 0, 8) : $a; };
    $same = ($ip($of, '4') !== '' && $ip($of, '4') === $ip($for, '4')) || ($ip($of, '6') !== '' && $ip($of, '6') === $ip($for, '6'));
    $l = []; foreach (['6', '4', 'h'] as $k) if (isset($of[$k]) && ($k !== 'h' || $same)) $l[] = $of[$k];
    return implode(',', $l);
}
/* reads a file, lets $f change it, writes it back; nobody else gets in between. $f returns null to leave the file alone */
function change(string $file, callable $f, bool $create = false)
{
    $h = @fopen($file, $create ? 'c+' : 'r+'); if (!$h) return null;
    flock($h, LOCK_EX); $s = stream_get_contents($h); $d = $s === '' || $s === false ? [] : json_decode(substr($s, strlen(LOCK)), true); if (!is_array($d)) $d = [];
    $r = $f($d);
    if ($r !== null) { $t = LOCK . json_encode($d); rewind($h); ftruncate($h, 0); fwrite($h, $t); fflush($h); }
    flock($h, LOCK_UN); fclose($h); return $r;
}
function salt(string $dir): string
{
    static $s = null; if ($s !== null) return $s;
    $s = change("$dir/salz.php", function (&$d) { if (!isset($d['salz'])) $d = ['salz' => bin2hex(random_bytes(16))]; return $d['salz']; }, true);
    if (!is_string($s)) no('server');
    return $s;
}
function codefile(string $dir, string $c): string { return "$dir/c_" . substr(hash_hmac('sha256', "code $c", salt($dir)), 0, 32) . '.php'; }        /* the name does not tell the code */
/* counts one more under $who ($add = 0: only looks); true = too many */
function many(string $dir, string $who, array $limit, int $add = 1): bool
{
    $k = hash_hmac('sha256', $who, salt($dir)); $file = sprintf('%s/z_%02d.php', $dir, hexdec(substr($k, 0, 6)) % COUNTERS); $k = substr($k, 6, 20); $now = time();
    [$max, $seconds] = $limit;
    $n = change($file, function (&$d) use ($k, $now, $seconds, $add) {
        foreach ($d as $q => $x) if (!is_array($x) || $x[1] <= $now) unset($d[$q]);
        if (!isset($d[$k])) { if (!$add) return 0; if (count($d) >= COUNTED) return PHP_INT_MAX; $d[$k] = [0, $now + $seconds]; }
        return $d[$k][0] += $add;
    }, true);
    if ($n === null) no('server');
    return $add ? $n > $max : $n >= $max;
}
function visitor(): string { $ip = $_SERVER['REMOTE_ADDR'] ?? ''; $b = @inet_pton($ip); if ($b !== false && strlen($b) === 16) $ip = bin2hex(substr($b, 0, 12) === str_repeat("\0", 10) . "\xff\xff" ? substr($b, 12) : substr($b, 0, 6)); return $ip; }      /* IPv6: the first 48 bits, which one customer can have for himself; ::ffff:1.2.3.4 is IPv4 */
function clean(string $dir): int                /* returns how many games are left */
{
    $n = 0; $now = time();
    foreach (glob("$dir/c_*.php") ?: [] as $f) if ($now - (int)@filemtime($f) > KEEP) @unlink($f); else $n++;
    foreach (glob("$dir/z_*.php") ?: [] as $f) if ($now - (int)@filemtime($f) > 3600) @unlink($f);
    return $n;
}

header('Cache-Control: no-store'); header('X-Content-Type-Options: nosniff'); header('X-Robots-Tag: noindex');
if (($_SERVER['REQUEST_METHOD'] ?? '') !== 'POST') {
    if (is_dir($dir)) clean($dir);
    header('Content-Type: text/html; charset=utf-8'); header("Content-Security-Policy: default-src 'none'; style-src 'unsafe-inline'"); out((string)@file_get_contents(__DIR__ . '/hinweis.html') ?: "SuperHiredGuns\n");
}
header('Content-Type: text/plain; charset=utf-8');
if (isset($_SERVER['HTTP_ORIGIN']) || isset($_SERVER['HTTP_SEC_FETCH_SITE'])) no('request');      /* the game sends neither: no web page shall use its visitors for guessing */
if (!is_dir($dir) && !@mkdir($dir, 0700) && !is_dir($dir)) no('server');
if (!is_file("$dir/.htaccess")) { @file_put_contents("$dir/.htaccess", "Require all denied\n"); @file_put_contents("$dir/index.html", ""); }
$a = field('a', '/^(open|wait|join|close)$/D'); $who = visitor();
if (many($dir, "$a $who", LIMITS[$a])) no('slow');

if ($a === 'open') {
    $e = addresses(); $v = field('v', '/^[0-9a-f]{1,16}$/D'); if (clean($dir) >= CODES_MAX) no('slow');
    for ($k = 0; $k < 40; $k++) {
        $c = (string)random_int(100000, 999999); $h = @fopen(codefile($dir, $c), 'x'); if (!$h) continue;       /* taken already */
        $t = bin2hex(random_bytes(12)); fwrite($h, LOCK . json_encode(['t' => $t, 'v' => $v, 'e' => $e, 'seen' => time(), 'n' => 0, 'z' => false, 'g' => []])); fclose($h);
        out("OK\n$c\n$t\n");
    }
    no('server');
}
$c = field('c', '/^[1-9]\d{5}$/D'); $file = codefile($dir, $c);
if ($a === 'close') {
    $t = field('t', '/^[0-9a-f]{24}$/D');
    $mine = change($file, function (&$d) use ($t) { if (!isset($d['t']) || !hash_equals($d['t'], $t)) return null; $d = []; return true; });
    if ($mine) @unlink($file);
    clean($dir); out("OK\n");
}
$e = addresses();
if ($a === 'wait') {
    $t = field('t', '/^[0-9a-f]{24}$/D'); $z = ($_POST['z'] ?? '') === '1';
    $r = change($file, function (&$d) use ($t, $e, $z) {
        if (!isset($d['t']) || !hash_equals($d['t'], $t) || time() - $d['seen'] > KEEP) return null;
        $d['seen'] = time(); $d['e'] = $e; $d['z'] = $z; $l = '';
        $d['g'] = array_values(array_filter($d['g'], function ($g) { return time() - $g['at'] <= GUEST_NEWS; }));
        foreach ($d['g'] as $g) $l .= $g['id'] . ' ' . $g['k'] . ' ' . shown($g['e'], $e) . "\n";
        return "OK\n$l";
    });
    clean($dir);
    $r === null ? no('code') : out($r);
}
$v = field('v', '/^[0-9a-f]{1,16}$/D');
if (many($dir, "wrong $who", LIMITS['wrong'], 0) || many($dir, 'wrong all', LIMITS['wrong all'], 0)) no('slow');
$w = substr(hash_hmac('sha256', "guest $who", salt($dir)), 0, 16);
$r = change($file, function (&$d) use ($v, $e, $w) {
    if (!isset($d['t']) || time() - $d['seen'] > HOST_GONE) return null;
    if ($d['v'] !== $v) return "NO version\n";
    $d['g'] = array_values(array_filter($d['g'], function ($g) { return time() - $g['at'] <= GUEST_NEWS; }));
    if ($d['z'] || count($d['g']) >= GUESTS_MAX || count(array_filter($d['g'], function ($g) use ($w) { return $g['w'] === $w; })) >= GUESTS_EACH) return "NO full\n";
    $k = '47' . bin2hex(random_bytes(7)); $id = ++$d['n']; $d['g'][] = ['id' => $id, 'k' => $k, 'e' => $e, 'w' => $w, 'at' => time()];
    return "OK\n$id $k\n" . shown($d['e'], $e) . "\n";
});
clean($dir);
if ($r !== null) out($r);
many($dir, "wrong $who", LIMITS['wrong']); many($dir, 'wrong all', LIMITS['wrong all']); no('code');
