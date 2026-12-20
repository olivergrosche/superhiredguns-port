precision highp float;
in vec2 vUV;                    // position around the muzzle in pixels of the gun, y up
out vec4 oCol;
uniform sampler2D uAtlas;
uniform vec3 uTint;
uniform float uGain;
uniform vec2 uPic, uDir;        // the original flash picture in the atlas, direction of the barrel on the screen
uniform float uJit;
int pick(vec2 p, vec2 d, float len, float wid) {                // the original picture (32 x 40, foot in the middle below) as a tongue of fire in direction d
    float a = dot(p, d) / len, b = dot(p, vec2(d.y, -d.x)) / wid;
    if (a < 0.0 || a >= 40.0 || b < -16.0 || b >= 16.0) return 0;
    vec4 t = texelFetch(uAtlas, ivec2(uPic + vec2(16.0 + b, 39.99 - a)), 0);
    return t.a < 0.5 ? 0 : int(floor(t.r * 3.0 + 0.5));
}
vec2 turn(vec2 d, float a) { float c = cos(a), s = sin(a); return vec2(d.x * c - d.y * s, d.x * s + d.y * c); }
void main() {
    vec2 p = floor(vUV) + 0.5;
    int a = pick(p, turn(uDir, uJit * 0.5), 1.05, 0.72), b = pick(p, turn(uDir, 1.35 + uJit), 0.55, 0.5), c = pick(p, turn(uDir, -1.45 + uJit), 0.46, 0.46), e = pick(p, -uDir, 0.22, 0.6);
    int k = a == 3 || b == 3 || c == 3 || e == 3 ? 3 : a == 1 || b == 1 || c == 1 || e == 1 ? 1 : max(max(a, b), max(c, e));
    if (k == 0) discard;
    vec3 q = k == 1 ? mix(uTint, vec3(1), 0.3) : k == 2 ? uTint : vec3(1);
    oCol = vec4(q * uGain, 1);
}
