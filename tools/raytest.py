"""Feasibility test: free 3D raycast view of an original Hired Guns map with the original graphics as textures.
usage: raytest.py <map> <x> <y> <floor> <angle_deg> <out.png> [--orig dir]  (angle 0=N, 90=E; x/y in cells, .5 = centre)
--orig also draws the original piece-by-piece view from that cell for comparison.
Placeholders: sky gradient, no water shading, stairs as plain ramps, creatures/scenery as flat sprites."""
import sys, struct, math
sys.path.insert(0,'tools')
from gfx import *
W=23; F=20
CLEAR,FACE,MIRR=0,1,2

class Map:
    def __init__(s,n):
        s.d=open(f'bin/hd/Maps/{n:02d}.map','rb').read()
        s.c=struct.unpack('>10580I',s.d[28478:28478+42320])
        s.style=Style(f'bin/hd/Styles/Style0{min(s.d[533],4)}.gfx')
        b=542+128
        s.start=[tuple(s.d[b+p*3:b+p*3+3]) for p in range(4)]
    def cell(s,x,y,z):
        if 0<=x<W and 0<=y<W and 0<=z<F: return s.c[z*529+y*23+x]
        return None
    def rem(s): return s.d[542+666:542+666+4*576]

def blk(c): return c>>11&63

def front(st,e):
    """80x80 front face of a block from the depth-1 piece"""
    buf=[[None]*144 for _ in range(84)]; st.draw(buf,e,41)
    return [r[31:111] for r in buf[2:82]]

def flat(st,e,pos,n=64):
    """undo the perspective of a floor / block-top piece at depth 1 (eye 1.5 cells from the near edge, f=120, centre 71/42)"""
    buf=[[None]*144 for _ in range(100)]; st.draw(buf,e,pos)
    out=[]
    for j in range(n):
        z=1.5+(n-1-j+.5)/n; Y=int(42+60/z-.01); row=[]
        for i in range(n):
            X=int(71+((i+.5)/n-.5)*120/z)
            v=buf[min(Y,99)][X]
            if v is None and Y+1<100: v=buf[Y+1][X]
            row.append(v)
        out.append(row)
    return out

def under(st,e,n=64):
    """underside of a block (ceiling) from the piece one floor up"""
    buf=[[None]*144 for _ in range(100)]; st.draw(buf,e,16)
    return [[buf[max(0,min(17,int(42-60/(1.5+(n-1-j+.5)/n))))][int(71+((i+.5)/n-.5)*120/(1.5+(n-1-j+.5)/n))] for i in range(n)] for j in range(n)]

def side(st,e,n=80):
    """side face of a block from the piece left of the player; the part off screen is mirrored"""
    buf=[[None]*144 for _ in range(84)]; st.draw(buf,e,43); out=[]
    for j in range(n):
        row=[]
        for i in range(n):
            z=.5+(i+.5)/n
            if z<.88: z=.88+(.88-z)
            Y=int(42+((j+.5)/n-.5)*120/z); X=int(71-60/z)
            row.append(buf[max(0,min(83,Y))][max(0,X)])
        out.append(row)
    return out

def sprite(st,e):
    m=st.bitmap(e,62) or st.bitmap(e,41)
    return m[5] if m else None

class Tex: pass
def textures(m):
    st=m.style; t=Tex()
    t.wall={0:front(st,4),1:front(st,5)}
    t.top={0:flat(st,4,62),1:flat(st,5,62)}
    t.bot={b:under(st,4+b) for b in (0,1)}; t.side={b:side(st,4+b) for b in (0,1)}
    t.ff={2:front(st,6),3:front(st,7)}
    t.floor=[flat(st,e,41) if st.t[e] else None for e in range(4)]
    t.door=front(st,24); t.panel=[front(st,28+i) if st.t[28+i] else None for i in range(3)]
    t.stair=front(st,20) if st.t[20] else None
    t.spr={b:sprite(st,4+b) for b in (4,5,6,7) if st.t[4+b]}
    t.aux={a:sprite(st,31+a) for a in range(7) if st.t[31+a]}
    t.frame=front(st,31+12) if st.t[31+12] else None
    return t

def samp(t,u,v):
    h=len(t); w=len(t[0])
    return t[min(h-1,max(0,int(v*h)))][min(w-1,max(0,int(u*w)))]

SKY=[(0,0,40),(16,24,60),(40,60,100),(120,140,150)]
def sky(dy):
    k=max(0,min(.999,1-dy*1.6))*3; i=int(k); f=k-i
    return tuple(int(SKY[i][n]*(1-f)+SKY[i+1][n]*f) for n in range(3))

