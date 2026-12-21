// Grid ray casting through the original 23 x 23 x 20 cell map. Written for GLSL 330 and GLSL ES 300.
precision highp float;
precision highp int;
precision highp usampler3D;
precision highp sampler3D;
precision highp sampler2DArray;

uniform usampler3D uMap;        // plane 1 of the original map, one 32 bit word per cell
uniform usampler3D uSky;        // bits 0-3: sky can be seen from here towards N, E, S, W
uniform sampler3D uAnim;        // r door opening, g lift platform height
uniform sampler3D uLight;       // baked light, premultiplied; a = 0 inside walls
uniform sampler2DArray uTex;
uniform sampler2D uPano;        // r = horizon silhouette, g = planet
uniform vec3 uSkyCol[44];
uniform vec3 uPlanetCol[44];
uniform float uTime;
uniform int uStyle, uSkyNum, uFx;
uniform float uPix;             // view width of one pixel at distance 1
uniform vec3 uEye;
uniform int uNB;                // blocks being pushed
uniform vec4 uPush[8];           // lower corner
uniform uint uPushLook[8];          // the word of their cell
uniform float uNear;
uniform sampler2D uAtlas;       // pictures of figures and things
uniform vec4 uPipe;             // the pipe among them: upper left corner, width in pixels; radius in cells
uniform vec4 uSun;              // xyz direction to the light in the sky, w strength
uniform vec3 uSunCol;
uniform vec4 uFog;              // rgb, density
uniform int uNL;
uniform vec4 uLP[12];           // position, radius
uniform vec4 uLC[12];           // colour, 1 = casts shadows
uniform vec4 uLD[12];           // direction, cos of the cone edge (-2 = point light)

const ivec3 GRID = ivec3(23, 23, 20);
const int L_WALL = 0, L_TOP = 1, L_UNDER = 2, L_CRATE = 3, L_CRATETOP = 4, L_FLOOR = 5, L_LIFT = 6, L_STAIN = 7, L_DOOR = 8,
          L_FRAME = 9, L_STEP = 10, L_BTN = 11, L_TEXT = 13, L_PIPE = 99;

uint cell(ivec3 p) { return texelFetch(uMap, p, 0).r; }
bool inside(ivec3 p) { return all(greaterThanEqual(p, ivec3(0))) && all(lessThan(p, GRID)); }
uint blk(uint c) { return (c & 2u) != 0u ? (c >> 11) & 63u : 99u; }
bool edge(uint c) { return (c & 0x42u) == 0x40u; }

// crisp original pixels with clean edges; px = texels per screen pixel
vec4 tex(int layer, vec2 uv, float px, float maxuv) {
    vec2 p = clamp(uv, 0.0, 1.0) * 80.0 * maxuv;
    if (px < 1.0) {
        vec2 i = floor(p), f = p - i;
        float w = max(px, 1e-3);
        f = clamp(f / w, 0.0, 0.5) + clamp((f - 1.0) / w + 0.5, 0.0, 0.5);
        p = clamp(i + f, vec2(0.5), vec2(80.0 * maxuv - 0.5));
    }
    return textureLod(uTex, vec3(p / 80.0, float(layer)), max(0.0, log2(px)));
}

struct Hit { float t; vec3 n; vec2 uv; int layer; float maxuv; uint last; ivec3 cell; };

bool box(vec3 ro, vec3 ird, vec3 a, vec3 b, inout float best, inout vec3 n) {
    vec3 t0 = (a - ro) * ird, t1 = (b - ro) * ird, mn = min(t0, t1), mx = max(t0, t1);
    float tn = max(mn.x, max(mn.y, mn.z)), tf = min(mx.x, min(mx.y, mx.z));
    if (tn > tf || tn < 0.0 || tn >= best) return false;
    best = tn;
    n = tn == mn.x ? vec3(-sign(ird.x), 0, 0) : tn == mn.y ? vec3(0, -sign(ird.y), 0) : vec3(0, 0, -sign(ird.z));
    return true;
}
vec2 sideuv(vec3 q, vec3 n) {           // never mirrored, seen from outside
    if (n.x != 0.0) return vec2(n.x < 0.0 ? q.y : 1.0 - q.y, 1.0 - q.z);
    if (n.y != 0.0) return vec2(n.y > 0.0 ? q.x : 1.0 - q.x, 1.0 - q.z);
    return q.xy;
}

