"""grid.py out.png cols in1 in2 ... : puts equally sized PNGs (from the test program) into one sheet, halved"""
import sys,zlib,struct
def rd(p):
    d=open(p,'rb').read(); w,h=struct.unpack('>II',d[16:24]); i=8; z=b''
    while i<len(d):
        n=struct.unpack('>I',d[i:i+4])[0]
        if d[i+4:i+8]==b'IDAT': z+=d[i+8:i+8+n]
        i+=12+n
    r=zlib.decompress(z); s=w*3+1
    return w,h,[r[y*s+1:y*s+s] for y in range(h)]
out,cols,fs=sys.argv[1],int(sys.argv[2]),sys.argv[3:]
im=[rd(f) for f in fs]; w,h=im[0][:2]; rows=[]
for k in range(0,len(im),cols):
    for y in range(h): rows.append(b'\0'+b''.join(i[2][y] for i in im[k:k+cols])+b'\0'*(3*w*(cols-len(im[k:k+cols]))))
ch=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
open(out,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',w*cols,len(rows),8,2,0,0,0))+ch(b'IDAT',zlib.compress(b''.join(rows),6))+ch(b'IEND',b''))
