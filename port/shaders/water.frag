in vec3 vP;
flat in vec4 vFace;
out vec4 oCol;                          // blending: one, one minus source alpha
vec3 look(vec3 ro, vec3 rd) {           // what a mirrored ray sees, cheap
    Hit h;
    if (!trace(ro, rd, 24.0, h)) { vec3 s = sky(rd, h.last); return s * s; }
    vec4 t = tex(h.layer, h.uv, 80.0 * h.t * uPix * 2.0, h.maxuv);
    return fog(t.rgb * t.rgb * (vec3(0.3) + baked(ro + rd * h.t + h.n * 0.45) * 0.85), h.t);
}
void main() {
    vec3 v = vP - uEye;
    float dist = length(v);
    v /= dist;
    vec3 deep = vec3(0.016, 0.10, 0.115);
    if (uFx == 0) { vec2 g = floor(vP.xy * 30.0 + vP.z * 30.0); oCol = mod(g.x + g.y, 2.0) < 1.0 ? vec4(vec3(0.07, 0.28, 0.2), 1.0) * 0.75 : vec4(vec3(0.02, 0.1, 0.1) * 0.5, 0.5); return; }
    vec2 p = floor(vP.xy * 40.0) / 40.0;
    vec2 g = vec2(cos(p.x * 9.0 + uTime * 1.3 + sin(p.y * 5.0 + uTime)), cos(p.y * 11.0 - uTime * 1.1 + sin(p.x * 4.0 - uTime * 0.7))) * 0.035
           + vec2(sin((p.x + p.y) * 23.0 + uTime * 2.3), cos((p.x - p.y) * 19.0 - uTime * 2.0)) * 0.02;
    bool top = vFace.x < 0.5;
    vec3 n = top ? normalize(vec3(g, 1.0)) : vFace.x < 1.5 ? vec3(0, -1, 0) : vFace.x < 2.5 ? vec3(1, 0, 0) : vFace.x < 3.5 ? vec3(0, 1, 0) : vec3(-1, 0, 0);
    if (dot(n, v) > 0.0) n = -n;
    Hit h;
    float depth = trace(vP + v * 0.002, v, 8.0, h) ? h.t : 8.0;
    float a = 1.0 - exp(-depth * 1.15), fr = 0.04 + 0.8 * pow(1.0 - clamp(-dot(v, n), 0.0, 1.0), 4.0);
    vec3 c = deep * (0.2 + baked(vP + vec3(0, 0, 0.2)) * 1.1);
    if (top && uEye.z > vP.z) c = c * a * (1.0 - fr) + look(vP + vec3(0, 0, 0.004), reflect(v, n)) * fr; else { c *= a; fr *= 0.3; }
    for (int i = 0; i < uNL; i++) {
        vec3 l = uLP[i].xyz - vP;
        float d = length(l);
        if (d > uLP[i].w) continue;
        l /= d;
        float k = 1.0 - d / uLP[i].w;
        if (uLD[i].w > -1.5) k *= smoothstep(uLD[i].w, mix(uLD[i].w, 1.0, 0.65), dot(-l, uLD[i].xyz));
        c += uLC[i].rgb * k * (deep * 1.5 * a + pow(max(dot(n, normalize(l - v)), 0.0), 120.0) * 1.6);
    }
    float foam = 0.0;                   // bright line where the water meets a wall
    if (top) { vec2 f = fract(vP.xy); ivec3 q = ivec3(floor(vP - vec3(0, 0, 0.02)));
        float w = 0.035 + 0.02 * sin(uTime * 2.0 + (vP.x + vP.y) * 9.0);
        if ((f.x < w && solidc(q - ivec3(1, 0, 0)) > 0.5) || (f.x > 1.0 - w && solidc(q + ivec3(1, 0, 0)) > 0.5) || (f.y < w && solidc(q - ivec3(0, 1, 0)) > 0.5) || (f.y > 1.0 - w && solidc(q + ivec3(0, 1, 0)) > 0.5)) foam = 0.5; }
    c += foam * vec3(0.25, 0.42, 0.42) * (0.3 + baked(vP + vec3(0, 0, 0.2)));
    float f = exp(-dist * dist * uFog.w), A = clamp(a * (1.0 - fr) + fr + foam * 0.4, 0.0, 1.0);
    oCol = vec4(mix(uFog.rgb * A, c, f), A);
}
