/* OpenGL 3.3 and ES 3.0 renderer: one ray per pixel through the map grid, figures and particles on top. */
#include "hg.h"
#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_opengl_glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "shaders.h"

#define GLF(X) \
 X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) X(PFNGLCOMPILESHADERPROC, CompileShader) X(PFNGLGETSHADERIVPROC, GetShaderiv) \
 X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, CreateProgram) X(PFNGLATTACHSHADERPROC, AttachShader) X(PFNGLLINKPROGRAMPROC, LinkProgram) \
 X(PFNGLGETPROGRAMIVPROC, GetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog) X(PFNGLUSEPROGRAMPROC, UseProgram) X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) \
 X(PFNGLUNIFORM1IPROC, Uniform1i) X(PFNGLUNIFORM1FPROC, Uniform1f) X(PFNGLUNIFORM2FPROC, Uniform2f) X(PFNGLUNIFORM3FPROC, Uniform3f) X(PFNGLUNIFORM4FPROC, Uniform4f) \
 X(PFNGLUNIFORM1UIVPROC, Uniform1uiv) X(PFNGLUNIFORM3FVPROC, Uniform3fv) X(PFNGLUNIFORM4FVPROC, Uniform4fv) X(PFNGLACTIVETEXTUREPROC, ActiveTexture) X(PFNGLTEXIMAGE3DPROC, TexImage3D) X(PFNGLTEXSUBIMAGE3DPROC, TexSubImage3D) \
 X(PFNGLGENERATEMIPMAPPROC, GenerateMipmap) X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
 X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus) X(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, BindVertexArray) X(PFNGLGENBUFFERSPROC, GenBuffers) \
 X(PFNGLBINDBUFFERPROC, BindBuffer) X(PFNGLBUFFERDATAPROC, BufferData) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) \
 X(PFNGLVERTEXATTRIBDIVISORPROC, VertexAttribDivisor) X(PFNGLDRAWARRAYSINSTANCEDPROC, DrawArraysInstanced) X(PFNGLGENRENDERBUFFERSPROC, GenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC, BindRenderbuffer) \
 X(PFNGLRENDERBUFFERSTORAGEPROC, RenderbufferStorage) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, FramebufferRenderbuffer)
#define X(t, n) static t p##n;
GLF(X)
#undef X

float g_fov = 52;                       /* vertical, degrees */
enum { NEARZ = 0, T_MAP = 0, T_SKY, T_ANIM, T_LIGHT, T_TEX, T_PANO, T_ATLAS, T_A, T_B, T_C, T_GUN };
static GLuint s_tex[12], s_fbo[6], s_ftex[6], s_depth, s_vao0, s_vao[4], s_vbo[4];
static int s_fw, s_fh;
typedef struct { GLuint id; } Prog;
static Prog P_world, P_sprite, P_part, P_water, P_field, P_bright, P_blur, P_final, P_ui, P_flash, P_gun, P_star, P_mark;
enum { PICTURES = 16 };
static GLuint s_ptex[3][PICTURES];                                 /* each picture in three places in turn: writing over one the card is still reading would wait for it (a third of the time on a Mac) */

#ifdef __ANDROID__
bool g_es = true;
#else
bool g_es;
#endif
static GLuint shader(GLenum type, const char *common, const char *src, const char *name)
{
    const char *s[3] = { g_es ? "#version 300 es\n" : "#version 330 core\n", common, src };
    GLuint h = pCreateShader(type);
    GLint ok;
    pShaderSource(h, 3, s, NULL); pCompileShader(h); pGetShaderiv(h, GL_COMPILE_STATUS, &ok);
    if (!ok) { static char log[4000]; pGetShaderInfoLog(h, sizeof log, NULL, log); fprintf(stderr, "shader %s:\n%s\n", name, log); snprintf(g_err, sizeof g_err, "Shader %s", name); return 0; }
    return h;
}
static bool prog(Prog *p, const char *vc, const char *v, const char *fc, const char *f, const char *name)
{
    GLuint a = shader(GL_VERTEX_SHADER, vc, v, name), b = shader(GL_FRAGMENT_SHADER, fc, f, name);
    GLint ok;
    if (!a || !b) return false;
    p->id = pCreateProgram(); pAttachShader(p->id, a); pAttachShader(p->id, b); pLinkProgram(p->id); pGetProgramiv(p->id, GL_LINK_STATUS, &ok);
    if (!ok) { static char log[4000]; pGetProgramInfoLog(p->id, sizeof log, NULL, log); fprintf(stderr, "link %s:\n%s\n", name, log); snprintf(g_err, sizeof g_err, "Link %s", name); return false; }
    static const char *T[] = { "uMap", "uSky", "uAnim", "uLight", "uTex", "uPano", "uAtlas", "uA", "uB", "uC", "uGun" };
    pUseProgram(p->id);
    for (int i = 0; i < 11; i++) { GLint l = pGetUniformLocation(p->id, T[i]); if (l >= 0) pUniform1i(l, i); }
    return true;
}
#define U(n) pGetUniformLocation(cur, n)

bool gfx_init(void *(*gp)(const char *))
{
#define X(t, n) p##n = (t)gp("gl" #n); if (!p##n) { snprintf(g_err, sizeof g_err, tr("OpenGL-Funktion fehlt: gl%s"), #n); return false; }
    GLF(X)
#undef X
    const char *C = SH_common;
    if (!prog(&P_world, "", SH_full_vert, C, SH_world_frag, "world") || !prog(&P_sprite, C, SH_sprite_vert, C, SH_sprite_frag, "sprite") ||
        !prog(&P_part, C, SH_part_vert, "precision highp float;\n", SH_part_frag, "part") || !prog(&P_water, C, SH_water_vert, C, SH_water_frag, "water") ||
        !prog(&P_field, C, SH_water_vert, C, SH_field_frag, "field") || !prog(&P_bright, "", SH_full_vert, "", SH_bright_frag, "bright") ||
        !prog(&P_blur, "", SH_full_vert, "", SH_blur_frag, "blur") || !prog(&P_final, "", SH_full_vert, "", SH_final_frag, "final") ||
        !prog(&P_ui, "", SH_ui_vert, "", SH_ui_frag, "ui") || !prog(&P_flash, "", SH_flash_vert, "", SH_flash_frag, "flash") || !prog(&P_gun, "", SH_flash_vert, C, SH_gun_frag, "gun") || !prog(&P_star, "", SH_flash_vert, "", SH_star_frag, "star") || !prog(&P_mark, C, SH_mark_vert, C, SH_mark_frag, "mark")) return false;
    glGenTextures(3 * PICTURES, s_ptex[0]);
    glGenTextures(12, s_tex); glGenTextures(6, s_ftex); pGenFramebuffers(6, s_fbo); pGenRenderbuffers(1, &s_depth);
    pGenVertexArrays(1, &s_vao0); pGenVertexArrays(4, s_vao); pGenBuffers(4, s_vbo);
    static const int NA[4] = { 4, 3, 2, 2 };                    /* sprites, particles, water and fields, ui */
    for (int k = 0; k < 4; k++) {
        pBindVertexArray(s_vao[k]); pBindBuffer(GL_ARRAY_BUFFER, s_vbo[k]);
        for (int a = 0; a < NA[k]; a++) {
            pEnableVertexAttribArray(a);
            pVertexAttribPointer(a, 4, GL_FLOAT, GL_FALSE, NA[k] * 16, (void *)(intptr_t)(a * 16));
            if (k < 3) pVertexAttribDivisor(a, 1);
        }
    }
    pBindVertexArray(s_vao0);
    return true;
}

