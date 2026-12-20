"""everything that can be operated on one map: kartendetail.py <map>"""
import struct,sys,os
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..')
m=int(sys.argv[1]); b=open(R+"/bin/hd/Maps/%02d.map"%m,"rb").read(); h=b[542:]
c,c2,c3=[struct.unpack(">10580I",b[o:o+42320]) for o in (28478,71718,114958)]
q=lambda i:(i%529%23,i%529//23,i//529)
blk=lambda v:(v>>11&63) if v&2 else -1
K=lambda i:'%x'%c[i]
def act(a,d):
    v=int.from_bytes(d,'big')
    if not a: return '-'
    if 1<=a<=7: i=(v-27936)//4; return ['','Boden zu','Boden auf','Boden um','Wand zu','Wand auf','Wand um','Monster'][a]+' %d,%d,%d'%q(i)+(' ['+K(i)+']' if 0<=i<10580 else '')
    if 9<=a<=12: return 'Aufzug %d %s'%((v-9294)//10,['hoch','runter','halt','um'][a-9])
    if 14<=a<=18: return 'Tuer %d %s'%((v-9616)//12,['auf','zu','um','sperren','entsperren'][a-14])
    return '%d %x'%(a,v)
for k in range(32):
    r=h[8398+k*28:8426+k*28]
    if r[0]:
        bt=[q(i) for i in range(10580) if blk(c[i])==0 and c[i]&8 and c[i]>>19&3 and c[i]>>23&31==k]; fs=[q(i+529) for i in range(10580-529) if (c[i+529]&0x601)==0x201 and c[i]>>23&31==k]
        ty=[c[i]>>19&3 for i in range(10580) if blk(c[i])==0 and c[i]&8 and c[i]>>19&3 and c[i]>>23&31==k]
        print('Schalter %2d Kennung %d: rein %-34s raus %-34s'%(k,r[0],act(r[1],r[4:8]),act(r[2],r[8:12])),'Knopf %s %s'%(bt,ty) if bt else '','Boden %s'%fs if fs else '')
for k in range(32):
    d=h[9616+k*12:9628+k*12]; p=struct.unpack(">H",d[:2])[0]
    if p: print('Tuer',k,q(p//4),'Art',blk(c[p//4]),'verschlossen' if d[3]==3 else '','Schluessel %d'%d[10] if d[10] else '','nur Schalter' if d[11]==255 else '','schliesst nach %.1f s'%(d[8]*.12) if 0<d[8]<128 else '',d.hex())
for k in range(32):
    l=h[9294+k*10:9304+k*10]; p=struct.unpack(">H",l[:2])[0]
    if p: z=p//4//529; print('Aufzug',k,q(p//4),'Ebene',z+l[3]-l[2],'bis',z+l[4]-l[2],'Richtung',l[5],'traegt',l[6],'danach',l[7],l[8],'Automatik',l[9])
for i in range(10580):
    if c[i]&32 and 2<=c[i]>>28<=6 and (c3[i]&255 in (29,67,68,69) or 70<=c3[i]&255<=76): print('Schluessel',c3[i]&255,q(i))
    if blk(c[i])==6: print('Teleporter',q(i),'nach',q((c3[i]&0xffff)>>2))
    if blk(c[i])==3: print('Ausgang',q(i))
    if c[i]&256: print('Kiste',q(i),K(i))
