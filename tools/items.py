"""Item icons (Game/Items.gfx) as a numbered contact sheet, and item records (286 bytes) from Game/GameFast.dat."""
import sys,struct,re; sys.path.insert(0,'tools')
from gfx import *
d=open('bin/hd/Game/Items.gfx','rb').read()
first=struct.unpack('>I',d[28:32])[0]
n=0
while True:
    r=struct.unpack('>5hi',d[18+n*14:32+n*14])
    if 18+n*14>=first or r[0]<=0 or r[0]>128: break
    n+=1
print('icons',n,'header',d[:18].hex(),'first data',first)
mask=struct.unpack('>H',d[8:10])[0]; print('mask plane',mask)
class I(Style):
    def __init__(s): s.d=d; s.t=[0]
st=I(); W,H=72,40; C=12; R=(n+C-1)//C
sheet=[[None]*(W*C) for _ in range(H*R)]
for k in range(n):
    m=st.bitmap(0,k)
    if not m: continue
    for j,r in enumerate(m[5][:H]):
        for i,v in enumerate(r[:W]): sheet[k//C*H+j+4][k%C*W+i+4]=v
png('out/items.png',W*C*2,H*R*2,scale(sheet,2))
print('sizes',sorted({struct.unpack('>2h',d[18+k*14:22+k*14]) for k in range(n)}))
g=open('bin/hd/Game/GameFast.dat','rb').read()
best=None
for o in range(0,len(g)-286*20,2):
    if all(32<=g[o+k*286+j]<127 for k in range(0,20,4) for j in range(3)) and all(g[o+k*286+256]<=7 and 0<struct.unpack('>H',g[o+k*286+260:o+k*286+262])[0]<60000 for k in range(0,20,4)):
        best=o; print('table candidate',o,g[o:o+40]); break
if best is not None:
    k=0
    while best+(k+1)*286<=len(g) and 32<=g[best+k*286]<127:
        r=g[best+k*286:best+k*286+286]; print(k+1,re.split(rb'[\0\n]',r[:60])[0].decode('latin1'),'|',r[256:286].hex()); k+=1
