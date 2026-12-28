# Reads tiles of all planes and attributes of tiles from a WWD map.
import struct,zlib
EMPTY=-2;FILL=-1
class Plane:pass
def load(path):
    d=open(path,'rb').read()
    flags=struct.unpack_from('<i',d,8)[0]
    off=16+64*3+256+128*2
    sx,sy,_,n,pp,ap,us,ck=struct.unpack_from('<iiiIIIIi',d,off)
    if flags&2: d=d[:1524]+zlib.decompress(d[1524:])
    planes=[]
    for i in range(n):
        o=pp+160*i
        p=Plane(); p.flags=struct.unpack_from('<i',d,o+8)[0]
        p.name=d[o+16:o+80].split(b'\0')[0].decode('latin1')
        v=struct.unpack_from('<11i5I4i',d,o+80)
        p.w,p.h=v[4],v[5]; p.nobj=v[12]; p.main=bool(p.flags&1)
        t=struct.unpack_from('<%dI'%(p.w*p.h),d,v[13])
        t=[EMPTY if x==0xffffffff else FILL if x==0xeeeeeeee else x for x in t]
        p.t=[list(t[y*p.w:(y+1)*p.w]) for y in range(p.h)]
        p.objs=[]
        q=v[15]
        for _ in range(p.nobj):
            h=struct.unpack_from('<71i',d,q); 
            q+=284
            s=[]
            for k in range(4):
                s.append(d[q:q+h[1+k]].decode('latin1')); q+=h[1+k]
            p.objs.append((s[1],s[2],h[5],h[6],h[7],s[3]))
        planes.append(p)
    n2=struct.unpack_from('<i',d,ap+8)[0]; q=ap+32; at=[]
    for i in range(n2):
        ty=struct.unpack_from('<i',d,q)[0]
        if ty==1:
            _,_,w,h,a=struct.unpack_from('<5i',d,q); at.append((1,a)); q+=20
        elif ty==2:
            r=struct.unpack_from('<10i',d,q); at.append((2,)+r[4:]); q+=40
        else: raise Exception(ty)
    return planes,at
