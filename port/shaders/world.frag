in vec2 vNdc;
out vec4 oCol;
uniform vec3 uF, uR, uU;
uniform vec2 uTan;
uniform vec2 uZ;                // near, far

vec3 surface(Hit h, vec3 ro, vec3 rd, float len, bool main_) {
    vec3 P = ro + rd * h.t, v = -rd / len;
    float dist = h.t * len, px = 80.0 * h.maxuv * dist * uPix / sqrt(max(abs(dot(v, h.n)), 0.06));
    bool round_ = h.layer == L_PIPE;
    vec4 t = round_ ? texelFetch(uAtlas, ivec2(uPipe.xy + h.uv * vec2(uPipe.z, 60.0)), 0) : tex(h.layer, h.uv, px, h.maxuv);
    if (round_ && h.n.z > 0.5) t.rgb *= 0.35;
    vec3 alb = t.rgb * t.rgb;                                   // work in roughly linear light
    if (uFx == 0) return t.rgb * t.rgb * (round_ ? 0.95 : h.n.z != 0.0 ? 1.0 : h.n.x != 0.0 ? 0.72 : 0.9) * mix(0.35, 1.0, exp(-dist * 0.11));
    vec3 m = h.n;
    float gloss = uStyle == 2 ? 0.5 : uStyle >= 3 ? 0.6 : 0.15;
    if (h.layer == L_FLOOR) gloss = uStyle >= 3 ? 1.0 : 0.05;
    if (h.layer == L_DOOR || h.layer == L_FRAME || h.layer == L_CRATE || h.layer == L_CRATETOP) gloss = 0.6;
    if (h.layer == L_LIFT) gloss = 0.0;
    if (px < 1.5 && main_ && !round_) {                                    // relief: bright pixels stand out
        ivec2 q = ivec2(clamp(h.uv, 0.0, 0.999) * 80.0 * h.maxuv);
        const vec3 W = vec3(0.35, 0.5, 0.15);
        int M = int(80.0 * h.maxuv) - 1;
        float a = dot(texelFetch(uTex, ivec3(min(q + ivec2(1, 0), ivec2(M)), h.layer), 0).rgb, W) - dot(texelFetch(uTex, ivec3(max(q - ivec2(1, 0), ivec2(0)), h.layer), 0).rgb, W);
        float b = dot(texelFetch(uTex, ivec3(min(q + ivec2(0, 1), ivec2(M)), h.layer), 0).rgb, W) - dot(texelFetch(uTex, ivec3(max(q - ivec2(0, 1), ivec2(0)), h.layer), 0).rgb, W);
        vec3 tu = h.n.x != 0.0 ? vec3(0, -h.n.x, 0) : h.n.y != 0.0 ? vec3(h.n.y, 0, 0) : vec3(1, 0, 0);
        vec3 tv = h.n.z != 0.0 ? vec3(0, 1, 0) : vec3(0, 0, -1);
        m = normalize(h.n - (tu * a + tv * b) * 0.55 * smoothstep(1.5, 0.4, px));
    }
    vec3 c = lighting(P, h.n, m, v, alb, gloss, round_ ? 1.0 : corner(P, h.n), true);
    if (h.layer >= L_BTN && !round_) {                                     // screens and switches glow
        vec2 e = abs(h.uv - 0.5);
        if (max(e.x, e.y) < 0.27) c += alb * (h.layer >= L_TEXT ? 0.5 : 0.45) * (0.93 + 0.07 * sin(uTime * 7.0 + float(h.cell.x * 5 + h.cell.y * 3)));
        if (h.layer < L_TEXT && t.r > 0.7 && t.g < 0.35) c += vec3(1.2, 0.05, 0.02) * (0.6 + 0.4 * sin(uTime * 3.0));
    }
    return c;
}
void main() {
    vec3 rd = uF + uR * vNdc.x * uTan.x + uU * vNdc.y * uTan.y;
    float len = length(rd);
    Hit h;
    bool any = trace(uEye + rd * uNear, rd, 90.0, h);
    h.t += uNear;
    if (!any) { vec3 s = sky(rd, h.last); oCol = vec4(s * s, 1); gl_FragDepth = 0.99999; return; }
    vec3 c = surface(h, uEye, rd, len, true);
    if (uFx == 1 && uStyle >= 3 && h.layer == L_FLOOR) {        // polished floor
        vec3 P = uEye + rd * h.t, r = vec3(rd.xy, -rd.z) / len;
        Hit k;
        float fr = 0.07 + 0.55 * pow(1.0 - clamp(-rd.z / len, 0.0, 1.0), 4.0);
        vec3 rc;
        if (trace(P + vec3(0, 0, 0.003), r, 14.0, k)) rc = surface(k, P, r, 1.0, false); else { rc = sky(r, k.last); rc *= rc; }
        c = mix(c, rc, fr);
    }
    oCol = vec4(uFx == 1 ? fog(c, h.t * len) : c, 1);
    gl_FragDepth = clamp((uZ.y + uZ.x) / (uZ.y - uZ.x) * 0.5 + 0.5 - uZ.y * uZ.x / ((uZ.y - uZ.x) * max(h.t, uZ.x)), 0.0, 1.0);
}