// a round pipe through the middle of a cell, from height z0 to z1. The picture of the original always faces the viewer, so its shading goes with the view; its rings stay where they are.
bool pipe(vec3 ro, vec3 rd, vec3 o, float z0, float z1, inout float best, inout Hit h) {
    vec2 c = o.xy + 0.5 - ro.xy;
    float a = dot(rd.xy, rd.xy), side = (c.x * rd.y - c.y * rd.x) / sqrt(a), r = uPipe.w;
    if (abs(side) >= r) return false;
    float t = (dot(c, rd.xy) - sqrt((r * r - side * side) * a)) / a, z = ro.z + rd.z * t - o.z, u = 0.5 + side / (2.0 * r);
    if (t < 0.0) return false;
    if (z >= z0 && z <= z1) {
        if (t >= best) return false;
        vec2 uv = vec2(u, clamp(1.0 - z, 0.0, 0.999));
        if (texelFetch(uAtlas, ivec2(uPipe.xy + uv * vec2(uPipe.z, 60.0)), 0).a < 0.5) {                        // some rows of the picture are a little narrower: take the next pixel inwards
            uv.x += (u < 0.5 ? 2.0 : -2.0) / uPipe.z;
            if (texelFetch(uAtlas, ivec2(uPipe.xy + uv * vec2(uPipe.z, 60.0)), 0).a < 0.5) return false;
        }
        best = t; h.n = vec3((ro.xy + rd.xy * t - o.xy - 0.5) / r, 0.0); h.uv = uv; h.layer = L_PIPE; h.maxuv = 1.0;
        return true;
    }
    if (z < z1 || rd.z >= 0.0) return false;                                    // the open end, seen from above
    t = (o.z + z1 - ro.z) / rd.z;
    if (t < 0.0 || t >= best || length(ro.xy + rd.xy * t - o.xy - 0.5) >= r) return false;
    best = t; h.n = vec3(0, 0, 1); h.uv = vec2(u, 0.5); h.layer = L_PIPE; h.maxuv = 1.0;
    return true;
}

