layout(location = 0) in vec4 aPos;      // point on the surface, size
layout(location = 1) in vec4 aN;        // normal of the surface, kind + seed (0 bullet hole, 1 soot, 2 burn)
uniform vec3 uF, uR, uU;
uniform vec2 uTan, uZ;
out vec2 vQ;
out vec3 vP;
out float vDist;
flat out vec4 vK;                       // kind, seed, size
flat out vec3 vN;
void main() {                           // a square lying on the wall or floor, a little in front of it
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    vec3 n = aN.xyz, t = abs(n.z) > 0.5 ? vec3(1, 0, 0) : normalize(vec3(-n.y, n.x, 0)), b = cross(n, t);
    vP = aPos.xyz + n * 0.004 + (t * q.x + b * q.y) * aPos.w * 0.5;
    vec3 d = vP - uEye;
    float w = dot(d, uF);
    gl_Position = vec4(dot(d, uR) / uTan.x, dot(d, uU) / uTan.y, (uZ.y + uZ.x) / (uZ.y - uZ.x) * w - 2.0 * uZ.y * uZ.x / (uZ.y - uZ.x), w);
    vQ = q * 0.5 + 0.5; vDist = length(d);
    vK = vec4(floor(aN.w), fract(aN.w), aPos.w, 0); vN = n;
}
