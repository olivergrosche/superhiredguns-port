layout(location = 0) in vec4 aPos;      // cell corner, surface height inside the cell
layout(location = 1) in vec4 aFace;     // 0 top, 1 N, 2 E, 3 S, 4 W side; field type
uniform vec3 uF, uR, uU;
uniform vec2 uTan, uZ;
out vec3 vP;
flat out vec4 vFace;
void main() {
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    int f = int(aFace.x + 0.5);
    vec3 o = f == 0 ? vec3(q, aPos.w) : f == 1 ? vec3(q.x, 0, q.y * aPos.w) : f == 2 ? vec3(1, q.x, q.y * aPos.w) : f == 3 ? vec3(q.x, 1, q.y * aPos.w) : f == 4 ? vec3(0, q.x, q.y * aPos.w) : vec3(q, 0);
    if (f == 0 && uFx == 1) o.z += 0.012 * sin(uTime * 1.7 + (aPos.x + q.x) * 2.1 + (aPos.y + q.y) * 1.3);
    vP = aPos.xyz + o;
    vec3 d = vP - uEye;
    float w = dot(d, uF);
    gl_Position = vec4(dot(d, uR) / uTan.x, dot(d, uU) / uTan.y, (uZ.y + uZ.x) / (uZ.y - uZ.x) * w - 2.0 * uZ.y * uZ.x / (uZ.y - uZ.x), w);
    vFace = aFace;
}
