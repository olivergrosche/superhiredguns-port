in vec2 vUV;
flat in vec3 vLit;
flat in vec3 vAdd;
in float vDist;
flat in float vEm;
out vec4 oCol;
void main() {
    vec4 t = texelFetch(uAtlas, ivec2(vUV), 0);
    if (t.a < 0.5) discard;
    if (vEm > 0.5) {                    // original flash or impact: 1 light, 2 colour of the gun, 3 white
        float k = floor(t.r * 3.0 + 0.5);
        vec3 e = k < 1.5 ? mix(vAdd, vec3(1), 0.3) : k < 2.5 ? vAdd : vec3(1);
        oCol = vec4(uFx == 1 ? e * 1.7 : e, 1);
        return;
    }
    vec3 c = t.rgb * t.rgb * vLit + vAdd * (0.3 + t.rgb);
    oCol = vec4(uFx == 1 ? fog(c, vDist) : c, 1);
}
