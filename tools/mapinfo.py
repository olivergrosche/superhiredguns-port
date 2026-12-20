"""Reads unpacked Hired Guns maps (542-byte location record + map, 3 planes of 23x23x20 cells, 4 bytes each)."""
import sys, struct, glob, os, collections
W=H=23; F=20
def load(p):
    d=open(p,'rb').read()
    pl=[struct.unpack('>%dI'%(W*H*F), d[o:o+W*H*F*4]) for o in (28478,71718,114958)]
    return d,pl
if __name__=='__main__':
    tot=collections.Counter()
    for p in sorted(glob.glob(sys.argv[1]+'/*.map')):
        d,pl=load(p); a=pl[0]
        fl=[sum(1 for c in a[z*529:(z+1)*529] if c) for z in range(F)]
        sig=collections.Counter(); 
        for c in a:
            for b in range(9):
                if c>>b&1: sig[b]+=1
            if c>>3&1: pass
            tot[(c>>11)&63]+=1
        name=d[:40].split(b'\0')[0]
        print(os.path.basename(p), name, 'style',d[533],'sky',d[532],'mons',d[530],d[531],'used floors',sum(1 for x in fl if x),'bits',dict(sorted(sig.items())))
    print(tot.most_common(40))