def shade(rgb,d,k=1.0):
    k*=max(.25,1-.07*d); return tuple(int(v*k) for v in rgb)

def render(m,ex,ey,ez,ang,w,h,fov_f,pitch=0.0):
    t=textures(m); a=math.radians(ang); fx,fy=math.sin(a),-math.cos(a); rx,ry=math.cos(a),math.sin(a)
    f=fov_f*w/142; rows=[]
    for py in range(h):
        row=[]
        for px in range(w):
            sx=(px+.5-w/2)/f; sy=(h/2-py-.5)/f+pitch
            dx,dy,dz=fx+rx*sx,fy+ry*sx,sy
            row.append(cast(m,t,ex,ey,ez,dx,dy,dz,(rx,ry),(fx,fy)))
        rows.append(row)
    return rows

def cast(m,t,ex,ey,ez,dx,dy,dz,R,FW):
    x,y,z=int(math.floor(ex)),int(math.floor(ey)),int(math.floor(ez))
    d=[dx or 1e-9,dy or 1e-9,dz or 1e-9]; o=(ex,ey,ez); p=[x,y,z]
    st=[1 if v>0 else -1 for v in d]
    tm=[((p[i]+(st[i]>0))-o[i])/d[i] for i in range(3)]; td=[abs(1/v) for v in d]
    tin=0; ax=-1
    for _ in range(60):
        c=m.cell(*p)
        if c is None:
            if not(0<=p[2]<F) or not(0<=p[0]<W and 0<=p[1]<W): break
        tout=min(tm)
        b=blk(c) if c&2 else -1
        # solid blocks: hit where the ray enters the cell
        if b in (0,1) and ax>=0:
            q=[o[i]+d[i]*tin for i in range(3)]
            if ax==2:
                v=samp(t.top[b],q[0]-p[0],q[1]-p[1]); k=1.0 if st[2]<0 else .45
                if st[2]>0 or v is None: v=samp(t.wall[b],q[0]-p[0],q[1]-p[1]);
            else:
                u=(q[1]-p[1]) if ax==0 else (q[0]-p[0])
                if (ax==0 and st[0]<0) or (ax==1 and st[1]>0): u=1-u
                vv=1-(q[2]-p[2]); v=None
                if c&8:
                    pt=t.panel[c>>19&3] if (c>>19&3)<3 else None
                    if pt: v=samp(pt,u,vv)
                w=t.side if ax==(0 if abs(FW[1])>abs(FW[0]) else 1) else t.wall
                if v is None: v=samp(w[b],u,vv)
                if v is None: v=samp(t.wall[b],u,vv)
                k=1.0
            if v is not None: return shade(PAL[v],tin,k)
        # things inside the cell, nearest first
        cand=[]
        cx,cy=p[0]+.5,p[1]+.5
        if b in (20,21):     # door: thin plane through the cell centre
            i=1 if b==20 else 0
            tt=(p[i]+.5-o[i])/d[i]
            if tin<=tt<=tout:
                u=o[1-i]+d[1-i]*tt-p[1-i]; cand.append((tt,samp(t.door,u,1-(o[2]+d[2]*tt-p[2])),1))
        if c&32 and (c>>28&15) in (12,13) and t.frame:   # door frame, stays when the door is open
            i=1 if (c>>28&15)==12 else 0
            tt=(p[i]+.5-o[i])/d[i]
            if tin<=tt<=tout:
                cand.append((tt-1e-6,samp(t.frame,o[1-i]+d[1-i]*tt-p[1-i],1-(o[2]+d[2]*tt-p[2])),1))
        if b in t.ff and ax>=0 and ax<2:
            q=[o[i]+d[i]*tin for i in range(3)]; u=q[1-ax]-p[1-ax]
            cand.append((tin,samp(t.ff[b],u,1-(q[2]-p[2])),1))
        elif 16<=b<=19 and t.stair:   # stairs: ramp through the cell (b-16: 0=N 1=S 2=E 3=W side is high, per the rotation table)
            nx,ny={16:(0,-1),17:(0,1),18:(1,0),19:(-1,0)}[b]
            # height = .5 + n.(pos-centre)
            den=d[2]-(nx*d[0]+ny*d[1])
            tt=(p[2]+.5+nx*(o[0]-cx)+ny*(o[1]-cy)-o[2])/den if abs(den)>1e-6 else -1
            if tin<=tt<=tout:
                u=(o[0]+d[0]*tt-p[0]) if ny else (o[1]+d[1]*tt-p[1]); s=1-(o[2]+d[2]*tt-p[2])
                rows=[r for r in t.stair if any(v is not None for v in r)]
                cand.append((tt,samp(rows,.15+.7*u,s),1))
        if (b in t.spr and t.spr[b]) or (c&32 and t.aux.get(c>>28&15)):
            s,sc=(t.spr[b],1) if b in t.spr and t.spr[b] else (t.aux[c>>28&15],1)
            den=d[0]*FW[0]+d[1]*FW[1]
            tt=((cx-ex)*FW[0]+(cy-ey)*FW[1])/den
            if tt>0.05:
                X,Y,Z=ex+d[0]*tt,ey+d[1]*tt,ez+d[2]*tt
                u=((X-cx)*R[0]+(Y-cy)*R[1])*80/len(s[0])+.5; v=1-(Z-p[2])*80/len(s)
                if 0<=u<1 and 0<=v<1: cand.append((tt,samp(s,u,v),1))
        if c&1 and d[2]<0:   # floor plate at the bottom of the cell
            tt=(p[2]+.004-o[2])/d[2]
            if tin-.02<=tt<=tout:
                ft=t.floor[c>>9&3]
                if ft: cand.append((tt,samp(ft,o[0]+d[0]*tt-p[0],o[1]+d[1]*tt-p[1]),1))
        for tt,v,k in sorted(cand,key=lambda q:q[0]):
            if v is not None: return shade(PAL[v],tt,k)
        if c&4 and d[2]<0:   # water surface
            lv=(c>>17&3)*.25+.1; tt=(p[2]+lv-o[2])/d[2]
            if tin<=tt<=tout:
                X,Y=o[0]+d[0]*tt,o[1]+d[1]*tt
                return shade((0x22,0x55,0x55) if (int(X*16)+int(Y*16))&1 else (0x44,0x88,0x77),tt)
        i=tm.index(tout); p[i]+=st[i]; tin=tout; tm[i]+=td[i]; ax=i
        if not(0<=p[i]<(F if i==2 else W)): break
    if dz<=0: return (4,6,10)
    return sky(dz)

