"""Decoder for the pre-drawn view pieces in StyleXX.gfx (18-byte header + 67 * 14-byte block structs, planar data)."""
import struct, zlib
PAL12=[0x000,0xEDC,0xA98,0x654,0x432,0x000,0x55C,0x251,0x371,0xF00,0x130,0x620,0x841,0x962,0x400,0x300,
       0x122,0x8BA,0x487,0x255,0x033,0x122,0xD70,0x052,0x072,0xB23,0x032,0x444,0x554,0x654,0x333,0x222]
PAL=[((c>>8&15)*17,(c>>4&15)*17,(c&15)*17) for c in PAL12]
VW,VH=144,84
def png(path,w,h,rows):
    raw=b''.join(b'\0'+bytes(v for px in r for v in px) for r in rows)
    ch=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
    open(path,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw,9))+ch(b'IEND',b''))
class Style:
    def __init__(s,path):
        s.d=open(path,'rb').read(); s.t=struct.unpack('>47I',s.d[:188])
    def bitmap(s,e,pos):
        """-> (w,h,x,y,ctrl,rows) rows hold colour index or None where the mask is clear"""
        d=s.d; o=s.t[e]
        mask=struct.unpack('>H',d[o+8:o+10])[0]; ops=d[o+12:o+18]
        w,h,x,y,c,off=struct.unpack('>5hi',d[o+18+pos*14:o+32+pos*14])
        if c==3 or w<=0 or h<=0: return None
        b=o+off; rb=w//8; ps=rb*h; rows=[]
        for r in range(h):
            row=[]
            for px in range(w):
                i=r*rb+(px>>3); bit=7-(px&7)
                g=lambda p: d[b+p*ps+i]>>bit&1
                if mask!=6 and not g(mask): row.append(None); continue
                v=0; sp=0
                for p in range(5):
                    if ops[p]==1: v|=g(p)<<p
                    elif ops[p]==3: v|=1<<p
                row.append(v)
            rows.append(row)
        return w,h,x,y,c,rows
    def draw(s,buf,e,pos,ox=0,oy=0):
        m=s.bitmap(e,pos)
        if not m: return
        w,h,x,y,c,rows=m
        def put(rs,yy):
            for j,r in enumerate(rs):
                Y=oy+yy+j
                if not 0<=Y<len(buf): continue
                for i,v in enumerate(r):
                    X=ox+x+i
                    if v is not None and 0<=X<len(buf[0]): buf[Y][X]=v
        if c==2: put(rows,y); put(rows[::-1],y+h)
        elif c==1: put(rows[::-1],y)
        elif c>3: put(rows,y); put(rows[::-1],y+c)
        else: put(rows,y)
def scale(buf,k,bg=(60,0,60)):
    out=[]
    for r in buf:
        l=[]
        for v in r: l+= [bg if v is None else PAL[v]]*k
        out+=[l]*k
    return out
if __name__=='__main__':
    # contact sheet: one row per style, pieces in front of the player (depth 1, slot 41 / floor slot 41)
    ents=[0,2,3,4,5,6,7,20,24,25,28,29]
    W,H=146,86; sheet=[[None]*(W*len(ents)) for _ in range(H*5)]
    for s in range(5):
        st=Style(f'bin/hd/Styles/Style0{s}.gfx')
        for k,e in enumerate(ents):
            sub=[[None]*W for _ in range(H)]
            if st.t[e]: 
                try: st.draw(sub,e,41)
                except IndexError: pass
            for y in range(H): sheet[s*H+y][k*W:k*W+W]=sub[y]
    png('out/sheet.png',len(sheet[0]),len(sheet),scale(sheet,1))
