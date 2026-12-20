precision highp float;
in vec2 vT; in vec4 vC; flat in int vK; out vec4 oCol; uniform sampler2D uAtlas, uA; uniform int uPanel;
void main() { if (uPanel == 1) { oCol = texelFetch(uA, ivec2(vT), 0); if (oCol.a < 0.01) discard; return; } if (vK == 0) { oCol = vC; return; } vec4 t = texelFetch(uAtlas, ivec2(vT), 0); if (t.a < 0.5) discard; oCol = vec4(t.rgb * vC.rgb, vC.a); }