# ---- original view -------------------------------------------------------------------------------------------------
def original(m,X,Y,Z,dr):
    from frustum import COORDS,OFFS
    fx,fy=((0,-1),(1,0),(0,1),(-1,0))[dr]; rx,ry=((1,0),(0,1),(-1,0),(0,-1))[dr]
    buf=[[None]*142 for _ in range(84)]; st=m.style
    def rot(b):
        if b in (20,21) and dr&1: return 41-b
        if 16<=b<=19: return 16+((0,1,2,3),(2,3,1,0),(1,0,3,2),(3,2,0,1))[dr][b-16]
        return b
    for i,(fw,rt,up) in enumerate(COORDS):
        c=m.cell(X+fw*fx+rt*rx,Y+fw*fy+rt*ry,Z+up)
        if c is None: continue
        pos=OFFS[i][0]
        def fl():
            if c&1: st.draw(buf,c>>9&3,pos)
        def ax():
            a=c>>28&15
            if c&32 and a<8 and a!=7 and i!=66 and st.t[31+a]: st.draw(buf,31+a,pos)
        def bl():
            if c&2 and i!=66:
                b=rot(blk(c))
                if b<=21 and st.t[4+b]: st.draw(buf,4+b,pos)
        def pn():
            if c&8 and st.t[28+(c>>19&3)]: st.draw(buf,28+(c>>19&3),pos)
        for g in ((ax,bl,pn,fl) if pos<=20 else (fl,ax,bl,pn)): g()
    return [[sky((42-y)/120) if v is None and y<42 else (4,6,10) if v is None else PAL[v] for v in r] for y,r in enumerate(buf)]

def up(rows,k): return [[p for p in r for _ in range(k)] for r in rows for _ in range(k)]

if __name__=='__main__':
    a=sys.argv; m=Map(int(a[1])); x,y,z,ang=float(a[2]),float(a[3]),float(a[4]),float(a[5])
    if '--orig' in a:
        dr=int(a[a.index('--orig')+1]); o=up(original(m,int(x),int(y),int(z),dr),4)
        fx,fy=((0,-1),(1,0),(0,1),(-1,0))[dr]
        r=render(m,x-fx,y-fy,int(z)+.5,dr*90,568,336,120)
        png(a[6],568*2+16,336,[p+[(60,0,60)]*16+q for p,q in zip(o,r)])
    else:
        r=render(m,x,y,z,ang,640,378,88); png(a[6],640,378,r)