static void bind(int unit, GLenum target, GLuint t) { pActiveTexture(GL_TEXTURE0 + unit); glBindTexture(target, t); }
static void par(GLenum tg, int min, int mag) { glTexParameteri(tg, GL_TEXTURE_MIN_FILTER, min); glTexParameteri(tg, GL_TEXTURE_MAG_FILTER, mag); glTexParameteri(tg, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(tg, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); if (tg != GL_TEXTURE_2D) glTexParameteri(tg, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE); }

static void upload_cells(World *w)
{
    static uint8_t an[CELLS][4]; static uint32_t cells[CELLS];
    memcpy(cells, w->L.c, sizeof cells);
    for (int i = 0; i < MAXSLIDE; i++) if (w->slide[i].on) cells[w->slide[i].cell] &= ~(M_BLOCK | C_BLOCK | C_OPAQUE | C_PANEL);       /* drawn on its own while it glides */
    for (int i = 0; i < CELLS; i++) { an[i][0] = w->anim[i][0]; an[i][1] = w->anim[i][1]; }
    bind(T_MAP, GL_TEXTURE_3D, s_tex[T_MAP]); pTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, MW, MW, MH, GL_RED_INTEGER, GL_UNSIGNED_INT, cells);
    bind(T_ANIM, GL_TEXTURE_3D, s_tex[T_ANIM]); pTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, MW, MW, MH, GL_RGBA, GL_UNSIGNED_BYTE, an);
    w->dirty = false;
}
static void upload_light(World *w)
{
    bind(T_LIGHT, GL_TEXTURE_3D, s_tex[T_LIGHT]); pTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, MW, MW, MH, GL_RGBA, GL_UNSIGNED_BYTE, w->light);
    w->relight = false;
}

/* guns seen by their owner: made by an image model from the original pictures, reduced to pixels and colours of the game (tools/waffen_bau.py) */
typedef struct { int w, h, mx, my, x, y, ox, last; } Gun;      /* muzzle in the picture, place in the texture, muzzle right of the centre, last column with something in it */
static Gun s_guns[2][128][2];                    /* held in the middle or at the right; [0] for 168, [1] for 84 lines per view */
static GLuint s_guntex[2];
int gfx_guns(const char *path, int set)
{
    Gun (*s_gun)[2] = s_guns[set];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    static uint8_t d[1 << 20], t[1024 * 1024 * 4];
    size_t n = fread(d, 1, sizeof d, f), p = 6;
    int x = 0, y = 0, row = 0, count = n > 6 && !memcmp(d, "HGW2", 4) ? d[4] << 8 | d[5] : 0, got = 0;
    fclose(f);
    memset(t, 0, sizeof t); memset(s_gun, 0, sizeof s_guns[0]);
    for (int k = 0; k < count && p + 4 <= n; k++) {
        int id = d[p] << 8 | d[p + 1], ox = (int16_t)(d[p + 2] << 8 | d[p + 3]); p += 4;
        for (int q = 0; q < 2 && p + 8 <= n; q++) {
            int v[4]; for (int i = 0; i < 4; i++) v[i] = d[p + i * 2] << 8 | d[p + i * 2 + 1];
            p += 8;
            if (id > 127 || v[0] > 400 || v[1] > 300 || p + (size_t)v[0] * v[1] > n) return got;
            if (x + v[0] > 1024) { x = 0; y += row; row = 0; }
            if (y + v[1] > 1024) return got;
            if (v[1] > row) row = v[1];
            int last = v[0] - 1;
            for (; last > 0; last--) { int k = 0; for (int j = 0; j < v[1]; j++) k += d[p + (size_t)j * v[0] + last] < 36; if (k > 2) break; }
            for (int j = 0; j < v[1]; j++) for (int i = 0; i < v[0]; i++) { int c = d[p++]; uint8_t *o = t + ((size_t)(y + j) * 1024 + x + i) * 4; if (c < 32) { memcpy(o, PAL[c], 3); o[3] = 255; } else if (c < 36) { o[0] = (c - 32) * 85; o[3] = 128; } }
            s_gun[id][q] = (Gun){ v[0], v[1], v[2], v[3], x, y, ox, last };
            x += v[0];
        }
        got++;
    }
    if (!s_guntex[set]) glGenTextures(1, &s_guntex[set]);
    bind(T_GUN, GL_TEXTURE_2D, s_guntex[set]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1024, 1024, 0, GL_RGBA, GL_UNSIGNED_BYTE, t); par(GL_TEXTURE_2D, GL_NEAREST, GL_NEAREST);
    return got;
}

