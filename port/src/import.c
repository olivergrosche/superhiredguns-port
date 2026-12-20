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
void import_clear(const char *dst)                                       /* only what import.c itself puts there, two levels deep */
{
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
    return rename(data, old) == 0 && rename(dst, data) == 0;
}
static bool copyfile(const char *a, const char *b)
{
    static char buf[65536];
    FILE *f = fopen(a, "rb"), *g = f ? fopen(b, "wb") : NULL; size_t n; bool ok = g != NULL;
    while (ok && (n = fread(buf, 1, sizeof buf, f)) > 0) ok = fwrite(buf, 1, n, g) == n;
    if (f) { ok = ok && !ferror(f); fclose(f); }
    if (g) ok = !fclose(g) && ok;
    return ok;
}
static bool store(const char *dst, const char *name, const uint8_t *b, size_t n)
{
    char d[1300]; snprintf(d, sizeof d, "%s/%s", dst, name); char *s = strrchr(d, '/');
    *s = 0; mkdirs(d); *s = '/';
    FILE *o = fopen(d, "wb"); bool ok = o && fwrite(b, 1, n, o) == n;
    if (o) ok = !fclose(o) && ok;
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
typedef struct { const uint8_t *d; uint32_t n; bool ffs; const char *dst; int files; bool bad; } Adf;        /* n = blocks */
static void adf_file(Adf *a, uint32_t head, const char *name)
{
    const uint8_t *h = a->d + head * 512; const uint32_t size = b32(h + 324); uint32_t got = 0;
    uint8_t *o = size <= DISK ? malloc(size + 512) : NULL;
    if (!o) { a->bad = true; return; }
    for (uint32_t at = head, guard = 0; at && at < a->n && got < size && guard < a->n; at = b32(h + 504), guard++) {
        h = a->d + at * 512;
        for (int i = 0; i < 72 && got < size; i++) {
            const uint32_t b = b32(h + 308 - 4 * i);
            if (!b || b >= a->n) break;
            const uint8_t *q = a->d + b * 512; uint32_t k = a->ffs ? 512 : b32(q + 12);
            if (!a->ffs) { if (k > 488) break; q += 24; }
            if (k > size - got) k = size - got;
            memcpy(o + got, q, k); got += k;
        }
    }
    if (got == size && store(a->dst, name, o, size)) a->files++; else a->bad = true;
    free(o);
}
static void adf_dir(Adf *a, uint32_t block, const char *pre)
{
    for (int i = 0; i < 72; i++) for (uint32_t b = b32(a->d + block * 512 + 24 + 4 * i), guard = 0; b && b < a->n && guard < a->n; b = b32(a->d + b * 512 + 496), guard++) {
        const uint8_t *h = a->d + b * 512; const uint32_t type = b32(h + 508); char name[90];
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
    if (n < DISK || memcmp(d, "DOS", 3) || d[3] > 7) return false;
    Adf a = { d, (uint32_t)(n / 512), d[3] & 1, dst, 0, false }; const uint32_t root = a.n / 2;
    const uint8_t *r = d + root * 512;
    if (b32(r) != 2 || b32(r + 508) != 1 || r[432] < 10 || strncasecmp((const char *)r + 433, "Hired Guns", 10)) return false;
    adf_dir(&a, root, "");
    return a.files && !a.bad;
}
static bool adf_load(const char *file, const char *dst)
{
    FILE *f = fopen(file, "rb"); uint8_t *b = malloc(DISK * 2 + 1); bool ok = false;
    if (f && b) { const size_t n = fread(b, 1, DISK * 2 + 1, f); ok = (n == DISK || n == DISK * 2) && adf_take(b, n, dst); }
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
            for (int pass = 0; pass < 2; pass++) {                                /* first find the folder inside, then take it out */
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
                        else if (ends(name, ".adf") && u32(q + 24) == DISK && (b = entry(f, q, &us))) { if (adf_take(b, us, dst)) got = 2; free(b); }
                        continue;
                    }
                    size_t k = strlen(pre);
                    if (!ok || strncmp(name, pre, k) || !wanted(name + k) || name[nl - 1] == '/' || strstr(name, "..")) continue;
                    b = entry(f, q, &us); ok = b && store(dst, name + k, b, us); free(b); files++;
                }
                if (pass && ok && files > 40) got = 1;
            }
        }
    }
    free(t); free(c); fclose(f);
    return got;
}
bool import_zip(const char *zip, const char *dst) { import_clear(dst); const int k = zip_take(zip, dst); return k == 1 ? import_ok(dst) : k == 2 && whole(dst); }
bool import_files(const char *const *file, int n, const char *dst)
{
    int disks = 0;
    import_clear(dst);
    for (int i = 0; i < n; i++) {
        if (ends(file[i], ".adf")) disks += adf_load(file[i], dst);
        else if (ends(file[i], ".zip")) { const int k = zip_take(file[i], dst); if (k == 1 && import_ok(dst)) return true; disks += k == 2; }
    }
    if (disks && whole(dst)) return true;
    for (int i = 0; i < n; i++) if (isdir(file[i]) && import_search(file[i], dst, 2)) return true;
    for (int i = 0; i < n; i++) {                                         /* one disk of several, or a file of the installed game: look around it */
        char p[1100]; snprintf(p, sizeof p, "%s", file[i]);
        for (char *q = p; *q; q++) if (*q == '\\') *q = '/';
        for (int up = 0; up < 2; up++) { char *s = strrchr(p, '/'); if (!s) break; *s = 0; if (import_search(p, dst, 0)) return true; }
    }
    return false;
}
bool import_search(const char *root, const char *dst, int depth)
{
    if (import_ok(root)) return folder(root, dst);
    DIR *d = opendir(root); bool got = false; int disks = 0; char p[1100];
    if (!d) return false;
    for (struct dirent *e; !got && (e = readdir(d));) {                   /* disks lie side by side, each in a file or in a ZIP of its own */
        snprintf(p, sizeof p, "%s/%s", root, e->d_name);
        const bool adf = ends(e->d_name, ".adf"), zip = ends(e->d_name, ".zip");
        if (e->d_name[0] == '.' || (!adf && !zip)) continue;
        if (!disks) import_clear(dst);
        if (adf) disks += adf_load(p, dst);
        else { const int k = zip_take(p, dst); got = k == 1 && import_ok(dst); disks += k == 2; }
    }
    closedir(d);
    if (got || (disks && whole(dst))) return true;
    if (disks) import_clear(dst);
    if (depth <= 0 || !(d = opendir(root))) return false;
    for (struct dirent *e; !got && (e = readdir(d));) {
        if (e->d_name[0] == '.' || (depth > 1 && !strcmp(e->d_name, "Android"))) continue;
        snprintf(p, sizeof p, "%s/%s", root, e->d_name);
        if (strcmp(p, dst) && isdir(p)) got = import_search(p, dst, depth - 1);
    }
    closedir(d);
    return got;
}
