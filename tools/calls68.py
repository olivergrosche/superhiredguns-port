"""all calls of given routines with the instructions before them: calls68.py <before> <addr> ..."""
import sys,pickle
from capstone import *
code=open('bin/hg_code.bin','rb').read(); rel=set(pickle.load(open('bin/hg_rel.pkl','rb')))
md=Cs(CS_ARCH_M68K,CS_MODE_BIG_ENDIAN|CS_MODE_M68K_000)
# linear sweep gives good sync in this program (almost only code)
ins=[]; a=0
while a<len(code):
    i=next(md.disasm(code[a:a+10],a,1),None)
    if i is None or i.mnemonic.startswith('dc'): a+=2; continue
    ins.append((a,i.mnemonic,i.op_str)); a+=i.size
n=int(sys.argv[1]); T={int(x,16) for x in sys.argv[2:]}
import re
for k,(a,m,o) in enumerate(ins):
    if m.split('.')[0] in('jsr','bsr','jmp','bra'):
        q=re.match(r'\$([0-9a-f]+)(\.l)?$',o)
        if q and int(q.group(1),16) in T:
            print('--- %05x -> %s'%(a,o))
            for x in ins[max(0,k-n):k]: print('   %05x %-8s %s'%x)
