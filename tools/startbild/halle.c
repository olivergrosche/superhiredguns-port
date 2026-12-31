/* Startbild, Entwurf A: vier kleine Lampen in einer riesigen Gruft. Alles gerechnet: Formen (Abstandsfunktionen), Schatten, Lichtkegel im Dunst, Spiegelung im Boden.
 * halle <breite> <hoehe> <ansicht 0-5> <aus.ppm> [stichproben] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef NS
#define NS 56
#endif
typedef struct { float x, y, z; } V;
static inline V v(float x, float y, float z) { return (V){ x, y, z }; }
static inline V add(V a, V b) { return v(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V sub(V a, V b) { return v(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V mul(V a, float s) { return v(a.x * s, a.y * s, a.z * s); }
static inline V had(V a, V b) { return v(a.x * b.x, a.y * b.y, a.z * b.z); }
static inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float len(V a) { return sqrtf(dot(a, a)); }
static inline V nrm(V a) { return mul(a, 1 / (len(a) + 1e-9f)); }
static inline V cross(V a, V b) { return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V lerp(V a, V b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
static inline float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float ss(float a, float b, float x) { x = cl((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
static inline float smin(float a, float b, float k) { if (k <= 0) return a < b ? a : b; float h = fmaxf(k - fabsf(a - b), 0) / k; return fminf(a, b) - h * h * k * .25f; }
static inline unsigned hs(int x, int y, int z) { unsigned h = x * 374761393u + y * 668265263u + z * 2147483647u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static inline float hf(int x, int y, int z) { return (hs(x, y, z) & 0xffffff) / 16777216.f; }
static float noise(V p) { int i = floorf(p.x), j = floorf(p.y), k = floorf(p.z); float u = p.x - i, w = p.y - j, q = p.z - k; u = u * u * (3 - 2 * u); w = w * w * (3 - 2 * w); q = q * q * (3 - 2 * q); float r = 0;
    for (int c = 0; c < 8; c++) r += hf(i + (c & 1), j + (c >> 1 & 1), k + (c >> 2)) * (c & 1 ? u : 1 - u) * (c & 2 ? w : 1 - w) * (c & 4 ? q : 1 - q); return r; }
static float fbm(V p) { return .5f * noise(p) + .3f * noise(mul(p, 2.1f)) + .2f * noise(mul(p, 4.3f)); }
enum { STEIN, BODEN, STOFF, PANZER, WAFFE, HAUT, KRALLE, AUGE };
typedef struct { V a, b; float ra, rb, k; int m; } Glied;                 /* a limb: two spheres with everything between them */
typedef struct { V c, x, y, z, h; float r; int m; } Kasten;
typedef struct { Glied g[140]; int n; Kasten q[24]; int nq; V mid; float rad; } Koerper;
static Koerper K[5]; static int nK;
typedef struct { V p, d, c; float ci, co; } Lampe;
static Lampe L[6]; static int nL;
static void glied(Koerper *k, V a, V b, float ra, float rb, float s, int m) { k->g[k->n++] = (Glied){ a, b, ra, rb, s, m }; }
static void kasten(Koerper *k, V c, V vor, float hx, float hy, float hz, float r, int m) { V z = nrm(vor), x = nrm(cross(fabsf(z.y) > .95f ? v(1, 0, 0) : v(0, 1, 0), z)); k->q[k->nq++] = (Kasten){ c, x, cross(z, x), z, v(hx - r, hy - r, hz - r), r, m }; }
static V knick(V a, V t, float l1, float l2, V pol)                       /* two-bone inverse kinematics: the bent joint between a and the target */
{
    V d = sub(t, a); float D = cl(len(d), .01f, (l1 + l2) * .999f); V n = nrm(d); float x = (l1 * l1 - l2 * l2 + D * D) / (2 * D), h = sqrtf(fmaxf(l1 * l1 - x * x, 0)); V p = nrm(sub(pol, mul(n, dot(pol, n)))); return add(a, add(mul(n, x), mul(p, h)));
}
static V dreh(V p, float w) { return v(p.x * cosf(w) + p.z * sinf(w), p.y, -p.x * sinf(w) + p.z * cosf(w)); }
/* a mercenary seen from behind; ziel = where lamp and rifle point; knie = kneeling; dick = heavy (the machine) */
static bool s_funk;
static void mensch(V o, float yaw, V ziel, bool knie, float dick, float gross, V lc)
{
    Koerper *k = &K[nK++]; memset(k, 0, sizeof *k); const float s = gross;
    #define P(X, Y, Z) add(o, dreh(v((X) * s, (Y) * s, (Z) * s), yaw))
    #define R(X, Y, Z) dreh(v(X, Y, Z), yaw)
    float hy = knie ? .56f : .93f; V hip = P(0, hy, 0), chest = P(.02f, hy + .40f, .07f), neck = P(.02f, hy + .60f, .08f), head = P(.02f, hy + .74f, .12f);
    V hl = P(-.12f, hy - .02f, 0), hr = P(.12f, hy - .02f, 0), fl = knie ? P(-.17f, .09f, -.42f) : P(-.24f, .09f, .20f), fr = knie ? P(.17f, .09f, .34f) : P(.22f, .09f, -.22f);
    V kl = knie ? P(-.16f, .09f, .04f) : knick(hl, fl, .45f * s, .45f * s, R(-.1f, 0, 1)), kr = knick(hr, fr, .45f * s, .45f * s, R(.15f, .2f, 1));
    const bool ma = dick > 1.2f; float d = dick; V vo = R(0, 0, 1), se = R(1, 0, 0);
    glied(k, hl, kl, .088f * d * s, .062f * d * s, .03f, STOFF); glied(k, kl, fl, .060f * d * s, .042f * d * s, .02f, STOFF); glied(k, hr, kr, .088f * d * s, .062f * d * s, .03f, STOFF); glied(k, kr, fr, .060f * d * s, .042f * d * s, .02f, STOFF);
    kasten(k, add(lerp(hl, kl, .45f), mul(se, -.055f * d * s)), sub(kl, hl), .030f * d * s, (ma ? .075f : .055f) * d * s, (ma ? .13f : .10f) * s, ma ? .012f : .026f, PANZER); kasten(k, add(lerp(hr, kr, .45f), mul(se, .055f * d * s)), sub(kr, hr), .030f * d * s, (ma ? .075f : .055f) * d * s, (ma ? .13f : .10f) * s, ma ? .012f : .026f, PANZER);
    kasten(k, lerp(kl, fl, .45f), sub(fl, kl), (ma ? .060f : .050f) * d * s, (ma ? .064f : .054f) * d * s, .13f * s, ma ? .015f : .038f, PANZER); kasten(k, lerp(kr, fr, .45f), sub(fr, kr), (ma ? .060f : .050f) * d * s, (ma ? .064f : .054f) * d * s, .13f * s, ma ? .015f : .038f, PANZER);
    kasten(k, add(fl, add(mul(vo, .055f * s), v(0, -.035f * s, 0))), vo, (ma ? .055f : .046f) * d * s, .050f * s, (ma ? .15f : .125f) * s, ma ? .02f : .034f, WAFFE); kasten(k, add(fr, add(mul(vo, .055f * s), v(0, -.035f * s, 0))), vo, (ma ? .055f : .046f) * d * s, .050f * s, (ma ? .15f : .125f) * s, ma ? .02f : .034f, WAFFE);
    glied(k, P(-.06f, hy, 0), P(.06f, hy, 0), .105f * d * s, .105f * d * s, .04f, STOFF); glied(k, hip, chest, .115f * d * s, .15f * d * s, .04f, STOFF);
    V auf = sub(chest, hip); kasten(k, add(hip, v(0, .035f * s, 0)), vo, .165f * d * s, .035f * s, .115f * d * s, .012f, WAFFE); kasten(k, add(chest, add(mul(vo, -.01f), v(0, .02f * s, 0))), auf, (ma ? .185f : .165f) * d * s, (ma ? .135f : .120f) * d * s, .165f * s, ma ? .03f : .07f, PANZER);
    glied(k, neck, head, .055f * d * s, .065f * d * s, .02f, STOFF); glied(k, head, add(head, R(0, .035f * s, -.015f)), .112f * s, .108f * s, .01f, PANZER); if (ma) kasten(k, add(head, v(0, .03f * s, 0)), vo, .115f * s, .10f * s, .12f * s, .02f, PANZER); else glied(k, add(head, R(0, .0f, -.05f * s)), add(head, R(0, -.035f * s, -.075f * s)), .088f * s, .070f * s, .02f, PANZER); 
    kasten(k, add(head, R(-.125f * s, .055f * s, .05f * s)), vo, .028f * s, .028f * s, .055f * s, .008f, WAFFE);                                                  /* lamp at the helmet */
    kasten(k, P(0, hy + .37f, -.20f), auf, (ma ? .135f : .105f) * d * s, .060f * s, .150f * s, ma ? .014f : .030f, WAFFE); kasten(k, P(0, hy + .16f, -.185f), auf, .105f * d * s, .05f * s, .045f * s, .012f, STOFF); kasten(k, P(0, hy + .40f, -.272f), auf, .05f * d * s, .012f * s, .10f * s, .004f, PANZER);        /* hard pack */
    if (s_funk) glied(k, P(.11f, hy + .5f, -.20f), P(.17f, hy + 1.0f, -.26f), .008f * s, .005f * s, 0, WAFFE);
    V sl = P(-.23f * (d > 1.2f ? 1.15f : 1), hy + .50f, .06f), sr = P(.25f * (d > 1.2f ? 1.15f : 1), hy + .50f, .05f), zd = nrm(sub(ziel, sr)), griff = P(.27f * (ma ? 1.18f : 1), hy + .60f, .13f), vorn = add(griff, add(mul(zd, .34f * s), v(0, -.03f * s, 0)));
    V el = knick(sl, vorn, .30f * s, .31f * s, R(-.7f, -1, .1f)), er = knick(sr, griff, .30f * s, .28f * s, R(1, -.6f, -.2f));
    glied(k, sl, el, .066f * d * s, .050f * d * s, .02f, STOFF); glied(k, el, vorn, .050f * d * s, .038f * d * s, .02f, STOFF); glied(k, sr, er, .066f * d * s, .050f * d * s, .02f, STOFF); glied(k, er, griff, .050f * d * s, .038f * d * s, .02f, STOFF);
    kasten(k, add(sl, R(-.045f * d * s, .015f * s, 0)), sub(el, sl), (ma ? .055f : .046f) * d * s, (ma ? .085f : .070f) * d * s, (ma ? .10f : .080f) * s, ma ? .02f : .042f, PANZER); kasten(k, add(sr, R(.045f * d * s, .015f * s, 0)), sub(er, sr), (ma ? .055f : .046f) * d * s, (ma ? .085f : .070f) * d * s, (ma ? .10f : .080f) * s, ma ? .02f : .042f, PANZER); kasten(k, lerp(el, vorn, .45f), sub(vorn, el), .045f * d * s, .05f * d * s, .09f * s, .012f, PANZER); kasten(k, lerp(er, griff, .45f), sub(griff, er), .045f * d * s, .05f * d * s, .08f * s, .012f, PANZER);
    kasten(k, add(griff, mul(zd, .10f * s)), zd, .032f * s, .056f * s, .28f * s, .008f, WAFFE); kasten(k, add(griff, mul(zd, -.26f * s)), zd, .020f * s, .055f * s, .10f * s, .008f, WAFFE); glied(k, add(griff, mul(zd, .30f * s)), add(griff, mul(zd, .92f * s)), .022f * s, .019f * s, 0, WAFFE); glied(k, add(griff, mul(zd, .90f * s)), add(griff, mul(zd, 1.02f * s)), .030f * s, .030f * s, 0, WAFFE); kasten(k, add(griff, add(mul(zd, .05f), v(0, -.12f * s, 0))), v(0, 1, .15f), .018f * s, .032f * s, .085f * s, .006f, WAFFE); kasten(k, add(griff, add(mul(zd, .02f), v(0, .07f * s, 0))), zd, .015f * s, .018f * s, .08f * s, .005f, WAFFE);
    k->mid = P(0, hy * .5f + .5f, .15f); k->rad = 1.45f * s;
    V lp = add(head, R(-.125f * s, .055f * s, .13f * s)); L[nL++] = (Lampe){ lp, nrm(sub(ziel, lp)), lc, cosf(.075f), cosf(.165f) };
    #undef P
    #undef R
}
/* what they have found: huge, bent, long hands */
static void wesen(V o, float s, float yaw)
{
    Koerper *k = &K[nK++]; memset(k, 0, sizeof *k);
    #define P(X, Y, Z) add(o, dreh(v((X) * s, (Y) * s, (Z) * s), yaw))
    V hip = P(.05f, 1.00f, .42f), ch = P(0, 1.70f, .02f), hals = P(-.02f, 1.80f, -.42f), head = P(-.04f, 1.60f, -.74f);
    glied(k, hip, P(.02f, 1.36f, .30f), .15f * s, .17f * s, .1f * s, HAUT); glied(k, P(.02f, 1.36f, .30f), ch, .17f * s, .33f * s, .16f * s, HAUT); glied(k, P(-.36f, 1.86f, .02f), P(.36f, 1.86f, .02f), .19f * s, .19f * s, .2f * s, HAUT); glied(k, ch, hals, .22f * s, .10f * s, .1f * s, HAUT); glied(k, hals, head, .095f * s, .075f * s, .06f * s, HAUT);
    for (int q = 0; q < 5; q++) for (int i = -1; i < 2; i += 2) glied(k, P(i * .05f, 1.74f - q * .10f, -.33f + q * .055f), P(i * .235f, 1.66f - q * .11f, -.13f + q * .055f), .028f * s, .018f * s, .05f * s, HAUT);     /* ribs */
    glied(k, P(-.04f, 1.64f, -.66f), P(-.045f, 1.56f, -.86f), .095f * s, .080f * s, .03f * s, KRALLE); kasten(k, P(-.048f, 1.505f, -1.00f), dreh(v(-.01f, -.40f, -1), yaw), .060f * s, .040f * s, .200f * s, .022f * s, KRALLE); kasten(k, P(-.048f, 1.555f, -.98f), dreh(v(-.01f, -.42f, -1), yaw), .022f * s, .030f * s, .17f * s, .014f * s, KRALLE); for (int i = -1; i < 2; i += 2) { glied(k, P(-.04f + i * .035f, 1.655f, -.86f), P(-.04f + i * .125f, 1.665f, -.74f), .030f * s, .022f * s, .02f * s, KRALLE); glied(k, P(-.045f + i * .06f, 1.50f, -.93f), P(-.04f + i * .125f, 1.555f, -.72f), .026f * s, .022f * s, .025f * s, KRALLE); glied(k, P(-.05f + i * .030f, 1.455f, -1.195f), P(-.05f + i * .034f, 1.462f, -1.198f), .012f * s, .012f * s, 0, WAFFE); } kasten(k, P(-.046f, 1.325f, -.90f), dreh(v(-.01f, -.78f, -1), yaw), .056f * s, .018f * s, .205f * s, .014f * s, KRALLE); for (int i = -1; i < 2; i += 2) glied(k, P(-.045f + i * .075f, 1.555f, -.72f), P(-.046f + i * .052f, 1.41f, -.80f), .026f * s, .020f * s, .02f * s, KRALLE);           /* skull, jaw */
    for (int t = 0; t < 4; t++) for (int i = -1; i < 2; i += 2) { float z = -.960f - t * .066f; glied(k, P(-.05f + i * .046f, 1.470f - t * .021f, z), P(-.05f + i * .046f, 1.375f - t * .021f, z - .012f), .017f * s, .004f * s, .006f * s, KRALLE); if (t < 3) glied(k, P(-.05f + i * .030f, 1.285f - t * .030f, z + .03f), P(-.05f + i * .030f, 1.36f - t * .030f, z), .015f * s, .004f * s, .006f * s, KRALLE); }
    for (int i = -1; i < 2; i += 2) { for (int q = 0; q < 4; q++) { V h0 = P(i * (.05f + q * .022f) - .04f, 1.70f - q * .035f, -.70f + q * .03f), h1 = P(i * (.13f + q * .07f) - .04f, 1.92f - q * .055f, -.50f + q * .05f), h2 = P(i * (.17f + q * .13f) - .04f, 2.22f - q * .15f, -.24f + q * .06f); glied(k, h0, h1, .036f * s, .024f * s, .02f * s, KRALLE); glied(k, h1, h2, .024f * s, .004f * s, .01f * s, KRALLE); } glied(k, P(i * .070f - .042f, 1.605f, -.872f), P(i * .074f - .042f, 1.604f, -.874f), .024f * s, .022f * s, 0, AUGE); }
    for (int i = -1; i < 2; i += 2) {
        V foot = P(i * .40f, .06f, i > 0 ? .3f : -.2f), hh = P(i * .13f + .04f, .98f, .42f), kn = knick(hh, foot, .56f * s, .58f * s, dreh(v(i * .4f, 0, -1), yaw)); glied(k, hh, kn, .115f * s, .065f * s, .06f * s, HAUT); glied(k, kn, foot, .065f * s, .040f * s, .04f * s, HAUT); for (int f = -1; f < 2; f++) glied(k, foot, add(foot, dreh(v(f * .13f * s, -.03f * s, -.30f * s), yaw)), .045f * s, .006f * s, .03f * s, KRALLE);
        V sh = P(i * .48f, 1.86f, .02f), hand = i < 0 ? P(-.84f, 1.40f, -1.00f) : P(.60f, 1.02f, -1.02f), el = knick(sh, hand, .82f * s, .84f * s, dreh(v(i * 1.f, .75f, .6f), yaw));
        glied(k, sh, el, .125f * s, .078f * s, .1f * s, HAUT); glied(k, el, hand, .078f * s, .056f * s, .04f * s, HAUT); { V pd = dreh(v(i * .10f, i < 0 ? .16f : .0f, -.75f), yaw); kasten(k, add(hand, mul(nrm(pd), .045f * s)), pd, .080f * s, .024f * s, .070f * s, .020f * s, HAUT); for (int q = -2; q < 3; q++) glied(k, sub(hand, mul(nrm(pd), .03f * s)), add(add(hand, mul(nrm(pd), .10f * s)), dreh(v(q * .034f * s, .016f * s, 0), yaw)), .016f * s, .017f * s, .02f * s, HAUT); }
        for (int f = 0; f < 5; f++) { float w = (f - 2) * .36f; V d1 = nrm(dreh(v(sinf(w) + i * .12f, i < 0 ? .34f - .16f * abs(f - 2) : .10f - .14f * abs(f - 2), -.70f), yaw)), a = add(hand, add(mul(d1, .085f * s), dreh(v((f - 2) * .030f * s, 0, 0), yaw))), b = add(a, mul(d1, .27f * s)), c = add(b, mul(nrm(add(d1, v(0, -.85f, 0))), .40f * s)); glied(k, a, b, .026f * s, .019f * s, .045f * s, HAUT); glied(k, b, b, .025f * s, .025f * s, .02f * s, HAUT); glied(k, b, c, .020f * s, .003f * s, .008f * s, KRALLE); }
    }
    for (int i = 0; i < 7; i++) { V a = P(0, 1.10f + i * .13f, .56f - i * .075f); glied(k, a, add(a, dreh(v(0, .16f * s, .16f * s), yaw)), .04f * s, .006f * s, .04f * s, KRALLE); }
    k->mid = P(0, 1.2f, -.2f); k->rad = 2.25f * s;
    #undef P
}
static inline float rund(V p, const Glied *g) { V pa = sub(p, g->a), ba = sub(g->b, g->a); float h = cl(dot(pa, ba) / (dot(ba, ba) + 1e-9f), 0, 1); return len(sub(pa, mul(ba, h))) - (g->ra + (g->rb - g->ra) * h); }
static float bau(V p, int *m)                                               /* floor, ribbed pillars in two rows, arches, the wall at the far end with its mouth */
{
    float d = p.y; if (m) *m = BODEN;
    const float gap = 6.4f, X = 5.6f; float z = p.z + gap / 2 - gap * floorf((p.z + gap) / gap + 0.f) + gap / 2; z = p.z - gap * roundf(p.z / gap);
    float ax = fabsf(p.x), a = atan2f(z, ax - X), r = hypotf(ax - X, z), rib = .09f * cosf(a * 8 + p.y * .5f) + .06f * sinf(p.y * 2.1f + a * 2), base = .95f + .75f * expf(-p.y * 1.1f) + 1.1f * expf(-(12 - p.y) * .55f); float q = (r - base - rib) * .72f;
    float wall = 9.6f - ax - .35f * sinf(p.y * 1.3f) * sinf(p.z * 1.1f), rf = 13.5f - p.y - 3.f * cosf(p.x / 9.6f * 1.57f); float e = 46 - p.z; V qg = v(p.x - 1.8f, p.y, 0); float tor = hypotf(qg.x * .80f, fmaxf(qg.y - 6.0f, 0)) - 5.2f; e = fmaxf(e, -tor);
    float w = fminf(q, fminf(wall, fminf(rf, e))); if (w < d) { d = w; if (m) *m = STEIN; }
    return d;
}
static float welt(V p, int *m)
{
    float d = bau(p, m);
    for (int i = 0; i < nK; i++) {
        const Koerper *k = &K[i]; float b = len(sub(p, k->mid)) - k->rad; if (b > .6f) { if (b < d) d = fminf(d, b); if (b < d + 1e-6f && m) ; continue; }
        float D = 1e9f, best = 1e9f; int mm = 0; for (int j = 0; j < k->n; j++) { float e = rund(p, &k->g[j]); if (e < best) { best = e; mm = k->g[j].m; } D = smin(D, e, k->g[j].k); }
        for (int j = 0; j < k->nq; j++) { const Kasten *b = &k->q[j]; V w = sub(p, b->c); w = v(fabsf(dot(w, b->x)) - b->h.x, fabsf(dot(w, b->y)) - b->h.y, fabsf(dot(w, b->z)) - b->h.z); float e = len(v(fmaxf(w.x, 0), fmaxf(w.y, 0), fmaxf(w.z, 0))) + fminf(fmaxf(w.x, fmaxf(w.y, w.z)), 0) - b->r; if (e < D) { D = e; mm = b->m; } }
        if (D < d) { d = D; if (m) *m = mm; }
    }
    return d;
}
static float gehe(V o, V d, float max, int n, int *m) { float t = .02f; for (int i = 0; i < n && t < max; i++) { float h = welt(add(o, mul(d, t)), m); if (h < .0006f * t + .0006f) return t; t += h * .85f; } return max; }
static V normale(V p) { const float e = .004f; int m; float d = welt(p, &m); return nrm(v(welt(add(p, v(e, 0, 0)), &m) - d, welt(add(p, v(0, e, 0)), &m) - d, welt(add(p, v(0, 0, e)), &m) - d)); }
static float frei(V o, V d, float max) { float t = .05f, r = 1; for (int i = 0; i < 48 && t < max; i++) { float h = welt(add(o, mul(d, t)), NULL); if (h < .002f) return 0; r = fminf(r, 14 * h / t); t += cl(h, .03f, 1.4f); } return cl(r, 0, 1); }
static float spot(const Lampe *l, V p, V *dir, float *dist) { V q = sub(p, l->p); *dist = len(q); *dir = mul(q, 1 / (*dist + 1e-6f)); float c = dot(*dir, l->d); return ss(l->co, l->ci, c) + .012f * ss(.2f, .95f, c); }
static V HIMMEL = { .010f, .022f, .030f };
static V farbe(V p, V n, int m, V sicht, float *glanz)
{
    V alb = v(.20f, .22f, .23f); float rau = .25f; *glanz = 0;
    if (m == BODEN) { int c = ((int)floorf(p.x / 1.6f) + (int)floorf(p.z / 1.6f)) & 1; float f = fbm(mul(p, 1.3f)); float fx = fabsf(p.x / 1.6f - roundf(p.x / 1.6f)), fz = fabsf(p.z / 1.6f - roundf(p.z / 1.6f)), fuge = ss(.0f, .012f, fminf(fx, fz)); alb = c ? v(.40f, .38f, .34f) : v(.035f, .04f, .045f); alb = lerp(alb, v(.050f, .052f, .05f), .62f * ss(.40f, .66f, fbm(add(mul(p, .55f), v(7, 0, 2))))); alb = mul(alb, (.45f + .8f * f) * (.35f + .65f * fuge) * (.22f + .78f * ss(-3.2f, 1.2f, p.x + p.z * .10f))); *glanz = .10f + .55f * ss(.46f, .60f, fbm(mul(p, .45f))); rau = .5f; }
    else if (m == STEIN) { float f = fbm(mul(p, 1.7f)), g = fbm(mul(p, 6)); alb = lerp(v(.13f, .13f, .13f), v(.36f, .28f, .22f), f); alb = mul(alb, .45f + 1.0f * g); alb = lerp(alb, v(.30f, .06f, .035f), .5f * ss(.60f, .74f, fbm(v(p.x * 2.2f, p.y * .8f, p.z * 2.2f)))); }
    else if (m == STOFF) alb = v(.045f, .05f, .045f); else if (m == PANZER) { alb = v(.085f, .09f, .095f); rau = .8f; } else if (m == WAFFE) { alb = v(.08f, .08f, .09f); rau = .7f; }
    else if (m == HAUT) alb = mul(v(.27f, .23f, .20f), .5f + .9f * fbm(mul(p, 3))); else if (m == KRALLE) { alb = v(.72f, .66f, .55f); rau = .6f; }
    else if (m == AUGE) { return v(9.0f, .45f, .10f); }
    V o = add(p, mul(n, .02f)); float ao = 1; for (int i = 1; i < 5; i++) { float h = .16f * i * i; ao -= (h - welt(add(o, mul(n, h)), NULL)) * .32f / (i * i); } ao = cl(ao, 0, 1);
    V c = had(alb, mul(HIMMEL, ao * (1.1f + 1.1f * n.y) * (m >= HAUT ? .25f : 1))); c = add(c, had(alb, mul(v(.012f, .035f, .045f), ao * fmaxf(0, n.z) )));
    if (m >= STOFF) { float r = powf(1 - fmaxf(-dot(n, sicht), 0), 3.2f) * (.25f + .75f * ss(-.3f, .8f, n.y + .5f * n.x)); c = add(c, mul(v(.10f, .17f, .20f), r * (m >= HAUT ? .95f : .34f) * ao)); }
    for (int i = 0; i < nL; i++) { V d; float s, k = spot(&L[i], p, &d, &s); if (k <= .0005f) continue; float nl = -dot(n, d); if (nl <= 0) continue; float sh = frei(o, mul(d, -1), s - .25f); if (sh <= 0) continue; V h = nrm(sub(mul(d, -1), sicht)); float sp = powf(fmaxf(dot(n, h), 0), 26) * rau; float e = k * sh * 58 / (1.4f + s * s * .20f); c = add(c, mul(had(add(mul(alb, nl), v(sp, sp, sp)), L[i].c), e)); }
    return c;
}
static V nebel(V o, V d, float t, float j, int n)                           /* light that hangs in the dust between here and there */
{
    V s = v(0, 0, 0); float tr = 1, max = fminf(t, 52), dt = max / n;
    for (int i = 0; i < n; i++) { float a = (i + j) * dt; V p = add(o, mul(d, a)); float dens = (.013f + .026f * ss(.35f, .75f, fbm(add(mul(p, .42f), v(3, 0, 0))))) * (1 + 1.4f * expf(-p.y * .7f)); V l = mul(v(.010f, .024f, .032f), .55f); { float g = 1.9f * ss(15.4f, 17.6f, p.z) * (1 - .93f * ss(18.4f, 21, p.z)) * expf(-((p.x - 2.6f) * (p.x - 2.6f) / 70 + (p.y - 7.0f) * (p.y - 7.0f) / 75)); l = add(l, mul(v(.10f, .27f, .30f), g * 1.25f)); }
        for (int q = 0; q < nL; q++) { V w; float z, k = spot(&L[q], p, &w, &z); if (k < .004f) continue; float sh = frei(p, mul(w, -1), z - .25f); l = add(l, mul(L[q].c, k * sh * 21 * ss(.05f, .8f, z) / (1.0f + z * z * .21f))); }
        s = add(s, mul(l, tr * dens * dt)); tr *= expf(-dens * dt * .9f); }
    return s;
}
static V strahl(V o, V d, int tief, float j)
{
    int m = 0; float t = gehe(o, d, 70, 260, &m); V p = add(o, mul(d, t)), c = mul(HIMMEL, .3f);
    if (t < 69) { float g; V n = normale(p); if (m == BODEN) { float w = .05f; n = nrm(add(n, v((noise(mul(p, 5)) - .5f) * w, 0, (noise(add(mul(p, 5), v(9, 9, 9))) - .5f) * w))); } c = farbe(p, n, m, d, &g);
        if (tief && g > .02f) { V r = sub(d, mul(n, 2 * dot(d, n))); float fr = g * (.12f + .88f * powf(1 - fmaxf(-dot(d, n), 0), 4)); c = add(c, mul(strahl(add(p, mul(n, .03f)), r, 0, j), fr)); } }
    float tr = expf(-t * .028f); return add(mul(c, tr), nebel(o, d, t, j, tief ? NS : 14));
}
static const struct { V o, z; float f; const char *n; } A[] = {
    { { -1.6f, 1.55f, -8.2f }, { .4f, 3.0f, 12 }, 1.15f, "hinter der Gruppe, Augenhoehe" }, { { -2.4f, .62f, -5.9f }, { -5.0f, 3.85f, 12 }, .98f, "tief am Boden" }, { { -3.4f, 5.4f, -10.5f }, { 1.2f, 2.0f, 10 }, 1.3f, "erhoeht" },
    { { -4.4f, 1.8f, 1.2f }, { 3.4f, 3.2f, 13 }, 1.05f, "seitlich, nah am Wesen" }, { { .6f, 1.1f, -13.5f }, { .2f, 4.4f, 12 }, 1.6f, "weit weg, lang" }, { { 1.4f, 2.4f, -4.6f }, { 1.0f, 4.2f, 14 }, .80f, "dicht hinter der Gruppe, weiter Winkel" } };
