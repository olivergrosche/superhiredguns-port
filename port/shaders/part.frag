in vec2 vQ;
in vec4 vCol;
flat in vec2 vKind;
out vec4 oCol;
void main() {                           // blending: one, one minus source alpha
    if (vKind.x > 1.5) {                // smoke and fire in coarse pixels, so that they match the old graphics
        vec2 q = (floor((vQ * 0.5 + 0.5) * 9.0) + 0.5) / 9.0 * 2.0 - 1.0;
        float r = length(q), n = fract(sin(dot(q + vKind.y, vec2(127.1, 311.7))) * 43758.5);
        if (vKind.x > 3.5) {            // muzzle flash: a ragged star of coarse pixels
            float w = atan(q.y, q.x), s = max(0.0, 1.0 - r * (1.15 + 0.75 * cos(w * 5.0 + vKind.y * 7.0)));
            if (s < 0.12) discard;
            oCol = vec4(mix(vec3(1.6, 0.5, 0.08), vec3(3.2, 2.5, 1.5), smoothstep(0.25, 0.75, s)) * vCol.a, 0.35);
            return;
        }
        if (vKind.x > 2.5) { float g = max(0.0, 1.0 - length(vQ)); oCol = vec4(vCol.rgb * vCol.a * (g * g * 0.8 + (max(abs(vQ.x), abs(vQ.y)) < 0.3 ? 2.0 : 0.0)), 0); return; }
        if (r > 0.75 + 0.25 * n) discard;
        float a = vCol.a * (1.0 - 0.55 * r) * (0.75 + 0.25 * n);
        oCol = vec4(vCol.rgb * a, a);
        return;
    }
    oCol = vec4(vCol.rgb * vCol.a, vKind.x > 0.5 ? vCol.a : 0.0);
}
