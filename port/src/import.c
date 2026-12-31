/* Takes the player's own copy of the Amiga game into the data folder of the port: the folder of the game installed on a hard disk (it holds "Hired Guns", "Maps", "Game"
 * and so on), the images of its five disks (ADF), or a ZIP with either of them in it. Nothing of the game is part of the port; this only copies what the player has. */
#include "import.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(p, mode) _mkdir(p)
#endif
FILE *data_open(const char *p);                                          /* data.c: capital letters do not matter */
enum { DISK = 901120 };
ImportWhy import_why; const char *import_skip;
static uint8_t s_have, s_hurt;                                           /* disks whose files are in the new folder, disks that were damaged */
static bool s_join;                                                      /* putting the game together from disks in several places: a disk that is there already is not read again */

static bool isdir(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }
static bool isfile(const char *p) { FILE *f = data_open(p); if (f) fclose(f); return f != NULL; }
static bool ends(const char *s, const char *e) { const size_t n = strlen(s), k = strlen(e); return n >= k && !strcasecmp(s + n - k, e); }
static void mkdirs(const char *path)
{
    char t[1100];
    snprintf(t, sizeof t, "%s", path);
    for (char *p = t + 1; *p; p++) if (*p == '/') { *p = 0; if (!isdir(t)) mkdir(t, 0775); *p = '/'; }
    if (!isdir(t)) mkdir(t, 0775);
}
static const char *const PART[] = { "Hired Guns", "Atmos", "ChSelect", "CharactersGfx", "Front", "Game", "Languages", "Maps", "MonstersGfx", "Static", "Styles", "World" };
enum { PARTS = sizeof PART / sizeof *PART };
static bool wanted(const char *n)                                        /* the first part of a path inside the game folder: what the port reads; not the tools, notes and icons of the Amiga */
{
    size_t k = strcspn(n, "/");
    for (int i = 0; i < PARTS; i++) if (strlen(PART[i]) == k && !strncasecmp(n, PART[i], k)) return true;
    return false;
}
bool import_ok(const char *dir)
{
    static const char *NEED[] = { "Hired Guns", "Maps/01.map", "Maps/21.map", "Game/Misc.gfx", "Game/GameFast.dat", "Game/GameChip.dat", "ChSelect/Characters.dat", "World/Locations.dat", "Front/Outro.dat", "Front/Death.dat" };       /* from every one of the five disks */
    char p[1100];
    for (size_t i = 0; i < sizeof NEED / sizeof *NEED; i++) { snprintf(p, sizeof p, "%s/%s", dir, NEED[i]); if (!isfile(p)) return false; }
    return true;
}
static int count(const char *dir, const char *part)
{
    char p[1100]; snprintf(p, sizeof p, "%s/%s", dir, part); DIR *d = opendir(p); int n = 0;
    if (!d) return 0;
    for (struct dirent *e; (e = readdir(d));) n += e->d_name[0] != '.';
    closedir(d); return n;
}
static bool whole(const char *dir) { return import_ok(dir) && count(dir, "Maps") >= 41 && count(dir, "Styles") >= 5 && count(dir, "Static") >= 19 && count(dir, "MonstersGfx") >= 19 && count(dir, "CharactersGfx") >= 12; }        /* all five disks */
static bool every(const char *dst) { return whole(dst) && !(s_hurt & ~s_have); }        /* from disks: a damaged one never passes, even if hardly anything is missing */
void import_clear(const char *dst)                                       /* only what import.c itself puts there, two levels deep */
{
    s_have = s_hurt = 0;
    char p[1100], q[1400];
    for (int i = 0; i < PARTS; i++) {
        snprintf(p, sizeof p, "%s/%s", dst, PART[i]);
        DIR *d = opendir(p);
        if (!d) { remove(p); continue; }
        for (struct dirent *e; (e = readdir(d));) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) { snprintf(q, sizeof q, "%s/%s", p, e->d_name); if (!isdir(q)) remove(q); }
        closedir(d); rmdir(p);
    }
    rmdir(dst);
}
bool import_settle(const char *dst, const char *data)
{
    char old[1200];
    if (!import_ok(dst)) return false;
    if (rename(dst, data) == 0) return true;
    snprintf(old, sizeof old, "%s.alt%ld", data, (long)time(NULL));      /* an incomplete folder is kept beside it */
    if (rename(data, old) == 0 && rename(dst, data) == 0) return true;
    import_why.unwritable = true; return false;
}
static bool copyfile(const char *a, const char *b)
{
    static char buf[65536];
    FILE *f = fopen(a, "rb"), *g = f ? fopen(b, "wb") : NULL; size_t n; bool ok = g != NULL;
    bool out = f && !g;
    while (ok && (n = fread(buf, 1, sizeof buf, f)) > 0) { ok = fwrite(buf, 1, n, g) == n; out |= !ok; }
    if (f) { ok = ok && !ferror(f); fclose(f); }
    if (g && fclose(g)) { ok = false; out = true; }
    import_why.unwritable |= out;
    return ok;
}
static bool store(const char *dst, const char *name, const uint8_t *b, size_t n)
{
    char d[1300]; snprintf(d, sizeof d, "%s/%s", dst, name); char *s = strrchr(d, '/');
    *s = 0; mkdirs(d); *s = '/';
    FILE *o = fopen(d, "wb"); bool ok = o && fwrite(b, 1, n, o) == n;
    if (o) ok = !fclose(o) && ok;
    import_why.unwritable |= !ok;
    return ok;
}
static bool copytree(const char *a, const char *b, int depth)
{
    DIR *d = opendir(a); bool ok = true;
    if (!d) return false;
    mkdirs(b);
    for (struct dirent *e; (e = readdir(d));) {
        if (e->d_name[0] == '.' || (!depth && !wanted(e->d_name))) continue;
        char s[1100], t[1100];
        snprintf(s, sizeof s, "%s/%s", a, e->d_name); snprintf(t, sizeof t, "%s/%s", b, e->d_name);
        if (isdir(s)) ok = (depth < 1 ? copytree(s, t, depth + 1) : true) && ok; else ok = copyfile(s, t) && ok;
    }
    closedir(d);
    return ok;
}
static bool folder(const char *root, const char *dst) { import_clear(dst); return copytree(root, dst, 0) && import_ok(dst); }