void gfx_level(World *w)
{
    static uint8_t sk[CELLS], pano[74][576];
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int i = 0; i < CELLS; i++) sk[i] = w->L.c3[i] >> 24 & 15;
    memset(pano, 0, sizeof pano);
    for (int d = 0; d < 4; d++) for (int y = 0; y < 32; y++) for (int x = 0; x < 144; x++) if (w->L.horizon[d][y * 18 + (x >> 3)] >> (7 - (x & 7)) & 1) pano[y][d * 144 + x] = 255;
    for (int y = 0; y < 42; y++) for (int x = 0; x < 96; x++) pano[32 + y][x] = w->L.planet[y][x] ? 255 : 0;
    bind(T_MAP, GL_TEXTURE_3D, s_tex[T_MAP]); pTexImage3D(GL_TEXTURE_3D, 0, GL_R32UI, MW, MW, MH, 0, GL_RED_INTEGER, GL_UNSIGNED_INT, w->L.c); par(GL_TEXTURE_3D, GL_NEAREST, GL_NEAREST);
    bind(T_SKY, GL_TEXTURE_3D, s_tex[T_SKY]); pTexImage3D(GL_TEXTURE_3D, 0, GL_R8UI, MW, MW, MH, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, sk); par(GL_TEXTURE_3D, GL_NEAREST, GL_NEAREST);
    bind(T_ANIM, GL_TEXTURE_3D, s_tex[T_ANIM]); pTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, MW, MW, MH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL); par(GL_TEXTURE_3D, GL_NEAREST, GL_NEAREST);
    bind(T_LIGHT, GL_TEXTURE_3D, s_tex[T_LIGHT]); pTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, MW, MW, MH, 0, GL_RGBA, GL_UNSIGNED_BYTE, w->light); par(GL_TEXTURE_3D, GL_LINEAR, GL_LINEAR);
    bind(T_TEX, GL_TEXTURE_2D_ARRAY, s_tex[T_TEX]); pTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, TEX, TEX, L_COUNT, 0, GL_RGBA, GL_UNSIGNED_BYTE, w->L.layers); pGenerateMipmap(GL_TEXTURE_2D_ARRAY); par(GL_TEXTURE_2D_ARRAY, GL_LINEAR_MIPMAP_LINEAR, GL_LINEAR);
    bind(T_PANO, GL_TEXTURE_2D, s_tex[T_PANO]); glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 576, 74, 0, GL_RED, GL_UNSIGNED_BYTE, pano); par(GL_TEXTURE_2D, GL_NEAREST, GL_NEAREST);
    bind(T_ATLAS, GL_TEXTURE_2D, s_tex[T_ATLAS]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, ATLAS, ATLAS, 0, GL_RGBA, GL_UNSIGNED_BYTE, w->L.atlas); par(GL_TEXTURE_2D, GL_NEAREST, GL_NEAREST);
    upload_cells(w);
    w->relight = false;
}

static bool targets(int W, int H)
{
    if (W == s_fw && H == s_fh) return true;
    s_fw = W; s_fh = H;
    for (int i = 0; i < 5; i++) {
        int d = i == 0 ? 1 : i < 3 ? 4 : 12, w = W / d > 1 ? W / d : 1, h = H / d > 1 ? H / d : 1;
        bind(T_A, GL_TEXTURE_2D, s_ftex[i]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, NULL);
        par(GL_TEXTURE_2D, i ? GL_LINEAR : GL_NEAREST, i ? GL_LINEAR : GL_NEAREST);
        pBindFramebuffer(GL_FRAMEBUFFER, s_fbo[i]); pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_ftex[i], 0);
        if (!i) { pBindRenderbuffer(GL_RENDERBUFFER, s_depth); pRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H); pFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, s_depth); }
        if (pCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { snprintf(g_err, sizeof g_err, "Framebuffer %d", i); return false; }
    }
    return true;
}

/* ---------------------------------------------------------------- one view */
typedef struct { float eye[3], f[3], r[3], u[3], tx, ty, pix; } Cam;
static float s_inst[4096 * 16];
static int s_ni;

static void addspr(const World *w, int id, float x, float y, float z, float hcut, const float *add)
{
    const Sprite *s = &w->L.spr[id];
    if (!s->w || s_ni >= 4096) return;
    float k = id >= S_MON && id < S_FACE ? FIGS : 1;
    /* The pictures are drawn in perspective: what stands nearer than the middle of the cell reaches below the line of the floor, up to four fifths of a small animal that bites. A flat upright picture would
     * sink into the floor there. So this part is an instance of its own, which sprite.vert lets lie on the floor: it covers the floor and nothing else. */
    const float h = s->h * hcut, low = s->oz < 0 ? fminf(roundf(-s->oz * 60), h) : 0, up = h - low, lit = fmaxf(.1f, fminf(.9f, up / 60 * k * .45f)), top = s->oz * k + low / 60 * k;
    for (int part = up > 0 ? 0 : 1; part < (low > 0 ? 2 : 1) && s_ni < 4096; part++) {
        float t[16] = { x, y, z, part ? -lit : 0, s->ox * k, part ? s->oz * k : top, s->cw * k, (part ? low : up) / 60 * k, s->x, part ? s->y + up : s->y, s->x + s->w, part ? s->y + h : s->y + up, 0, 0, 0, 1 };
        if (add) memcpy(t + 12, add, 12);
        memcpy(s_inst + s_ni++ * 16, t, sizeof t);
    }
}
static void addglow(const World *w, int id, float x, float y, float z, float size, int col)      /* self-lit, centred */
{
    const Sprite *s = &w->L.spr[id];
    if (!s->w || s_ni >= 4096) return;
    float c[3] = { (col >> 8 & 15) / 15.f, (col >> 4 & 15) / 15.f, (col & 15) / 15.f }, t[16] = { x, y, z, 1, -size / 2, -size / 2, size, size, s->x, s->y, s->x + s->w, s->y + s->h, c[0] * c[0], c[1] * c[1], c[2] * c[2], 1 };
    memcpy(s_inst + s_ni++ * 16, t, sizeof t);
}
/* Figures stand on the same spot as the egg they came out of or the remains they walk over. Both are flat pictures in one plane, which would show through each other in stripes:
 * the figure comes a finger's breadth towards the viewer, every figure of the team (nr) a little more than the one before, for they may stand on one spot as well. */
