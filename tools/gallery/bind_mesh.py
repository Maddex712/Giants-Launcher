import struct

# Giants IGZ v6. Same pool and delta tables as src/shared/art/alchemy_archive.cpp.
def extract(b, id):
    assert b[:8] == b"IGZ\1\0\0\0\6"
    def u(p):
        return struct.unpack_from(">I", b, p)[0]
    def ptr(x):
        return u(32 + 16*(x>>24)) + (x & 0xffffff)
    p=u(16)
    tables={}
    for _ in range(u(p+16)):
        if not tables: p+=u(p+12)
        tables[u(p)]=(p+u(p+20),u(p+12))
        p+=u(p+16)
    names=b[tables[0][0]:tables[0][0]+16384].split(b"\0")
    start,count=tables[5]
    handles=tables[10][0]
    nib=iter(c for byte in b[start:] for c in (byte&15,byte>>4))
    x=0
    parts=[]
    for _ in range(count):
        val=shift=0
        while True:
            c=next(nib)
            val |= (c&7)<<shift
            if c<8: break
            shift+=3
        x=(x+val*4+4)&0xffffffff
        g=ptr(x)
        if names[u(g)] != b'igGeometryAttr': continue
        v,i=[ptr(u(g+o)) for o in (16,20)]
        if names[u(v)]!=b'igVertexBuffer' or names[u(i)]!=b'igIndexBuffer': continue
        n,m=u(v+8),u(i+8)
        if not n or not m or m%3: continue
        vh,ih=[handles+u(o+20)*8 for o in (v,i)]
        a,h=ptr(u(vh+4)),ptr(u(ih+4))
        # Skinned position/UV/weights/indices/tangent, followed by a separate 4 or 8 byte stream.
        if not any(0 <= (u(vh)&0xfffffff)-stride*n < 64 for stride in (44,48)): continue
        vs=[struct.unpack_from(">3f",b,a+40*k) for k in range(n)]
        if not all(abs(j)<60 for r in vs for j in r): continue
        idx=struct.unpack_from(">%dH"%m,b,h)
        if max(idx)>=n: continue
        # Thumpback's free chain is laid out in a straight line pending
        # runtime physics. Exclude just those disconnected links in bind pose.
        if id==107 and n==2408:
            idx=[j for k in range(0,m,3) if all(vs[t][2]<2.5 for t in idx[k:k+3]) for j in idx[k:k+3]]
        # Omit detached VFX cards, projectiles and secondary transformations.
        omit={24:{79},31:{38},32:{38,54},105:{16,47},106:{761,109,284},
              108:{2614,204,94},109:{4},111:{90,100,1429},114:{307,37,212,368},
              115:{517,82}}
        if n in omit.get(id,set()):continue
        parts.append((vs,idx))
    return parts

