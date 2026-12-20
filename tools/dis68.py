"""dis68.py <from hex> <to hex> : disassembles the game program (hunk 0), marks relocated longs"""
import sys,pickle
from capstone import *
code=open('bin/hg_code.bin','rb').read(); rel=set(pickle.load(open('bin/hg_rel.pkl','rb')))
md=Cs(CS_ARCH_M68K,CS_MODE_BIG_ENDIAN|CS_MODE_M68K_000)
a,b=int(sys.argv[1],16),int(sys.argv[2],16)
while a<b:
    i=next(md.disasm(code[a:a+10],a,1),None)
    if i is None or i.mnemonic.startswith('dc'): print('%05x  dc.w %04x'%(a,code[a]<<8|code[a+1])); a+=2; continue
    r='' if not any(a+k in rel for k in range(2,i.size,2)) else '  ;R'
    print('%05x  %-9s %s%s'%(a,i.mnemonic,i.op_str,r)); a+=i.size