static void nearer(const Char *eye, float x, float y, int nr, float *ox, float *oy)
{
    const float dx = eye->x - x, dy = eye->y - y, d = hypotf(dx, dy), k = d > .1f ? (.02f + .012f * nr) / d : 0;
    *ox = x + dx * k; *oy = y + dy * k;
}
static void sprites(const World *w, int me, float view)
{
    float nx, ny;
    s_ni = 0;
    for (int i = 0; i < CELLS; i++) {
        uint32_t c = w->L.c[i];
        if (!(c & (C_BLOCK | C_AUX))) continue;
        float x = i % AREA % MW + .5f, y = i % AREA / MW + .5f, z = i / AREA;
        int b = c & C_BLOCK ? (int)BLK(c) : B_NONE;
        if (b == B_SCENERY) addspr(w, S_SCENERY, x, y, z, 1, NULL);
        if ((c & C_AUX) && AUXT(c) >= 14) addspr(w, S_DEAD + AUXT(c) - 14, x, y, z, 1, NULL);       /* remains of the two kinds of monsters, many lie there from the start */
        if ((c & C_AUX) && AUXT(c) < 8) addspr(w, S_AUX + AUXT(c), x, y, z + ((c & C_FLOOR) && FLOORT(c) == 2 ? w->anim[i][1] / 255.f : 0), 1, NULL);
    }
    for (int i = 0; i < w->nmon; i++) {
        const Monster *m = &w->mon[i];
        if (!m->on) continue;
        float a[3] = { m->hit * .9f, m->hit * .8f, m->hit * .8f };
        nearer(&w->ch[me], m->x, m->y, 0, &nx, &ny);
        addspr(w, mon_pic(w, m, view), nx, ny, m->z, 1, m->hit > 0 ? a : NULL);
    }
    for (int i = 0; i < MAXSENTRY; i++) {
        const Sentry *s = &w->sentry[i];
        if (!s->on) continue;
        float h = s->hit * .9f + s->kick * .5f, a[3] = { h, h * .85f, h * .7f };
        nearer(&w->ch[me], s->x + .5f - sinf(s->yaw) * s->kick * .03f, s->y + .5f + cosf(s->yaw) * s->kick * .03f, 0, &nx, &ny);
        addspr(w, S_SENTRY + facing(s->yaw, view), nx, ny, s->fz, 1, h > .02f ? a : NULL);
    }
    for (int i = 0; i < 16; i++) if (w->hit[i].life > 0) addglow(w, w->hit[i].pic, w->hit[i].x, w->hit[i].y, w->hit[i].z, .17f, w->hit[i].col);
    for (int i = 0; i < 4; i++) {
        const Char *c = &w->ch[i];
        float a[3] = { c->recoil * .5f, c->recoil * .35f, c->recoil * .12f };
        if (i != me && c->fireshow > 0 && c->fireanim) addglow(w, S_HIT + 8, c->x + sinf(c->yaw) * .34f, c->y - cosf(c->yaw) * .34f, c->z + .52f, .3f, c->firecol);
        if (c->dead) continue;
        if (c->shield) { float g = .16f + .07f * sinf(w->time * 7 + i); a[c->shield == 86 ? 0 : 2] += g * 1.6f; a[1] += g * .7f; }
        nearer(&w->ch[me], c->x + c->pullx * (c->pullt > 0 ? c->pullt / SLIDET : 0), c->y + c->pully * (c->pullt > 0 ? c->pullt / SLIDET : 0), i, &nx, &ny);
        if (i != me) addspr(w, S_FIG + i * 4 + facing(c->yaw, view), nx, ny, c->z + fabsf(sinf(c->bob)) * .035f * c->bobamp, 1, c->recoil > .02f || c->shield ? a : NULL);
    }
}

static void ramp(const Part *p, float *o)
{
    static const int R1[6] = { 14, 25, 22, 13, 1, 1 }, R2[6] = { 31, 14, 25, 22, 13, 1 };
    float k = p->life / p->max;
    const uint8_t *c = p->rgb;
    if (p->ramp) c = PAL[(p->ramp == 1 ? R1 : R2)[(int)(k * 5.99f)]];
    float g = p->type == 0 ? 2.6f : p->type == 3 ? 2.2f : p->ramp == 2 ? .8f + k * 1.3f : 1;
    for (int i = 0; i < 3; i++) { float v = c[i] / 255.f; o[i] = v * v * g; }
    o[3] = p->type == 2 ? (p->ramp == 2 ? fminf(.85f, k * 1.7f) : p->size < .06f ? .3f * k : .5f * fminf(1, k * 1.6f)) : p->type == 3 ? .35f + .65f * fabsf(sinf(p->life * 2.1f)) * fminf(1, k * 5) : fminf(1, k * 4);
}

float g_near;
static void camera(const World *w, int id, float aspect, int hpx, Cam *c)
{
    const Char *h = &w->ch[id];
    float bob = w->fx ? h->bobamp : 0, sh = h->shake * h->shake * .05f, t = w->time;
    float yaw = h->yaw + sh * sinf(t * 61), p = h->pitch + sh * sinf(t * 47 + 1) + (w->fx ? h->recoil * .012f : 0), cp = cosf(p), sp = sinf(p), cy = cosf(yaw), sy = sinf(yaw);
    float f[3] = { sy * cp, -cy * cp, sp }, r[3] = { cy, sy, 0 }, u[3] = { f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0] };
    memcpy(c->f, f, 12); memcpy(c->r, r, 12); memcpy(c->u, u, 12);
    float side = sinf(h->bob) * .012f * bob;
    float back = h->pullt > 0 ? h->pullt / SLIDET : 0;
    c->eye[0] = h->x + r[0] * side + h->pullx * back; c->eye[1] = h->y + r[1] * side + h->pully * back; c->eye[2] = h->z + EYEH + fabsf(cosf(h->bob)) * .022f * bob;
    if (g_near > 0) { c->eye[0] = h->x - sy; c->eye[1] = h->y + cy; c->eye[2] = h->z + .5f; c->ty = .35f; c->tx = .35f * aspect; c->pix = 2 * c->ty / hpx; return; }
    c->ty = tanf(g_fov * .00872665f); c->tx = c->ty * aspect; c->pix = 2 * c->ty / hpx;
}

static void common(GLuint cur, const World *w, const Cam *c, const float *lp, const float *lc, const float *ld, int nl)
{
    static const float SUN[5][7] = { {0,0,1,0,0,0,0}, {.45f,-.35f,.82f,.55f,.75f,.95f,1.f}, {-.5f,-.4f,.77f,.5f,.8f,.65f,1.2f}, {.62f,.3f,.72f,.75f,1.35f,.8f,.45f}, {-.35f,.5f,.79f,.6f,.5f,.72f,1.25f} };
    static const float FOG[5][4] = { {.0f,.0f,.0f,.009f}, {.02f,.035f,.04f,.005f}, {.014f,.008f,.035f,.006f}, {.05f,.018f,.008f,.006f}, {.004f,.014f,.035f,.006f} };
    const float *s = SUN[w->L.sky], *f = FOG[w->L.sky];
    float l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]), sk[44][3], pl[44][3];
    pUseProgram(cur);
    pUniform3fv(U("uEye"), 1, c->eye); pUniform3fv(U("uF"), 1, c->f); pUniform3fv(U("uR"), 1, c->r); pUniform3fv(U("uU"), 1, c->u);
    pUniform2f(U("uTan"), c->tx, c->ty); pUniform2f(U("uZ"), .03f, 90); pUniform1f(U("uNear"), g_near);
    { float bx[MAXSLIDE][4]; GLuint look[MAXSLIDE]; int nb = 0;
      for (int i = 0; i < MAXSLIDE; i++) { const Slide *s = &w->slide[i]; if (!s->on) continue; float k = s->t < 1 ? s->t : 1; bx[nb][0] = s->x + (s->cell % AREA % MW - s->x) * k; bx[nb][1] = s->y + (s->cell % AREA / MW - s->y) * k; bx[nb][2] = s->z + (s->cell / AREA - s->z) * k; bx[nb][3] = 0; look[nb++] = s->look; }
      pUniform1i(U("uNB"), nb); if (nb) { pUniform4fv(U("uPush"), nb, bx[0]); pUniform1uiv(U("uPushLook"), nb, look); } }
    { const Sprite *s = &w->L.spr[S_PIPE]; pUniform4f(U("uPipe"), s->x, s->y, s->w, s->w ? s->cw / 2 : 0); }
    pUniform1f(U("uPix"), c->pix); pUniform1f(U("uTime"), w->time);
    pUniform1i(U("uStyle"), w->L.style); pUniform1i(U("uSkyNum"), w->L.sky); pUniform1i(U("uFx"), w->fx);
    pUniform4f(U("uSun"), s[0] / l, s[1] / l, s[2] / l, s[3]); pUniform3f(U("uSunCol"), s[4], s[5], s[6]); pUniform4fv(U("uFog"), 1, f);
    pUniform1i(U("uNL"), w->fx ? nl : 0);
    if (nl) { pUniform4fv(U("uLP"), nl, lp); pUniform4fv(U("uLC"), nl, lc); pUniform4fv(U("uLD"), nl, ld); }
    for (int i = 0; i < 44; i++) for (int k = 0; k < 3; k++) { sk[i][k] = w->L.skyrgb[i][k] / 255.f; pl[i][k] = w->L.planetrgb[i][k] / 255.f; }
    pUniform3fv(U("uSkyCol"), 44, sk[0]); pUniform3fv(U("uPlanetCol"), 44, pl[0]);
}

