precision highp float;
in vec2 vNdc; out vec4 oCol; uniform sampler2D uA; uniform vec2 uDir;
void main() { vec2 p = vNdc * 0.5 + 0.5; vec3 c = texture(uA, p).rgb * 0.227;
    c += (texture(uA, p + uDir * 1.385).rgb + texture(uA, p - uDir * 1.385).rgb) * 0.316 + (texture(uA, p + uDir * 3.231).rgb + texture(uA, p - uDir * 3.231).rgb) * 0.0703; oCol = vec4(c, 1); }
