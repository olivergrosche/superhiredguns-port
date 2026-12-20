in vec2 vUV;
out vec4 oCol;
uniform sampler2D uGun;
uniform vec3 uF;
uniform vec4 uFlash;            // colour of the muzzle flash, strength
uniform vec3 uGlove[4];         // colours of the gloves, dark to light
uniform vec4 uMuzzle;           // muzzle in the picture, pixels of this gun per original pixel
uniform vec3 uLast;             // last column of the picture, its top, slope of the gun: in wide views the stock goes on beyond it, downwards at the same angle
void main() {                   // the gun in the hands: original colours, lit by the place where its owner stands
    vec2 p = vUV; float on = floor(p.x) - uLast.x;
    if (on > 0.0) { p = vec2(uLast.x + 0.5, p.y - floor(on * uLast.z + 0.5)); if (p.y < uLast.y) discard; }
    vec4 t = texelFetch(uGun, ivec2(p), 0);
    if (t.a < 0.25) discard;
    if (t.a < 0.75) t.rgb = uGlove[int(t.r * 3.0 + 0.5)];
    vec3 alb = t.rgb * t.rgb, n = normalize(vec3(-uF.xy * 0.6, 1.0));
    vec3 c = lighting(uEye + uF * 0.45 - vec3(0, 0, 0.12), n, n, -uF, alb, 0.15, 1.0, false);
    float d = length(vUV - uMuzzle.xy) / uMuzzle.z;
    c += (alb * 5.0 + 0.04) * uFlash.rgb * uFlash.a * exp(-d * d / 260.0);
    oCol = vec4(c, 1);
}