/* ---- disk images: the disks of the game are ordinary AmigaDOS disks, old or fast file system ---- */
static uint32_t b32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
typedef struct { const uint8_t *d; uint32_t n; bool ffs; const char *dst; int files; bool bad; uint32_t sum; uint8_t seen[DISK * 2 / 512 / 8]; } Adf;        /* n = blocks; sum = bytes taken out; seen = blocks that were a file or folder */
static bool sound(const uint8_t *b) { uint32_t s = 0; for (int i = 0; i < 512; i += 4) s += b32(b + i); return s == 0; }        /* every block that describes something carries a checksum, on old file systems the data too */
static void adf_file(Adf *a, uint32_t head, const char *name)
{
    const uint8_t *h = a->d + head * 512; const uint32_t size = b32(h + 324); uint32_t got = 0;
    uint8_t *o = size <= DISK ? malloc(size + 512) : NULL;
    if (!o) { a->bad = true; return; }
    for (uint32_t at = head, guard = 0; at && at < a->n && got < size && guard < a->n; at = b32(h + 504), guard++) {
        h = a->d + at * 512;
        if (!sound(h)) break;
        for (int i = 0; i < 72 && got < size; i++) {
            const uint32_t b = b32(h + 308 - 4 * i);
            if (!b || b >= a->n) break;
            const uint8_t *q = a->d + b * 512; uint32_t k = a->ffs ? 512 : b32(q + 12);
            if (!a->ffs) { if (k > 488 || !sound(q)) { a->bad = true; break; } q += 24; }
            if (k > size - got) k = size - got;
            memcpy(o + got, q, k); got += k;
        }
    }
    a->sum += size;
    if (got == size && !a->bad && a->sum <= a->n * 512 && store(a->dst, name, o, size)) a->files++; else a->bad = true;
    free(o);
}
static void adf_dir(Adf *a, uint32_t block, const char *pre)
{
    for (int i = 0; i < 72; i++) for (uint32_t b = b32(a->d + block * 512 + 24 + 4 * i), guard = 0; b && b < a->n && guard < a->n; b = b32(a->d + b * 512 + 496), guard++) {
        const uint8_t *h = a->d + b * 512; const uint32_t type = b32(h + 508); char name[90];
        if (a->seen[b >> 3] >> (b & 7) & 1 || !sound(h)) { a->bad = true; break; }                       /* damaged, or a chain that leads back into itself */
        a->seen[b >> 3] |= 1 << (b & 7);
        int k = h[432] > 30 ? 30 : h[432]; bool ok = k > 0;
        for (int c = 0; c < k; c++) ok &= h[433 + c] >= 32 && !strchr("/\\:*?\"<>|", h[433 + c]);
        if (!ok || h[433] == '.') continue;
        snprintf(name, sizeof name, "%s%.*s", pre, k, (const char *)h + 433);
        if (!*pre && !wanted(name)) continue;
        if (type == 2 && !*pre) { strcat(name, "/"); adf_dir(a, b, name); }
        else if (type == 0xFFFFFFFDu) adf_file(a, b, name);
    }
}
static bool adf_take(const uint8_t *d, size_t n, const char *dst)         /* one disk; true = belongs to this game and all of it was read */
{
    const uint32_t root = n < DISK ? DISK / 1024 : (uint32_t)(n / 1024); const uint8_t *r = d + root * 512;                       /* the middle of the disk holds its name */
    if (n < (root + 1) * 512 || b32(r) != 2 || b32(r + 508) != 1 || r[432] < 10 || strncasecmp((const char *)r + 433, "Hired Guns", 10)) { import_why.alien = true; return false; }
    const int no = r[432] >= 17 ? r[433 + 16] - '1' : -1; const uint8_t bit = no >= 0 && no < 5 ? 1 << no : 0;                      /* "Hired Guns Disk 3" */
    if (s_join && (import_why.good & bit)) return true;
    Adf a = { d, (uint32_t)(n / 512), d[3] & 1, dst, 0, n < DISK || memcmp(d, "DOS", 3) || d[3] > 7 || !sound(r) };
    if (!a.bad) adf_dir(&a, root, "");
    const bool ok = a.files && !a.bad;
    if (ok) { import_why.good |= bit; s_have |= bit; } else { import_why.bad |= bit; s_hurt |= bit ? bit : 128; }
    return ok;
}
static bool adf_load(const char *file, const char *dst)
{
    FILE *f = fopen(file, "rb"); uint8_t *b = malloc(DISK * 2 + 1); bool ok = false; uint8_t name[80] = { 0 };
    const long len = f && !fseek(f, 0, SEEK_END) ? ftell(f) : 0, at = (len == DISK * 2 ? DISK : DISK / 2) + 432;                 /* first the name only: a folder may hold thousands of other disks */
    if (f && b && len) {
        if ((len > DISK && len != DISK * 2) || fseek(f, at, SEEK_SET) || fread(name, 1, sizeof name, f) != sizeof name || strncasecmp((const char *)name + 1, "Hired Guns", 10)) import_why.alien = true;
        else { rewind(f); const size_t n = fread(b, 1, DISK * 2 + 1, f); ok = adf_take(b, n, dst); }
    }
    if (f) fclose(f);
    free(b); return ok;
}

