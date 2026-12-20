precision highp float;
in vec2 vNdc; out vec4 oCol; uniform sampler2D uA, uB, uC; uniform vec2 uOff; uniform int uFx; uniform vec4 uRects[4]; uniform vec4 uFlash[4]; uniform float uDim[4]; uniform int uN; uniform float uTime;
void main() {
    vec2 p = vNdc * 0.5 + 0.5; int k = -1; vec2 q = vec2(0);
    for (int i = 0; i < uN; i++) { vec2 r = (p - uRects[i].xy) / uRects[i].zw; if (all(greaterThanEqual(r, vec2(0))) && all(lessThanEqual(r, vec2(1)))) { k = i; q = r; } }
    if (k < 0) { oCol = vec4(0, 0, 0, 1); return; }
    vec2 s = p;
    if (uFlash[k].a < 0.0) { s += vec2(sin(q.y * 22.0 + uTime * 2.4), cos(q.x * 18.0 + uTime * 2.0)) * 0.004 * uRects[k].zw; s = clamp(s, uRects[k].xy + 0.001, uRects[k].xy + uRects[k].zw - 0.001); }
    vec3 c = texture(uA, s).rgb;
    if (uFx == 1) {
        c += texture(uB, s).rgb * 0.45 + texture(uC, s).rgb * 0.4;
        c *= 1.0 - 0.32 * dot(q - 0.5, q - 0.5) * 1.6;
    }
    if (uFlash[k].a < 0.0) c = c * vec3(0.35, 0.75, 0.8) + vec3(0.003, 0.022, 0.028); else c += uFlash[k].rgb * uFlash[k].a;
    if (uFx == 1) c = c * (1.0 + c * 0.12) / (1.0 + c * 0.55) * 1.28;
    oCol = vec4(sqrt(max(c, 0.0)) * uDim[k], 1);
}