static void draw_inst(int vao, const float *d, int n, int fl)
{
    if (!n) return;
    pBindVertexArray(s_vao[vao]); pBindBuffer(GL_ARRAY_BUFFER, s_vbo[vao]);
    pBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)n * fl * 4, d, GL_STREAM_DRAW);
    pDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, n);
    pBindVertexArray(s_vao0);
}

/* bullet holes and soot (not in the original): darken what lies under them, so they take the light and colour of the wall; the shader keeps them on solid ground */
static void marks(const World *w, const Cam *c, const float *lp, const float *lc, const float *ld, int nl)
{
    static float d[MAXDECAL][8]; int n = 0;
    if (!w->fx) return;
    for (int i = 0; i < MAXDECAL; i++) {
        const Decal *m = &g_decal[i];
        if (m->size < .04f) continue;
        if (hypotf(hypotf(m->x - c->eye[0], m->y - c->eye[1]), m->z - c->eye[2]) > 18) continue;
        const float a[8] = { m->x, m->y, m->z, m->size, m->nx, m->ny, m->nz, m->kind + m->seed * .99f };
        memcpy(d[n++], a, sizeof a);
    }
    if (!n) return;
    common(P_mark.id, w, c, lp, lc, ld, nl);
    glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    draw_inst(2, d[0], n, 8);
    glDisable(GL_BLEND); glDepthMask(GL_TRUE);
}
static void view(World *w, int id, float aspect, int hpx)
{
    Cam c;
    float lp[12][4], lc[12][4], ld[12][4];
    int nl = 0;
    static float buf[MAXPART * 12];
    camera(w, id, aspect, hpx, &c);
    for (int k = 0; k < 4; k++) {               /* helmet lamps */
        int i = (id + k) & 3;
        const Char *h = &w->ch[i];
        if (!h->lamp) continue;
        float cp = cosf(h->pitch), f[3] = { sinf(h->yaw) * cp, -cosf(h->yaw) * cp, sinf(h->pitch) }, o = i == id ? .02f : .22f;
        float d = hypotf(h->x - c.eye[0], h->y - c.eye[1]);
        if (d > 14) continue;
        float a[4] = { h->x + f[0] * o - cosf(h->yaw) * .07f, h->y + f[1] * o - sinf(h->yaw) * .07f, h->z + EYEH + .05f, 9.5f }, q = i == id ? 1.f : .5f, b[4] = { 1.45f * q, 1.32f * q, 1.08f * q, 1 }, e[4] = { f[0], f[1], f[2], .84f };
        memcpy(lp[nl], a, 16); memcpy(lc[nl], b, 16); memcpy(ld[nl++], e, 16);
    }
    for (int i = 0; i < MAXLIGHT && nl < 12; i++) {
        const Light *l = &w->lt[i];
        if (l->life <= 0 || hypotf(hypotf(l->x - c.eye[0], l->y - c.eye[1]), l->z - c.eye[2]) > 16) continue;
        float k = l->life / l->max, a[4] = { l->x, l->y, l->z, l->rad }, b[4] = { l->r * k, l->g * k, l->b * k, l->rad > 3 ? 1.f : 0.f }, e[4] = { 0, 0, 1, -2 };
        memcpy(lp[nl], a, 16); memcpy(lc[nl], b, 16); memcpy(ld[nl++], e, 16);
    }
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glDepthFunc(GL_ALWAYS);
    common(P_world.id, w, &c, lp[0], lc[0], ld[0], nl);
    pBindVertexArray(s_vao0); glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthFunc(GL_LEQUAL);
    marks(w, &c, lp[0], lc[0], ld[0], nl);
    sprites(w, id, w->ch[id].yaw);
    common(P_sprite.id, w, &c, lp[0], lc[0], ld[0], nl);
    draw_inst(0, s_inst, s_ni, 16);
    glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    int nw = 0, nf = 0;
    static float wa[CELLS * 2][8], fi[2048][8];
    static const int D[5][3] = { {0,0,1}, {0,-1,0}, {1,0,0}, {0,1,0}, {-1,0,0} };
    for (int i = 0; i < CELLS; i++) {
        uint32_t q = w->L.c[i];
        int b = q & C_BLOCK ? (int)BLK(q) : B_NONE, x = i % AREA % MW, y = i % AREA / MW, z = i / AREA;
        bool field = b == 2 || b == 3 || b == 5 || b == 6;
        if (!(q & C_WATER) && !field) continue;
        for (int k = 0; k < 5; k++) {
            int X = x + D[k][0], Y = y + D[k][1], Z = z + D[k][2];
            uint32_t n = in3(X, Y, Z) ? w->L.c[idx3(X, Y, Z)] : C_OPAQUE;
            int nb = n & C_BLOCK ? (int)BLK(n) : B_NONE;
            if (field && nf < 2048 && nb > 1) { float a[8] = { x, y, z, 1, k, b, 0, 0 }; memcpy(fi[nf++], a, 32); }
            if (!(q & C_WATER) || nw >= CELLS * 2) continue;
            if (k == 0 ? WATERT(q) == 3 && (n & C_WATER) : (n & C_WATER) || (n & C_OPAQUE)) continue;
            float a[8] = { x, y, z, WATERH[WATERT(q)] - (k == 0 && WATERT(q) == 3 ? .02f : 0), k, 0, 0, 0 };
            memcpy(wa[nw++], a, 32);
        }
    }

    /* what lies on the other side of the surface is drawn before the water, so that the water covers it */
    static float far_[MAXPART * 12];
    #define WET(x, y, z) (waterz(w, x, y, z) > (z))
    const bool dive = WET(c.eye[0], c.eye[1], c.eye[2]);
    static int ord[MAXPART]; static float key[MAXPART];
    int n = 0, m = 0, nu = 0; float fill[2] = { 0 };
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < w->npart; i++) {           /* smoke first, far to near, then the bright ones */
        const Part *p = &w->part[i];
        if ((p->type == 2) != (pass == 0)) continue;
        key[i] = (p->x - c.eye[0]) * c.f[0] + (p->y - c.eye[1]) * c.f[1] + (p->z - c.eye[2]) * c.f[2];
        if (key[i] < .05f) continue;
        const float q = fminf(1.5f, p->size * (p->type == 2 ? 1 : p->type == 3 ? 2.2f : .5f) / (key[i] * c.ty)); if (!(fill[pass] + q * q <= (pass ? 300 : 700))) continue;
        fill[pass] += q * q;                     /* never paint a view more than some hundred times over, whatever a host sends */
        int j = m++;
        if (!pass) for (; j > 0 && key[ord[j - 1]] < key[i]; j--) ord[j] = ord[j - 1];
        ord[j] = i;
    }
    for (int k = 0; k < m; k++) {
        const Part *p = &w->part[ord[k]];
        float *o = WET(p->x, p->y, p->z) != dive ? far_ + nu++ * 12 : buf + n++ * 12;
        o[0] = p->x; o[1] = p->y; o[2] = p->z; o[3] = p->type == 3 ? p->size * 2.2f : p->size * (p->type == 2 ? 1.f : .5f);
        ramp(p, o + 4); o[8] = p->type; o[9] = (ord[k] % 37) * .37f; o[10] = p->ramp ? 1 : 0; o[11] = 0;
    }
    for (int i = 0; i < MAXSHELL && n + 4 < MAXPART && nu + 4 < MAXPART; i++) {      /* empty cases, lying about until newer ones need the room */
        const Shell *e = &w->shell[i];
        if (!e->on) continue;
        float dx = e->x - c.eye[0], dy = e->y - c.eye[1], dz = e->z - c.eye[2];
        if (dx * c.f[0] + dy * c.f[1] + dz * c.f[2] < .05f || dx * dx + dy * dy > 150) continue;
        static const struct { int n; float size, step, base[3], body[3]; } CASE[5] = {       /* squares in a row from the foot to the mouth */
            { 2, .0046f, .0052f, { .42f, .27f, .07f }, { .62f, .4f, .1f } }, { 2, .0062f, .0072f, { .42f, .27f, .07f }, { .62f, .4f, .1f } }, { 3, .0068f, .0078f, { .42f, .27f, .07f }, { .64f, .41f, .1f } },
            { 3, .0088f, .0100f, { .60f, .40f, .1f }, { .5f, .02f, .015f } }, { 3, .0150f, .0165f, { .58f, .39f, .1f }, { .07f, .17f, .05f } } };
        const bool under = WET(e->x, e->y, e->z + .01f) != dive;
        for (int k = 0; k < CASE[e->kind].n; k++) {
            float u = (k - (CASE[e->kind].n - 1) * .5f) * CASE[e->kind].step, sz = CASE[e->kind].size;
            const float *q = k ? CASE[e->kind].body : CASE[e->kind].base;
            float t[12] = { e->x + cosf(e->turn) * u, e->y + sinf(e->turn) * u, e->z + sz * .9f + (e->rest ? 0 : sinf(e->turn * 1.7f) * u), sz, q[0], q[1], q[2], 1, 1, 0, 0, 0 };
            memcpy(under ? far_ + nu++ * 12 : buf + n++ * 12, t, 48);
        }
    }
    for (int i = 0; i < 16; i++) if (w->gr[i].on && n < MAXPART) { float *o = WET(w->gr[i].x, w->gr[i].y, w->gr[i].z) != dive && nu < MAXPART ? far_ + nu++ * 12 : buf + n++ * 12, t[12] = { w->gr[i].x, w->gr[i].y, w->gr[i].z + .02f, .022f, .12f, .2f, .08f, 1, 1, 0, 0, 0 }; memcpy(o, t, 48); }
    if (nu) { common(P_part.id, w, &c, lp[0], lc[0], ld[0], nl); draw_inst(1, far_, nu, 12); }
    common(P_water.id, w, &c, lp[0], lc[0], ld[0], nl); draw_inst(2, wa[0], nw, 8);
    common(P_field.id, w, &c, lp[0], lc[0], ld[0], nl); draw_inst(2, fi[0], nf, 8);
    common(P_part.id, w, &c, lp[0], lc[0], ld[0], nl); draw_inst(1, buf, n, 12);
    #undef WET
    const Char *h = &w->ch[id];
    /* the finer picture (168 lines) wherever whole pixels make it nearly as high as the view, a little more or less; the coarse one (84) only in small views, where the steps would be too big */
    const int gw = (int)(hpx * aspect + .5f), gh = gw * 3 / 4 < hpx ? gw * 3 / 4 : hpx;                  /* in a view higher than wide the gun is made for a lower one, otherwise only its tip could be seen */
    const int steps = (gh + 84) / 168;
    const bool fine = steps > 0 && (abs(steps * 168 - gh) * 9 <= gh || steps * 2 >= gh / 84);
    const Gun *gun = h->hand.id < 128 && h->win == WIN_VIEW && !h->dead && g_near <= 0 ? &s_guns[g_hold][h->hand.id][fine ? 0 : 1] : NULL;
    int gs = fine ? steps : gh / 84 < 1 ? 1 : gh / 84, gx = 0, gy = 0, lift = 0;      /* size of a gun pixel, position of the lower left corner */
    if (gun && gun->w) {
        float big = fine ? 2 : 1, dip = h->reload > 0 ? sinf((1 - h->reload / h->reloadmax) * 3.14159f) * 1.6f : 0;
        if (dip > 1) dip = 1;
        if (h->swapt > 0) dip = fmaxf(dip, h->swapt / .3f);
        gx = gw / 2 + (g_hold ? gh * 8 / 9 - (gun->w - (int)((3.6f + h->recoil * 2.4f) * big)) * gs : (int)(gun->ox * big) * gs - gun->mx * gs) +            /* measured from the middle, so the muzzle always stands at the same place beside the cross; in a view of 16:9 the stock just runs out at the right */ (int)roundf(sinf(h->bob) * 3.2f * h->bobamp * big) * gs;
        gy = -(int)roundf((fabsf(cosf(h->bob)) * 1.6f * h->bobamp + 1.f + h->recoil * 3.2f) * big + dip * gun->h) * gs;
        lift = gy + (gun->h - gun->my) * gs - (int)((g_hold ? 0 : 2.5f) * big) * gs;                              /* height of the muzzle */
    } else gun = NULL;
    if (h->fireshow > 0 && h->fireanim >= 1 && h->fireanim <= 3 && h->win != WIN_STORE) {       /* the original muzzle flash, whole pixels, at its old place */
        GLuint cur = P_flash.id;
        const Sprite *q = &w->L.spr[S_FLASH + (h->fireanim - 1) * 5 + h->fireframe];
        int s = hpx / 84 < 1 ? 1 : hpx / 84, wpx = (int)(hpx * aspect + .5f);
        float col[3] = { (h->firecol >> 8 & 15) / 15.f, (h->firecol >> 4 & 15) / 15.f, (h->firecol & 15) / 15.f };
        if (gun) {                              /* three tongues of the original picture leave the muzzle, the long one along the barrel, in the pixels of the gun */
            cur = P_star.id;
            float R = fine ? 46 : 23, z = fine ? 1 : 2, a = (g_hold ? gun->ox ? gun->ox : 160 : 90) * .01745329f;
            int cx = gx + gun->mx * gs, cy = lift;
            pUseProgram(cur);
            pUniform4f(U("uBox"), (cx - R * gs) * 2.f / wpx - 1, (cy - R * gs) * 2.f / hpx - 1, 2 * R * gs * 2.f / wpx, 2 * R * gs * 2.f / hpx); pUniform4f(U("uUV"), -R * z, R * z, R * z, -R * z);
            pUniform2f(U("uPic"), q->x, q->y); pUniform2f(U("uDir"), cosf(a), sinf(a)); pUniform1f(U("uJit"), (h->fireframe - 2) * .07f);
        } else {
            pUseProgram(cur);
            pUniform4f(U("uBox"), (wpx / 2 - 16 * s + h->firex * s / 2) * 2.f / wpx - 1, -1.f - 2.f * s / hpx, 32.f * s * 2 / wpx, 40.f * s * 2 / hpx); pUniform4f(U("uUV"), q->x, q->y, q->x + 32, q->y + 40);
        }
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
        pUniform3f(U("uTint"), col[0] * col[0], col[1] * col[1], col[2] * col[2]); pUniform1f(U("uGain"), w->fx ? 1.5f : 1);
        pBindVertexArray(s_vao0); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glEnable(GL_DEPTH_TEST); glEnable(GL_BLEND);
    }
    if (gun) {
        common(P_gun.id, w, &c, lp[0], lc[0], ld[0], nl);
        GLuint cur = P_gun.id;
        float r, g, b, k = h->fireshow > 0 ? 1 : h->recoil * .4f;
        r = (h->firecol >> 8 & 15) / 15.f; g = (h->firecol >> 4 & 15) / 15.f; b = (h->firecol & 15) / 15.f;
        bind(T_GUN, GL_TEXTURE_2D, s_guntex[g_hold]);
        glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND);
        const int rest = gw - gx - gun->w * gs, more = g_hold && rest > 0 ? (rest + gs - 1) / gs : 0;        /* wider views: the stock goes on to the edge, see gun.frag */
        pUniform4f(U("uBox"), gx * 2.f / gw - 1, gy * 2.f / hpx - 1, (gun->w + more) * gs * 2.f / gw, gun->h * gs * 2.f / hpx);
        pUniform4f(U("uUV"), gun->x, gun->y, gun->x + gun->w + more, gun->y + gun->h); pUniform3f(U("uLast"), gun->x + (g_hold ? gun->last : gun->w), gun->y, tanf((180 - (gun->ox ? gun->ox : 160)) * .01745329f));
        pUniform4f(U("uFlash"), r * r, g * g, b * b, k); pUniform4f(U("uMuzzle"), gun->x + gun->mx, gun->y + gun->my, fine ? 2 : 1, 0);
        /* gloves in the colours of the figure: Cheule white, CIM steel, Rorian black and green, Jenillee brown leather */
        static const uint8_t WEARS[12] = { 0, 0, 1, 3, 2, 1, 2, 3, 1, 2, 3, 0 };          /* Clavius .. CIM-Lite */
        int suit = WEARS[g_team[id & 3] % 12];
        static const uint8_t RAMP[4][4] = { { 3, 2, 2, 1 }, { 31, 27, 28, 2 }, { 0, 31, 30, 28 }, { 15, 11, 12, 13 } };
        float ramp[12];
        for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) ramp[i * 3 + k] = PAL[RAMP[suit][i]][k] / 255.f * (suit == 0 && i == 2 ? 1.16f : 1);
        pUniform3fv(U("uGlove"), 4, ramp);
        pBindVertexArray(s_vao0); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glEnable(GL_DEPTH_TEST); glEnable(GL_BLEND);
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST);
}

