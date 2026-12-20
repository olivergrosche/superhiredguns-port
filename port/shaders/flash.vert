uniform vec4 uBox;      // left, bottom, width, height in clip space
uniform vec4 uUV;
out vec2 vUV;
void main() { vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1); gl_Position = vec4(uBox.xy + q * uBox.zw, 0, 1); vUV = vec2(mix(uUV.x, uUV.z, q.x), mix(uUV.w, uUV.y, q.y)); }