// things that fill only a part of their cell: stairs, doors, door frames, lift platforms
bool parts(vec3 ro, vec3 rd, vec3 ird, ivec3 p, uint c, float tmax, inout Hit h) {
    vec3 o = vec3(p), n;
    float best = tmax;
    bool hit = false;
    uint b = blk(c), aux = (c & 32u) != 0u ? c >> 28 : 99u;
    int dir = -1;
    float base = 0.0;
    if (b >= 16u && b <= 19u) { dir = int(b) - 16; base = 0.5; } else if (aux >= 8u && aux <= 11u) dir = int(aux) - 8;
    if (dir >= 0) {
        for (int k = 0; k < 4; k++) {
            float s = float(k) * 0.125 + (base > 0.0 ? 0.0 : 0.5), z1 = base + float(k + 1) * 0.125;
            vec3 a = o, e = o + vec3(1, 1, z1);
            if (dir == 0) e.y = o.y + 1.0 - s; else if (dir == 1) a.x = o.x + s; else if (dir == 2) a.y = o.y + s; else e.x = o.x + 1.0 - s;
            if (box(ro, ird, a, e, best, n)) {
                vec3 q = ro + rd * best - o;
                float u = dir == 0 ? q.x : dir == 1 ? q.y : dir == 2 ? 1.0 - q.x : 1.0 - q.y;
                float f = dir == 0 ? 1.0 - q.y : dir == 1 ? q.x : dir == 2 ? q.y : 1.0 - q.x;
                hit = true; h.n = n; h.maxuv = 1.0;
                bool riser = abs(n.x) + abs(n.y) > 0.5 && ((dir == 0 || dir == 2) == (n.y != 0.0));
                if (n.z > 0.5) { h.layer = L_STEP; h.uv = vec2(u, (3.0 - float(k) + 0.12 + 0.35 * (1.0 - fract(f * 8.0))) * 0.25); }
                else if (riser) { h.layer = L_STEP; h.uv = vec2(u, (3.0 - float(k) + 0.45 + 0.5 * clamp((z1 - q.z) / 0.125, 0.0, 1.0)) * 0.25); }
                else { h.layer = L_WALL; h.uv = sideuv(q, n); }
            }
        }
    }
    if (b == 20u || b == 21u) {
        float open = texelFetch(uAnim, p, 0).r * 0.5;
        vec3 a = b == 20u ? vec3(0, 0.44, 0) : vec3(0.44, 0, 0), e = b == 20u ? vec3(1, 0.56, 1) : vec3(0.56, 1, 1);
        for (int k = 0; k < 2; k++) {
            vec3 a1 = a, e1 = e;
            if (k == 0) e1.z = 0.5 - open; else a1.z = 0.5 + open;
            float was = best;
            if (open < 0.499 && box(ro, ird, o + a1, o + e1, best, n)) {
                vec3 q = ro + rd * best - o;
                vec2 uv = sideuv(q, n);
                uv.y += k == 0 ? -open : open;
                if (n.z == 0.0 && texelFetch(uTex, ivec3(ivec2(clamp(uv, 0.0, 0.999) * 60.0), L_DOOR), 0).a < 0.5) { best = was; continue; }   // glass and lattice doors
                hit = true; h.n = n; h.layer = L_DOOR; h.maxuv = 0.75;
                h.uv = uv;
            }
        }
    }
    if (aux == 12u || aux == 13u) {
        vec3 a = aux == 12u ? vec3(0, 0.41, 0) : vec3(0.41, 0, 0), e = aux == 12u ? vec3(1, 0.59, 1) : vec3(0.59, 1, 1);
        for (int k = 0; k < 2; k++) {
            vec3 a1 = a, e1 = e;
            if (k == 0) e1.z = 0.06; else a1.z = 0.934;         // the door is 52 of 60 pixels high, the frame covers the rest
            if (box(ro, ird, o + a1, o + e1, best, n)) {
                vec3 q = ro + rd * best - o;
                hit = true; h.n = n; h.layer = L_FRAME; h.maxuv = 0.75;
                h.uv = sideuv(q, n);
                h.uv.y = k == 0 ? 0.94 + clamp(h.uv.y - 0.94, 0.0, 0.06) : clamp(h.uv.y, 0.0, 0.066);
                if (n.z != 0.0) h.uv = vec2(aux == 12u ? q.x : q.y, k == 0 ? 0.93 : 0.06);
            }
        }
    }
    if (b == 7u && pipe(ro, rd, o, 0.0, 1.0, best, h)) hit = true;
    if ((c & 0x601u) == 0x401u) {
        float z = texelFetch(uAnim, p, 0).g;
        if (z > 0.02 && pipe(ro, rd, o, 0.0, z - 0.06, best, h)) hit = true;    // the piston below the platform
        if (box(ro, ird, o + vec3(0.0, 0.0, z - 0.07), o + vec3(1, 1, z + 0.003), best, n)) {
            vec3 q = ro + rd * best - o;
            hit = true; h.n = n; h.layer = L_LIFT; h.maxuv = 1.0;
            h.uv = n.z != 0.0 ? q.xy : vec2(sideuv(q, n).x, 0.97);
        }
    }
    if (hit) { h.t = best; h.cell = p; }
    return hit;
}

// 1 on the axis k, 0 elsewhere: some drivers (Adreno 840) compute wrong pictures from a vector with a changing index such as p[k]
vec3 axis(int k) { return vec3(equal(ivec3(k), ivec3(0, 1, 2))); }

