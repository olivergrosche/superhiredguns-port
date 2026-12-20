"""Contact sheet: left the original's own drawing code (viewtest), right the port from the same eye point.
python bildvergleich.py <out.png> <n columns> map,x,y,z,dir ...   |  auto:<map>:<count>[:seed]"""
import sys, os, subprocess, random, struct, glob
H = os.path.dirname(os.path.abspath(__file__)) + "/.."; D = H + "/../orig/hd"; V = H + "/build-win/v"
os.makedirs(V, exist_ok=True)
for f in glob.glob(V + "/*"): os.remove(f)
def auto(m, n, seed):
    d = open(f"{H}/../bin/hd/Maps/{m:02d}.map", "rb").read(); c = struct.unpack(">10580I", d[28478:28478 + 42320]); R = random.Random(seed)
    g = lambda x, y, z: c[z * 529 + y * 23 + x] if 0 <= x < 23 and 0 <= y < 23 and 0 <= z < 20 else 0x42
    solid = lambda v: v & 2 and (v >> 11 & 63) <= 1
    can = []
    for z in range(1, 19):
        for y in range(23):
            for x in range(23):
                v = g(x, y, z)
                if v & 2 or v & 0x40 or not (v & 1 or solid(g(x, y, z - 1))): continue
                for k, (fx, fy) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
                    if solid(g(x + fx, y + fy, z)): continue
                    s = set()
                    for f in range(1, 4):
                        for r in (-1, 0, 1):
                            for u in (-1, 0, 1):
                                w = g(x + f * fx - r * fy, y + f * fy + r * fx, z + u)
                                if w & 0x20: s.add(("a", w >> 28))
                                if w & 2: s.add(("b", w >> 11 & 63))
                                if w & 8: s.add(("p", w >> 19 & 3))
                                if w & 4: s.add("w")
                                if w & 1: s.add(("f", w >> 9 & 3))
                    can.append((len(s) + R.random() * 3, (m, x, y, z, k)))
    can.sort(reverse=True); out = []
    for _, p in can:
        if all(abs(p[1] - q[1]) + abs(p[2] - q[2]) + 3 * abs(p[3] - q[3]) > 4 for q in out): out.append(p)
        if len(out) == n: break
    return out
P = []
for a in sys.argv[3:]:
    if a.startswith("auto:"): q = [int(v) for v in a[5:].split(":")]; P += auto(q[0], q[1], q[2] if len(q) > 2 else 1)
    else: P.append(tuple(int(v) for v in a.split(",")))
subprocess.run([H + "/build-win/viewtest.exe", D, V] + [",".join(map(str, p)) for p in P], check=True)
for i, (m, x, y, z, k) in enumerate(P):
    subprocess.run([H + "/build-win/hgtest-dev.exe", "--data", D, "--shot", f"{V}/p_{i:02d}.png", "--map", str(m), "--orig", "--size", "568x336", "--at", f"{x + .5},{y + .5},{z},{k * 90},0", "--mode", "2"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print(i, (m, x, y, z, "NOSW"[k]))
n = len(P); C = int(sys.argv[2]); pad = (-n) % C
inp = []; fc = []
for i in range(n): inp += ["-i", f"{V}/o_{i:02d}.ppm", "-i", f"{V}/p_{i:02d}.png"]; fc.append(f"[{2*i}]scale=426:252:flags=neighbor,format=rgb24[a{i}];[{2*i+1}]scale=426:252,format=rgb24[b{i}];[a{i}][b{i}]hstack,pad=iw+6:ih+6:3:3:white[c{i}]")
lay = "|".join(f"{(i % C) * 858}_{(i // C) * 258}" for i in range(n))
fc.append("".join(f"[c{i}]" for i in range(n)) + (f"xstack=inputs={n}:layout={lay}:fill=white" if n > 1 else "copy") + "[o]")
subprocess.run(["ffmpeg", "-v", "error", "-y"] + inp + ["-filter_complex", ";".join(fc), "-map", "[o]", "-frames:v", "1", sys.argv[1]], check=True)