static void pass(Prog p, int dst, int W, int H)
{
    pBindFramebuffer(GL_FRAMEBUFFER, dst < 0 ? 0 : s_fbo[dst]); glViewport(0, 0, W, H); pUseProgram(p.id);
}

void gfx_frame(World *w, const ViewReq *v, int n, int W, int H, int pixel)
{
    int iw = W / pixel, ih = H / pixel;
    if (!targets(iw, ih)) return;
    if (w->relight) { world_bake(w); upload_light(w); }
    if (w->dirty) upload_cells(w);
    static const GLenum TG[7] = { GL_TEXTURE_3D, GL_TEXTURE_3D, GL_TEXTURE_3D, GL_TEXTURE_3D, GL_TEXTURE_2D_ARRAY, GL_TEXTURE_2D, GL_TEXTURE_2D };
    for (int i = 0; i < 7; i++) bind(i, TG[i], s_tex[i]);
    pBindFramebuffer(GL_FRAMEBUFFER, s_fbo[0]); glDisable(GL_SCISSOR_TEST); glViewport(0, 0, iw, ih); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST);
    float rc[4][4], fl[4][4], dm[4];
    for (int i = 0; i < n; i++) {
        int x = (int)(v[i].r.x / pixel + .5f), x1 = (int)((v[i].r.x + v[i].r.w) / pixel + .5f), y = (int)(v[i].r.y / pixel + .5f), y1 = (int)((v[i].r.y + v[i].r.h) / pixel + .5f), gy = ih - y1;
        const Char *c = &w->ch[v[i].char_id];
        rc[i][0] = (float)x / iw; rc[i][1] = (float)gy / ih; rc[i][2] = (float)(x1 - x) / iw; rc[i][3] = (float)(y1 - y) / ih;
        for (int k = 0; k < 3; k++) fl[i][k] = c->flashcol[k];
        fl[i][3] = c->underwater ? -1 : c->flash * .5f;
        if (c->dead) { fl[i][0] = .3f; fl[i][1] = fl[i][2] = .004f; fl[i][3] = fminf(.42f, c->deadt); }
        dm[i] = v[i].dim;
        if (x1 - x < 4 || y1 - y < 4) continue;
        glViewport(x, gy, x1 - x, y1 - y); glScissor(x, gy, x1 - x, y1 - y);
        glClear(GL_DEPTH_BUFFER_BIT);
        view(w, v[i].char_id, (float)(x1 - x) / (y1 - y), y1 - y);
    }
    glDisable(GL_SCISSOR_TEST); glDisable(GL_DEPTH_TEST); pBindVertexArray(s_vao0);
    if (w->fx) for (int lv = 0; lv < 2; lv++) {                 /* two sizes of glow */
        int d = lv ? 12 : 4, bw = iw / d > 1 ? iw / d : 1, bh = ih / d > 1 ? ih / d : 1, a = 1 + lv * 2;
        pass(P_bright, a, bw, bh); bind(T_A, GL_TEXTURE_2D, s_ftex[lv ? 1 : 0]);
        if (lv) { GLuint cur = P_blur.id; pass(P_blur, a, bw, bh); pUniform2f(U("uDir"), 0, 0); }
        glDrawArrays(GL_TRIANGLES, 0, 3);
        GLuint cur = P_blur.id;
        for (int q = 0; q < 2; q++) {
            pass(P_blur, a + 1, bw, bh); bind(T_A, GL_TEXTURE_2D, s_ftex[a]); pUniform2f(U("uDir"), 1.f / bw, 0); glDrawArrays(GL_TRIANGLES, 0, 3);
            pass(P_blur, a, bw, bh); bind(T_A, GL_TEXTURE_2D, s_ftex[a + 1]); pUniform2f(U("uDir"), 0, 1.f / bh); glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    GLuint cur = P_final.id;
    pass(P_final, -1, W, H);
    bind(T_A, GL_TEXTURE_2D, s_ftex[0]); bind(T_B, GL_TEXTURE_2D, s_ftex[1]); bind(T_C, GL_TEXTURE_2D, s_ftex[3]);
    pUniform1i(U("uFx"), w->fx); pUniform1i(U("uN"), n); pUniform1f(U("uTime"), w->time); pUniform4fv(U("uRects"), n, rc[0]); pUniform4fv(U("uFlash"), n, fl[0]);
    for (int i = 0; i < n; i++) { char nm[16]; snprintf(nm, sizeof nm, "uDim[%d]", i); pUniform1f(U(nm), dm[i]); }
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

/* ---------------------------------------------------------------- flat drawing for the labels */
enum { MAXUI = 90000 };
static float s_ui[MAXUI][8];
static int s_nui;
static void quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t c)
{
    float k[4] = { (c >> 24) / 255.f, (c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f };
    static const int O[6] = { 0, 1, 2, 2, 1, 3 };
    if (s_nui + 6 > MAXUI) return;
    for (int i = 0; i < 6; i++) { int a = O[i] & 1, b = O[i] >> 1; float t[8] = { x + a * w, y + b * h, a ? u1 : u0, b ? v1 : v0, k[0], k[1], k[2], k[3] }; memcpy(s_ui[s_nui++], t, 32); }
}
void gfx_rect(float x, float y, float w, float h, uint32_t c) { quad(x, y, w, h, -1, -1, -1, -1, c); }
void gfx_sprite2d(int id, float x, float y, float s, World *w) { const Sprite *q = &w->L.spr[id]; quad(x, y, q->w * s, q->h * s, q->x + .01f, q->y + .01f, q->x + q->w - .01f, q->y + q->h - .01f, 0xFFFFFFFF); }
#include "font5x7.h"
void gfx_text(float x, float y, float s, uint32_t c, const char *t)
{
    for (const unsigned char *p = (const unsigned char *)t; *p; p++) {
        int ch = *p, dots = 0;
        if (ch == 0xC3 && p[1]) { ch = *++p; dots = 1; if (ch == 0x84) ch = 'A'; else if (ch == 0x96) ch = 'O'; else if (ch == 0x9C) ch = 'U'; else ch = '?'; }
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 127) ch = '?';
        for (int r = 0; r < 7; r++) for (int b = 0, n; b < 5; b += n) {              /* runs of pixels */
            n = 1;
            if (!(font5x7[ch - 32][r] >> (4 - b) & 1)) continue;
            while (b + n < 5 && (font5x7[ch - 32][r] >> (4 - b - n) & 1)) n++;
            gfx_rect(x + b * s, y + r * s, n * s, s, c);
        }
        if (dots) { gfx_rect(x + s, y - 2 * s, s, s, c); gfx_rect(x + 3 * s, y - 2 * s, s, s, c); }
        x += 6 * s;
    }
}
void gfx_ui_flush(int W, int H)
{
    GLuint cur = P_ui.id;
    if (!s_nui) return;
    pBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, W, H); pUseProgram(cur); pUniform2f(U("uScr"), W, H);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    pUniform1i(U("uPanel"), 0);
    bind(T_ATLAS, GL_TEXTURE_2D, s_tex[T_ATLAS]);
    pBindVertexArray(s_vao[3]); pBindBuffer(GL_ARRAY_BUFFER, s_vbo[3]); pBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)s_nui * 32, s_ui, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, s_nui);
    pBindVertexArray(s_vao0); glDisable(GL_BLEND); s_nui = 0;
}
void gfx_panel(int slot, const Panel *p, float x, float y, float s, int W, int H)        /* original pixels, enlarged by a whole number */
{
    static int pws[3][PICTURES], phs[3][PICTURES], turn[PICTURES];
    const int k = turn[slot] = (turn[slot] + 1) % 3; int *const pw = pws[k], *const ph = phs[k];
    GLuint cur = P_ui.id;
    float v[4][8];
    gfx_ui_flush(W, H);
    bind(T_A, GL_TEXTURE_2D, s_ptex[k][slot]);
    if (pw[slot] != p->w || ph[slot] != p->h) { glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p->w, p->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, p->rgba); par(GL_TEXTURE_2D, GL_NEAREST, GL_NEAREST); pw[slot] = p->w; ph[slot] = p->h; }
    else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, p->w, p->h, GL_RGBA, GL_UNSIGNED_BYTE, p->rgba);
    for (int i = 0; i < 4; i++) { int a = i & 1, b = i >> 1; float t[8] = { x + a * p->w * s, y + b * p->h * s, a * p->w, b * p->h, 1, 1, 1, 1 }; memcpy(v[i], t, 32); }
    pBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, W, H); pUseProgram(cur); pUniform2f(U("uScr"), W, H); pUniform1i(U("uPanel"), 1);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    pBindVertexArray(s_vao[3]); pBindBuffer(GL_ARRAY_BUFFER, s_vbo[3]); pBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    pUniform1i(U("uPanel"), 0); pBindVertexArray(s_vao0); glDisable(GL_BLEND);
}
void gfx_clear(int W, int H) { pBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, W, H); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); }
void gfx_read(int W, int H, uint8_t *rgba) { glFinish(); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, rgba); }