// rd need not be normalized, t counts in units of rd
bool grid(vec3 ro, vec3 rd, float tmax, out Hit h) {
    rd = mix(rd, vec3(1e-6), lessThan(abs(rd), vec3(1e-6)));
    vec3 ird = 1.0 / rd, td = abs(ird);
    ivec3 st = ivec3(sign(rd)), p = ivec3(floor(ro));
    vec3 tm = (vec3(p) + max(vec3(st), 0.0) - ro) * ird;
    float t = 0.0;
    int ax = -1;
    bool past = false;
    h.last = inside(p) ? texelFetch(uSky, p, 0).r : 15u;
    h.t = tmax; h.n = vec3(0); h.uv = vec2(0); h.layer = -1; h.maxuv = 1.0; h.cell = p;
    for (int i = 0; i < 70; i++) {
        if (!inside(p) || t > tmax) return false;
        uint c = cell(p), b = blk(c);
        if (edge(c)) {                                                          // the rim of the map shows sky, but only beside the viewer: from above one sees the roof of what lies below, from below what is built higher up
            if (st.z > 0 ? p.z <= int(floor(uEye.z)) : p.z >= int(floor(uEye.z))) return false;
            past = past || st.z > 0;
        }
        vec3 q = ro + rd * t - vec3(p);
        if (ax == 2 && st.z > 0 && (c & 0x601u) == 1u) {                        // floor plate from below
            h.t = t; h.n = vec3(0, 0, -1); h.uv = q.xy; h.layer = L_FLOOR; h.cell = p; return true;
        }
        if (b <= 1u && ax >= 0) {
            h.t = t; h.cell = p;
            h.n = -vec3(st) * axis(ax);
            h.uv = sideuv(q, h.n);
            if (b == 1u) h.layer = ax == 2 ? L_CRATETOP : L_CRATE;
            else if (ax == 2) h.layer = st.z < 0 ? L_TOP : L_UNDER;
            else {
                h.layer = L_WALL;
                if ((c & 8u) != 0u) { uint k = (c >> 19) & 3u; h.layer = k == 0u ? L_TEXT + int((c >> 23) & 31u) : L_BTN + int(k) - 1; }
            }
            return true;
        }
        int nx = tm.x < tm.y ? (tm.x < tm.z ? 0 : 2) : (tm.y < tm.z ? 1 : 2);
        float to = dot(tm, axis(nx));
        if (b == 7u || (b >= 16u && b <= 21u) || ((c & 32u) != 0u && (c >> 28) >= 8u) || (c & 0x601u) == 0x401u) {
            if (parts(ro, rd, ird, p, c, min(to + 1e-4, tmax), h)) return true;
        }
        if (nx == 2 && st.z < 0 && (c & 1u) != 0u) {                            // floor plate from above
            uint f = (c >> 9) & 3u;
            vec2 g = (ro + rd * to).xy - vec2(p.xy);
            if (f == 0u) { h.t = to; h.n = vec3(0, 0, 1); h.uv = g; h.layer = L_FLOOR; h.cell = p; return true; }
            if (f == 3u && texelFetch(uTex, ivec3(ivec2(clamp(g, 0.0, 0.999) * 80.0), L_STAIN), 0).a > 0.5) {
                h.t = to; h.n = vec3(0, 0, 1); h.uv = g; h.layer = L_STAIN; h.cell = p; return true;
            }
        }
        if (!past) h.last = texelFetch(uSky, p, 0).r;                           // the cells behind the rim know nothing about the sky
        t = to; ax = nx; p += st * ivec3(axis(nx)); tm += td * axis(nx);
    }
    return false;
}

// the grid, and blocks on their way from one cell to the next
bool trace(vec3 ro, vec3 rd, float tmax, out Hit h) {
    bool any = grid(ro, rd, tmax, h);
    if (uNB == 0) return any;
    vec3 d = mix(rd, vec3(1e-6), lessThan(abs(rd), vec3(1e-6))), ird = 1.0 / d, n;
    float best = any ? h.t : tmax;
    for (int i = 0; i < uNB; i++) {
        vec3 o = uPush[i].xyz;
        if (!box(ro, ird, o, o + 1.0, best, n)) continue;
        vec3 q = ro + d * best - o;
        uint c = uPushLook[i];
        any = true;
        h.t = best; h.n = n; h.uv = sideuv(q, n); h.maxuv = 1.0; h.cell = ivec3(floor(o + 0.5 + n * 0.6));
        if (blk(c) == 1u) h.layer = n.z != 0.0 ? L_CRATETOP : L_CRATE;
        else if (n.z != 0.0) h.layer = n.z > 0.0 ? L_TOP : L_UNDER;
        else { uint k = (c >> 19) & 3u; h.layer = (c & 8u) == 0u ? L_WALL : k == 0u ? L_TEXT + int((c >> 23) & 31u) : L_BTN + int(k) - 1; }
    }
    return any;
}

