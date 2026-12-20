layout(location = 0) in vec4 aPos;      // position, size
layout(location = 1) in vec4 aCol;      // rgb, alpha
layout(location = 2) in vec4 aKind;     // type, seed
uniform vec3 uF, uR, uU;
uniform vec2 uTan, uZ;
out vec2 vQ;
out vec4 vCol;
flat out vec2 vKind;
void main() {
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
    vec3 P = aPos.xyz + (uR * q.x + uU * q.y) * aPos.w, d = P - uEye;
    float w = dot(d, uF);
    gl_Position = vec4(dot(d, uR) / uTan.x, dot(d, uU) / uTan.y, (uZ.y + uZ.x) / (uZ.y - uZ.x) * w - 2.0 * uZ.y * uZ.x / (uZ.y - uZ.x), w);
    vQ = q; vCol = aCol; vKind = aKind.xy;
    if (aKind.x > 0.5 && aKind.x < 2.5 && aKind.z < 0.5) vCol.rgb *= lighting(aPos.xyz, vec3(0, 0, 1), vec3(0, 0, 1), vec3(0, 0, 1), vec3(1), 0.0, 1.0, false);
    vCol.rgb = fog(vCol.rgb, length(d));
    if (aKind.x > 1.5 && aKind.x < 2.5) vCol.a *= smoothstep(aPos.w * 0.8, aPos.w * 0.8 + 0.9, dot(aPos.xyz - uEye, uF));      // smoke and flames right in front of the eyes stay thin
}
