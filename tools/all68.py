"""unpacked game program -> bin/hg_code.bin (hunk 0), bin/hg_rel.pkl (places of the relocated longs) and bin/hg_all.txt (everything disassembled).
python tools/all68.py   (after tools/rnc.py; needs capstone)"""
import os, pickle, struct, sys, capstone
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'bin') + os.sep
d = open(R + 'hd/Hired Guns', 'rb').read()
L = lambda at: struct.unpack_from('>I', d, at)[0] & 0x3FFFFFFF
assert L(0) == 0x3F3 and L(4) == 0, 'no Amiga program'
at = 20 + 4 * (L(16) - L(12) + 1)
assert L(at) == 0x3E9, 'code hunk expected'
n = L(at + 4) * 4; code = d[at + 8:at + 8 + n]; at += 8 + n; rel = []
while at < len(d) and L(at) == 0x3EC:
    at += 4
    while L(at): k = L(at); rel += struct.unpack_from('>%dI' % k, d, at + 8); at += 8 + 4 * k
    at += 4
open(R + 'hg_code.bin', 'wb').write(code); pickle.dump(sorted(rel), open(R + 'hg_rel.pkl', 'wb'))
md = capstone.Cs(capstone.CS_ARCH_M68K, capstone.CS_MODE_M68K_000); md.skipdata = True
with open(R + 'hg_all.txt', 'w') as out:
    for i in md.disasm(code, 0): out.write(f"{i.address:05x}  {i.mnemonic} {i.op_str}\n")
print(len(code), 'bytes,', len(rel), 'relocations')