/* ---- ZIP: central directory, stored and deflated entries ---- */
static unsigned u16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint8_t *entry(FILE *f, const uint8_t *e, uint32_t *size)
{
    const int method = (int)u16(e + 10); const uint32_t cs = u32(e + 20), us = u32(e + 24), at = u32(e + 42);
    uint8_t h[30]; bool ok;
    if (cs > 64u << 20 || us > 64u << 20 || fseek(f, (long)at, SEEK_SET) || fread(h, 1, 30, f) != 30 || u32(h) != 0x04034B50) return NULL;
    if (fseek(f, (long)(at + 30 + u16(h + 26) + u16(h + 28)), SEEK_SET)) return NULL;
    uint8_t *a = malloc(cs + 1), *b = malloc(us + 1);
    ok = a && b && fread(a, 1, cs, f) == cs;
    if (ok && method == 0) { ok = us == cs; if (ok) memcpy(b, a, us); }
    else if (ok && method == 8) {
        z_stream z; memset(&z, 0, sizeof z); z.next_in = a; z.avail_in = cs; z.next_out = b; z.avail_out = us;
        ok = inflateInit2(&z, -MAX_WBITS) == Z_OK;
        if (ok) { int r = inflate(&z, Z_FINISH); ok = r == Z_STREAM_END && z.total_out == us; inflateEnd(&z); }
    } else ok = false;
    free(a); *size = us;
    ok = ok && crc32(0, b, us) == u32(e + 16);
    if (!ok) { free(b); b = NULL; }
    return b;
}
static int zip_take(const char *zip, const char *dst)                     /* 1 = the whole folder was in it, 2 = disks of the game, perhaps not all, 0 = nothing */
{
    FILE *f = fopen(zip, "rb"); int got = 0;
    if (!f) return 0;
    long len = fseek(f, 0, SEEK_END) ? -1 : ftell(f), tail = len < 66000 ? len : 66000;
    uint8_t *t = malloc(tail > 0 ? tail : 1), *c = NULL; long e = -1;
    if (len > 22 && t && !fseek(f, len - tail, SEEK_SET) && fread(t, 1, tail, f) == (size_t)tail)
        for (long i = tail - 22; i >= 0 && e < 0; i--) if (u32(t + i) == 0x06054B50) e = i;
    if (e >= 0) {
        uint32_t n = u16(t + e + 10), size = u32(t + e + 12), at = u32(t + e + 16);
        if (size < 16u << 20 && (c = malloc(size + 1)) && !fseek(f, (long)at, SEEK_SET) && fread(c, 1, size, f) == size) {
            char pre[600] = "\1", name[600];
            for (int pass = 0; pass < (s_join ? 1 : 2); pass++) {                                /* first find the folder inside, then take it out */
                bool ok = pass && pre[0] != 1; int files = 0;
                if (ok) import_clear(dst);
                for (uint32_t i = 0, o = 0; i < n && o + 46 <= size; i++) {
                    const uint8_t *q = c + o; uint32_t nl = u16(q + 28), step = 46 + nl + u16(q + 30) + u16(q + 32), us; uint8_t *b;
                    if (u32(q) != 0x02014B50 || o + step > size) break;
                    o += step;
                    if (!nl || nl >= sizeof name) continue;
                    memcpy(name, q + 46, nl); name[nl] = 0;
                    for (char *p = name; *p; p++) if (*p == '\\') *p = '/';
                    if (!pass) {
                        if (ends(name, "Maps/01.map")) { size_t k = nl - strlen("Maps/01.map"); memcpy(pre, name, k); pre[k] = 0; }
                        else if (ends(name, ".adf") && u32(q + 24) <= DISK) { if ((b = entry(f, q, &us))) { if (adf_take(b, us, dst)) got = 2; free(b); } else import_why.torn = true; }
                        continue;
                    }
                    size_t k = strlen(pre);
                    if (!ok || strncmp(name, pre, k) || !wanted(name + k) || name[nl - 1] == '/' || strstr(name, "..")) continue;
                    b = entry(f, q, &us); import_why.torn |= !b; ok = b && store(dst, name + k, b, us); free(b); files++;
                }
                if (pass && ok && files > 40) got = 1;
            }
        }
    }
    free(t); free(c); fclose(f);
    return got;
}
bool import_zip(const char *zip, const char *dst) { import_clear(dst); const int k = zip_take(zip, dst); return k == 1 ? import_ok(dst) : k == 2 && every(dst); }
static bool image(const char *n) { return ends(n, ".adf") || ends(n, ".zip"); }
static bool above(char *p) { for (char *q = p; *q; q++) if (*q == '\\') *q = '/'; char *s = strrchr(p, '/'); if (!s || s == p) return false; *s = 0; return true; }        /* the folder something lies in */
static bool deeper(const char *p, const char *name, const char *dst, int depth) { return name[0] != '.' && !(depth > 1 && !strcmp(name, "Android")) && strcmp(p, dst) && strncmp(name, "daten.alt", 9) && !(import_skip && !strcmp(p, import_skip)) && isdir(p); }
/* one place that holds everything: a folder of the installed game, a ZIP with it, or all disks side by side */
static bool search(const char *root, const char *dst, int depth)
{
    if (import_ok(root)) return folder(root, dst);
    DIR *d = opendir(root); bool got = false; int disks = 0; char p[1100];
    if (!d) return false;
    for (struct dirent *e; !got && (e = readdir(d));) {                   /* disks lie side by side, each in a file or in a ZIP of its own */
        snprintf(p, sizeof p, "%s/%s", root, e->d_name);
        if (e->d_name[0] == '.' || !image(e->d_name)) continue;
        if (!disks) import_clear(dst);
        if (ends(e->d_name, ".adf")) disks += adf_load(p, dst);
        else { const int k = zip_take(p, dst); got = k == 1 && import_ok(dst); disks += k == 2; }
    }
    closedir(d);
    if (got || (disks && every(dst))) return true;
    if (disks) import_clear(dst);
    if (depth <= 0 || !(d = opendir(root))) return false;
    for (struct dirent *e; !got && (e = readdir(d));) { snprintf(p, sizeof p, "%s/%s", root, e->d_name); if (deeper(p, e->d_name, dst, depth)) got = search(p, dst, depth - 1); }
    closedir(d);
    return got;
}
/* only if there was none: the disks one by one, wherever they are */
static void gather(const char *p, const char *dst, int depth)
{
    char q[1100]; DIR *d;
    if (import_why.good == 31) return;
    if (ends(p, ".adf") && !isdir(p)) { adf_load(p, dst); return; }
    if (ends(p, ".zip") && !isdir(p)) { zip_take(p, dst); return; }
    if (depth < 0 || !(d = opendir(p))) return;
    for (struct dirent *e; (e = readdir(d));) { snprintf(q, sizeof q, "%s/%s", p, e->d_name); if (e->d_name[0] != '.' && (image(e->d_name) || (depth > 0 && deeper(q, e->d_name, dst, depth)))) gather(q, dst, isdir(q) ? depth - 1 : 0); }
    closedir(d);
}
static bool join(const char *const *place, int n, int depth, const char *dst)
{
    const uint8_t before = import_why.good; char p[1100], last[1100] = "";
    if (!before && !import_why.bad) return false;
    import_clear(dst); import_why.good = 0; s_join = true;
    for (int i = 0; i < n; i++) gather(place[i], dst, depth);
    for (int i = 0; i < n; i++) {                                         /* one disk of several was chosen: the others may lie beside it */
        snprintf(p, sizeof p, "%s", place[i]);
        if (isdir(place[i]) || !image(place[i]) || !above(p) || !strcmp(p, last)) continue;
        snprintf(last, sizeof last, "%s", p); gather(p, dst, 0);
    }
    s_join = false; const bool ok = every(dst);
    if (__builtin_popcount(import_why.good) < __builtin_popcount(before)) import_why.good = before;
    import_why.bad &= ~import_why.good;
    if (!ok) import_clear(dst);
    return ok;
}
bool import_files(const char *const *file, int n, const char *dst)
{
    static const char *const PACKED[] = { ".lha", ".lzh", ".lzx", ".rar", ".7z", ".gz", ".adz", ".dms", ".ipf", ".hdf", ".iso", ".cue", ".bin", ".chd", ".tar" };
    int disks = 0; bool packed = false, dirs = false; char p[1100];
    import_clear(dst); memset(&import_why, 0, sizeof import_why);
    for (int i = 0; i < n; i++) {
        for (size_t k = 0; k < sizeof PACKED / sizeof *PACKED; k++) packed |= ends(file[i], PACKED[k]);
        if (isdir(file[i])) dirs = true;
        else if (ends(file[i], ".adf")) disks += adf_load(file[i], dst);
        else if (ends(file[i], ".zip")) { const int k = zip_take(file[i], dst); if (k == 1 && import_ok(dst)) return true; disks += k == 2; }
    }
    if (disks && every(dst)) return true;
    const bool alien = import_why.alien, torn = import_why.torn;                                  /* what else lies in the folder says nothing about the choice */
    for (int i = 0; i < n; i++) if (isdir(file[i]) && search(file[i], dst, 2)) return true;
    for (int i = 0; i < n; i++) {                                         /* any file of the installed game: its folder, or the one above */
        if (isdir(file[i]) || image(file[i])) continue;
        snprintf(p, sizeof p, "%s", file[i]);
        for (int up = 0; up < 2 && above(p); up++) if (search(p, dst, 0)) return true;
    }
    if (join(file, n, 2, dst)) return true;
    import_why.packed = packed; import_why.bad &= ~import_why.good; if (!dirs) { import_why.alien = alien; import_why.torn = torn; }
    return false;
}
bool import_search(const char *root, const char *dst, int depth) { return search(root, dst, depth) || join(&root, 1, depth, dst); }
