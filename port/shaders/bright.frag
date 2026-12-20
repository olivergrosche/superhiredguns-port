precision highp float;
in vec2 vNdc; out vec4 oCol; uniform sampler2D uA;
void main() { vec2 p = vNdc * 0.5 + 0.5, e = 1.0 / vec2(textureSize(uA, 0)); vec3 c = vec3(0);
    for (int y = -1; y <= 1; y += 2) for (int x = -1; x <= 1; x += 2) c += min(texture(uA, p + vec2(x, y) * e).rgb, 6.0);
    c *= 0.25; float l = max(c.r, max(c.g, c.b)); oCol = vec4(c * smoothstep(0.9, 2.0, l), 1); }
