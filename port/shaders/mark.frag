in vec2 vQ;
in vec3 vP;
in float vDist;
flat in vec4 vK;
flat in vec3 vN;
out vec4 oCol;                          // multiplied with what is there already: it takes the light and the colour of the wall
float hash2(vec2 p, float s) { return fract(sin(dot(p, vec2(12.9898, 78.233)) + s * 43.17) * 43758.547); }
bool wall(vec3 p) { ivec3 c = ivec3(floor(p)); return inside(c) && blk(cell(c)) <= 1u; }
bool plate(vec3 p) { ivec3 c = ivec3(floor(p)); return inside(c) && (cell(c) & 0x601u) == 1u; }
void main() {
    // only where the surface really is: a mark at a corner or a door does not hang into the air, one on a crate goes when the crate goes
    bool on;
    if (vN.z > 0.5) {                   // on a floor plate (its top lies .025 above the line) or on top of a block, at that very height
        float z = vP.z - 0.004, f = fract(z);
        on = (f > 0.015 && f < 0.035 && plate(vec3(vP.xy, z - 0.01))) || ((f < 0.006 || f > 0.994) && wall(vec3(vP.xy, floor(z + 0.5) - 0.5)));
    } else if (vN.z < -0.5) {           // under a plate or a block
        float z = vP.z + 0.004, f = fract(z);
        on = (f < 0.006 || f > 0.994) && (plate(vec3(vP.xy, floor(z + 0.5) + 0.01)) || wall(vec3(vP.xy, floor(z + 0.5) + 0.5)));
    } else on = wall(vP - vN * 0.03);
    if (!on) discard;
    vec2 px = floor(vQ * vK.z * 60.0), mid = vec2(vK.z * 30.0);   // the pixels of the walls: 60 to a cell
    float r = length(px + 0.5 - mid), f = 1.0, n = hash2(px, vK.y);
    if (vK.x < 0.5) f = r < 1.25 ? 0.08 : (r < 2.4 && n < 0.7) ? 0.5 : (r < 3.2 && n < 0.25) ? 0.74 : 1.0;    // bullet hole: black core, ragged dark rim, a few grains
    else {                                                                                          // soot and burns: dithered, dense in the middle, ragged at the edge
        float e = vK.x < 1.5 ? 0.6 + 0.4 * hash2(floor(px / 7.0), vK.y + 3.0) : 0.9;
        float cov = clamp((1.0 - r / (mid.x * e)) * 1.7, 0.0, 1.0);
        f = n < cov ? mix(0.62, 0.1, cov) : n < cov + 0.2 ? 0.8 : 1.0;
    }
    f = mix(f, 1.0, smoothstep(12.0, 18.0, vDist));
    if (f > 0.995) discard;
    oCol = vec4(vec3(f), 1);
}
