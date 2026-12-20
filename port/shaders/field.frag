in vec3 vP;
flat in vec4 vFace;
out vec4 oCol;                          // force fields: the dither pattern and rainbow of the original, as light
void main() {
    vec2 uv = vFace.x < 0.5 || vFace.x > 4.5 ? vP.xy : vFace.x < 1.5 || (vFace.x > 2.5 && vFace.x < 3.5) ? vP.xz : vP.yz;
    vec2 g = floor(uv * 40.0);
    float z = fract(vP.z * 0.75 - uTime * 0.35);
    vec3 rb = 0.5 + 0.5 * cos(6.2831853 * (z + vec3(0.0, 0.33, 0.67)));
    vec3 k = vFace.y < 2.5 ? vec3(0.15, 1.0, 0.3) : vFace.y < 3.5 ? vec3(0.6, 0.8, 1.2) : vFace.y < 5.5 ? vec3(1.2, 0.25, 0.8) : vec3(0.2, 0.8, 1.2);
    float on = mod(g.x + g.y, 2.0), d = length(vP - uEye);
    if (uFx == 0) { if (on < 0.5) discard; oCol = vec4(rb, 1) * 0.8; return; }
    float wave = 0.55 + 0.45 * sin(vP.z * 9.0 - uTime * 4.0 + sin(uv.x * 7.0 + uTime) * 1.5);
    vec3 c = mix(k, rb, 0.35) * (0.10 + 0.5 * on * wave);
    oCol = vec4(c * smoothstep(0.05, 0.5, d) * exp(-d * d * uFog.w), 0.06);
}
