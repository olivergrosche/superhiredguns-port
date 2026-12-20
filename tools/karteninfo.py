"""what stands between start and exit on every map: exits, teleporters, doors, switches, lifts, blocks, keys, rings"""
import struct,os,sys
from collections import Counter
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..')
B=R+"/bin/hd/Maps/"; loc=open(R+"/bin/hd/World/Locations.dat","rb").read()
def pos(i): return (i%529%23,i%529//23,i//529)
def load(m):
    b=open(B+"%02d.map"%m,"rb").read()
    return b,[struct.unpack(">10580I",b[o:o+42320]) for o in (28478,71718,114958)]
def links(m):
    r=loc[(m-1)*542:m*542]; return [x for x in struct.unpack(">4h",r[534:542]) if x>0]
want=[int(a) for a in sys.argv[1:]] or [m for m in range(1,48) if os.path.exists(B+"%02d.map"%m)]
for m in want:
    b,(c,c2,c3)=load(m); h=b[542:]
    blk=lambda v:(v>>11&63) if v&2 else -1
    ex=[pos(i) for i in range(10580) if blk(c[i])==3]
    tp=[(pos(i),pos((c3[i]&0xffff)>>2)) for i in range(10580) if blk(c[i])==6]
    start=[tuple(h[128+k*3:131+k*3]) for k in range(4)]
    btn=[(pos(i),c[i]>>19&3,c[i]>>23&31) for i in range(10580) if blk(c[i])==0 and c[i]&8 and c[i]>>19&3]
    fsw=[(pos(i),c[i-529]>>23&31) for i in range(529,10580) if (c[i]&0x601)==0x201]
    drs=[]
    for k in range(32):
        d=h[9616+k*12:9628+k*12]; p=struct.unpack(">H",d[:2])[0]
        if p: drs.append((pos(p//4),'zu' if d[3]==3 else '', 'Schluessel %d'%d[10] if d[10] else '', 'Schalter' if d[11]==255 else '',d.hex()))
    lif=[]
    for k in range(32):
        l=h[9294+k*10:9304+k*10]; p=struct.unpack(">H",l[:2])[0]
        if p: z=p//4//529; lif.append((k,pos(p//4),z+l[3]-l[2],z+l[4]-l[2],'auto%d'%l[9],'dir%d'%l[5]))
    it=Counter(); 
    for i in range(10580):
        if c[i]&32 and 2<=c[i]>>28<=6 and c3[i]&255: it[c3[i]&255]+=1
    keys={k:[pos(i) for i in range(10580) if c[i]&32 and 2<=c[i]>>28<=6 and c3[i]&255==k] for k in sorted({d[10] for d in [h[9616+k*12:9628+k*12] for k in range(32)] if d[10]}|{29,67,68,69}) if it[k]}
    print(f"== Karte {m} Ziel {loc[(m-1)*542+8]} Nachbarn {links(m) if m<=21 else ''} Start {start}")
    print("  Ausgang",ex[:12],len(ex)," Teleporter",len(tp),tp[:6])
    print("  Knoepfe",len(btn)," Bodenschalter",len(fsw)," Kisten",sum(1 for v in c if v&256)," Aufzuege",len(lif)," Tueren",len(drs),"davon verschlossen",sum(1 for d in drs if d[1]),"per Schalter",sum(1 for d in drs if d[3]))
    print("  Schluessel",keys, "gebraucht",sorted({d[2] for d in drs if d[2]}))
