layout(location = 0) in vec4 aPos;      // foot point; w = 1: self-lit; below 0: the part of a picture that lies on the floor before it, lit like a point at height -w
layout(location = 1) in vec4 aBox;      // offset x, offset z, width, height
layout(location = 2) in vec4 aUV;
layout(location = 3) in vec4 aTint;     // rgb added, a = strength of lighting
uniform vec3 uF, uR, uU;
uniform vec2 uTan, uZ;
out vec2 vUV;
flat out vec3 vLit;
flat out vec3 vAdd;
out float vDist;
flat out float vEm;
void main() {
    vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    vec3 r = normalize(vec3(uR.xy, 0.0));
    vec3 P = aPos.xyz + r * (aBox.x + q.x * aBox.z) + vec3(0, 0, aBox.y + q.y * aBox.w), d = P - uEye;
    float w = dot(d, uF);
    gl_Position = vec4(dot(d, uR) / uTan.x, dot(d, uU) / uTan.y, (uZ.y + uZ.x) / (uZ.y - uZ.x) * w - 2.0 * uZ.y * uZ.x / (uZ.y - uZ.x), w);
    if (aPos.w < 0.0 && uEye.z < aPos.z - 0.05) gl_Position = vec4(0, 0, 2, 1);   // looked at from below: the floor is in between, nothing hangs through it
    else if (aPos.w < 0.0 && uEye.z > aPos.z + 0.02) {                          // the same place on the screen, but as far away as the floor there, a little nearer
        float n = w * (aPos.z + 0.012 - uEye.z) / min(P.z - uEye.z, aPos.z + 0.012 - uEye.z);
        gl_Position.z = ((uZ.y + uZ.x) / (uZ.y - uZ.x) - 2.0 * uZ.y * uZ.x / (uZ.y - uZ.x) / max(n, uZ.x)) * w;
    }
    vUV = vec2(mix(aUV.x, aUV.z, q.x), mix(aUV.w, aUV.y, q.y));
    vAdd = aTint.rgb;
    vDist = length(d);
    vEm = aPos.w;
    vec3 c = aPos.xyz + vec3(0, 0, aPos.w < 0.0 ? -aPos.w : clamp(aBox.w * 0.45, 0.1, 0.9)), v = normalize(uEye - c);
    if (vEm > 0.5) { vLit = vec3(1); return; }
    if (uFx == 0) vLit = vec3(mix(0.35, 1.0, exp(-vDist * 0.11)));
    else vLit = lighting(c, v, v, v, vec3(1), 0.0, 1.0, true) * 0.95;
}