int main(int ac, char **av)
{
    const int W = atoi(av[1]), H = atoi(av[2]), a = atoi(av[3]), S = ac > 5 ? atoi(av[5]) : 1;
    const V w0 = v(.95f, 0, 14.2f); const float wg = 5.0f; wesen(w0, wg, .10f); const V kopf = add(w0, v(.02f * wg, 1.46f * wg, -.66f * wg)), pranke = add(w0, v(-.86f * wg, 1.36f * wg, -.98f * wg)), rechts = add(w0, v(.62f * wg, .98f * wg, -1.05f * wg)), schulter = add(w0, v(.40f * wg, 1.92f * wg, 0));
    mensch(v(-.50f, 0, .7f), .06f, add(kopf, v(0, -.1f, 0)), false, 1.0f, 1.0f, v(1, .84f, .58f)); s_funk = true; mensch(v(.92f, 0, 1.9f), .10f, add(rechts, v(0, .1f, 0)), true, 1.0f, 1.0f, v(1, .88f, .66f)); s_funk = false;
    mensch(v(1.40f, 0, -.1f), .0f, schulter, false, 1.32f, 1.12f, v(.40f, .50f, .58f)); mensch(v(-2.62f, 0, 2.7f), .02f, add(pranke, v(.1f, .1f, 0)), false, .94f, .97f, v(1, .82f, .56f));
    V o = A[a].o, f = nrm(sub(A[a].z, o)), r = nrm(cross(v(0, 1, 0), f)), u = cross(f, r); float aus[4] = { -1 }; if (getenv("AUS")) sscanf(getenv("AUS"), "%f,%f,%f,%f", aus, aus + 1, aus + 2, aus + 3); float *B = malloc(sizeof(float) * W * H * 3);
    #pragma omp parallel for schedule(dynamic, 4)
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { V c = v(0, 0, 0); if (aus[0] >= 0 && (x < aus[0] * W || y < aus[1] * H || x >= aus[2] * W || y >= aus[3] * H)) { B[(y * W + x) * 3] = B[(y * W + x) * 3 + 1] = B[(y * W + x) * 3 + 2] = 0; continue; } for (int s = 0; s < S; s++) { float jx = hf(x, y, s * 3 + 1), jy = hf(x, y, s * 3 + 2), j = hf(x, y, s * 3 + 3), X = ((x + jx) * 2 - W) / H, Y = -((y + jy) * 2 - H) / H; V d = nrm(add(mul(f, A[a].f * 1.6f), add(mul(r, X), mul(u, Y)))); V q = strahl(o, d, 1, j); c = add(c, v(fminf(q.x, 2.6f), fminf(q.y, 2.6f), fminf(q.z, 2.6f))); } B[(y * W + x) * 3] = c.x / S; B[(y * W + x) * 3 + 1] = c.y / S; B[(y * W + x) * 3 + 2] = c.z / S; }
    FILE *q = fopen(av[4], "wb"); fprintf(q, "PF\n%d %d\n-1.0\n", W, H); fwrite(B, 4, (size_t)W * H * 3, q); fclose(q);
    for (int i = 0; i < nK; i++) { V p = sub(i < 4 ? K[i].mid : K[i].mid, o); float z = dot(p, f), X = dot(p, r) / z * A[a].f * 1.6f, Y = dot(p, u) / z * A[a].f * 1.6f; printf("%s x %.2f y %.2f hoehe %.2f | ", i ? "Mensch" : "Wesen", .5f + X * H / W / 2, .5f - Y / 2, (i ? 1.75f : 9.f) / z * A[a].f * 1.6f / 2); } printf("%s\n", A[a].n); return 0;
}