// 1 = free path
float visible(vec3 ro, vec3 rd, float tmax) {
    rd = mix(rd, vec3(1e-6), lessThan(abs(rd), vec3(1e-6)));
    vec3 ird = 1.0 / rd, td = abs(ird);
    ivec3 st = ivec3(sign(rd)), p = ivec3(floor(ro));
    vec3 tm = (vec3(p) + max(vec3(st), 0.0) - ro) * ird;
    int ax = -1;
    float t = 0.0;
    for (int i = 0; i < 60; i++) {
        if (t > tmax || !inside(p)) return 1.0;
        uint c = cell(p), b = blk(c);
        if (edge(c)) return 1.0;
        if (b <= 1u && ax >= 0) return 0.0;
        if (ax == 2 && st.z > 0 && (c & 0x601u) == 1u) return 0.0;
        int nx = tm.x < tm.y ? (tm.x < tm.z ? 0 : 2) : (tm.y < tm.z ? 1 : 2);
        float to = dot(tm, axis(nx));
        if (b == 20u || b == 21u) {
            vec3 m = b == 20u ? vec3(0, 1, 0) : vec3(1, 0, 0);
            float q = (dot(vec3(p), m) + 0.5 - dot(ro, m)) * dot(ird, m);
            if (q > t && q < to && q < tmax && abs(ro.z + rd.z * q - float(p.z) - 0.5) > texelFetch(uAnim, p, 0).r * 0.5) return 0.0;
        }
        if ((c & 0x601u) == 0x401u) {
            float q = (float(p.z) + texelFetch(uAnim, p, 0).g - ro.z) * ird.z;
            if (q > t && q < to && q < tmax) return 0.0;
        }
        if (nx == 2 && st.z < 0 && (c & 0x601u) == 1u && to < tmax) return 0.0;
        t = to; ax = nx; p += st * ivec3(axis(nx)); tm += td * axis(nx);
    }
    return 1.0;
}

