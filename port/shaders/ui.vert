layout(location = 0) in vec4 aP; layout(location = 1) in vec4 aC; uniform vec2 uScr; out vec2 vT; out vec4 vC; flat out int vK;
void main() { gl_Position = vec4(aP.x / uScr.x * 2.0 - 1.0, 1.0 - aP.y / uScr.y * 2.0, 0, 1); vT = aP.zw; vC = aC; vK = aP.z < -0.5 ? 0 : 1; }
