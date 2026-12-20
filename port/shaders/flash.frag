precision highp float;
in vec2 vUV; out vec4 oCol; uniform sampler2D uAtlas; uniform vec3 uTint; uniform float uGain;
void main() { vec4 t = texelFetch(uAtlas, ivec2(vUV), 0); if (t.a < 0.5) discard; float k = floor(t.r * 3.0 + 0.5);
    vec3 e = k < 1.5 ? mix(uTint, vec3(1), 0.3) : k < 2.5 ? uTint : vec3(1); oCol = vec4(e * uGain, 1); }