vec3 sky(vec3 d, uint seen) {
    float e = d.z / max(length(d.xy), 1e-4), a = atan(d.x, -d.y) * 0.63661977;  // 0 N, 1 E, 2 S, 3 W
    a = mod(a + 4.0, 4.0);
    int q = int(mod(floor(a + 0.5), 4.0));
    bool see = e > 1.2 ? seen != 0u : ((seen >> q) & 1u) != 0u;
    if (uSkyNum == 0 || !see) return vec3(0);
    float y = clamp(42.0 - e * 120.0, 0.0, 43.0);
    int i = int(y);
    vec3 c = uFx == 1 ? mix(uSkyCol[i], uSkyCol[min(i + 1, 43)], fract(y)) : uSkyCol[i];
    float el = clamp(e, 0.0, 3.0);
    if (uFx == 1) {                                                             // stars in the dark part of the sky
        vec3 n = normalize(d) * 90.0, g = floor(n);
        float r = fract(sin(dot(g, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
        float lum = dot(c, vec3(0.4, 0.5, 0.2)), dst = length(fract(n) - 0.5);
        if (r > 0.993) c += vec3(0.9, 0.95, 1.0) * smoothstep(0.42, 0.1, dst) * clamp(0.35 - lum, 0.0, 0.35) * 2.4 * (0.75 + 0.25 * sin(uTime * 2.0 + r * 900.0));
    }
    float s = a - 2.0;                                                          // planet in the south
    vec2 pl = vec2(s * 1.5707963 * 120.0 + 51.0, 42.0 - e * 120.0);
    if (pl.x >= 0.0 && pl.x < 96.0 && pl.y >= 0.0 && pl.y < 42.0 && texelFetch(uPano, ivec2(pl.x, 32.0 + pl.y), 0).r > 0.5) c = uPlanetCol[int(pl.y)];
    float u = fract((a + 0.5) * 0.25) * 576.0, v = 30.0 - e * 120.0;            // the map's own skyline
    if (v >= 31.5) return uFx == 1 ? sqrt(uFog.rgb) * 0.8 : vec3(0);
    if (v >= 0.0 && texelFetch(uPano, ivec2(u, v), 0).r > 0.5) c = uFx == 1 ? mix(c * 0.10, sqrt(uFog.rgb) * 0.8, smoothstep(14.0, 31.0, v) * 0.8) : vec3(0);
    return c + (uFx == 1 ? uSkyCol[42] * exp(-el * 14.0) * 0.12 : vec3(0));
}

vec3 baked(vec3 p) {
    vec4 l = texture(uLight, p / vec3(GRID));
    vec3 c = l.rgb / max(l.a, 0.04) * 2.0;
    return c / (1.0 + 0.4 * max(c.r, max(c.g, c.b)));
}
float solidc(ivec3 p) { return inside(p) && blk(cell(p)) <= 1u ? 1.0 : 0.0; }
float corner(vec3 P, vec3 n) {                                                  // darkening in corners, from the neighbouring cells
    ivec3 c = ivec3(floor(P + n * 0.5)), ni = ivec3(round(n));
    ivec3 a = ni.x != 0 ? ivec3(0, 1, 0) : ivec3(1, 0, 0), b = ni.z != 0 ? ivec3(0, 1, 0) : ivec3(0, 0, 1);
    vec3 f = fract(P);
    float u = dot(f, vec3(a)), v = dot(f, vec3(b));
    float l = solidc(c - a), r = solidc(c + a), d = solidc(c - b), t = solidc(c + b);
    float s = max(max(l * smoothstep(0.38, 0.0, u), r * smoothstep(0.62, 1.0, u)), 0.0), w = max(d * smoothstep(0.38, 0.0, v), t * smoothstep(0.62, 1.0, v));
    float k = 0.0;
    if (l + d < 0.5) k = max(k, solidc(c - a - b) * smoothstep(0.38, 0.0, length(vec2(u, v))));
    if (r + d < 0.5) k = max(k, solidc(c + a - b) * smoothstep(0.38, 0.0, length(vec2(1.0 - u, v))));
    if (l + t < 0.5) k = max(k, solidc(c - a + b) * smoothstep(0.38, 0.0, length(vec2(u, 1.0 - v))));
    if (r + t < 0.5) k = max(k, solidc(c + a + b) * smoothstep(0.38, 0.0, length(vec2(1.0 - u, 1.0 - v))));
    return (1.0 - 0.5 * s) * (1.0 - 0.5 * w) * (1.0 - 0.5 * k);
}

// n = surface, m = surface with relief from the texture, v = towards the eye
vec3 lighting(vec3 P, vec3 n, vec3 m, vec3 v, vec3 alb, float gloss, float ao, bool shadows) {
    vec3 amb = vec3(0.43, 0.41, 0.43) + baked(P + n * 0.45) * 0.85;
    vec3 c = alb * amb * ao * (0.82 + 0.18 * abs(n.z) + 0.08 * n.x);
    if (uSun.w > 0.0) {
        float d = dot(m, uSun.xyz);
        if (d > 0.0 && dot(n, uSun.xyz) > 0.0) c += alb * uSunCol * d * uSun.w * (shadows ? visible(P + n * 0.004, uSun.xyz, 60.0) : 1.0);
    }
    for (int i = 0; i < uNL; i++) {
        vec3 l = uLP[i].xyz - P;
        float d = length(l), r = uLP[i].w;
        if (d >= r) continue;
        l /= max(d, 1e-3);
        float k = 1.0 - (d / r) * (d / r);
        k = k * k / (1.0 + d * d * 0.7) * (0.2 + 0.8 * smoothstep(0.1, 1.7, d));
        if (uLD[i].w > -1.5) k *= smoothstep(uLD[i].w, mix(uLD[i].w, 1.0, 0.65), dot(-l, uLD[i].xyz));
        float g = max(dot(n, l), 0.0), e = max(dot(m, l), 0.0) * min(g * 6.0, 1.0);
        float s = gloss * pow(max(dot(m, normalize(l + v)), 0.0), 28.0) * min(g * 6.0, 1.0);
        if ((e + s) * k < 0.003) continue;
        if (shadows && uLC[i].w > 0.5) k *= visible(P + n * 0.004, l, d - 0.05);
        c += (alb * e + vec3(0.6) * s) * k * uLC[i].rgb;
    }
    return c;
}
vec3 fog(vec3 c, float d) { return mix(uFog.rgb, c, exp(-d * d * uFog.w)); }
