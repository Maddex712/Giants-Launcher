#!/usr/bin/env python3
"""Read character geometry from the owner's Giants ISO on the Odin.

Run from the source root with adb on PATH. No game data is shipped.
Only reads the necessary sectors. Writes meshes to private/models for local use.
"""

import struct, subprocess, sys, pathlib, re, shlex

sys.path.insert(0, "lib/forge/tools/shaders")
import xdvdfs
import giants_extract as iga

extras = "--extras" in sys.argv
if extras:
    sys.argv.remove("--extras")
iso = (
    sys.argv[1]
    if len(sys.argv) > 1
    else subprocess.check_output(
        ["adb", "shell", "ls /sdcard/Roms/xb360/*Giants*.iso"], text=True
    ).strip()
)
if not iso.endswith(".iso") or "\n" in iso:
    raise SystemExit("Supply one Giants ISO path on the device.")


class Disc:
    def seek(self, o):
        self.o = o

    def read(self, n):
        cmd = f"dd if={shlex.quote(iso)} bs=2048 skip={self.o // 2048} count={(n + self.o % 2048 + 2047) // 2048} 2>/dev/null"
        data = subprocess.check_output(["adb", "exec-out", cmd])
        return data[self.o % 2048 : self.o % 2048 + n]


f = Disc()

base = xdvdfs.find_partition(f)
f.seek(base + 32 * 2048 + 20)
listing = []
xdvdfs.walk(f, base, *struct.unpack("<II", f.read(8)), "", listing)
files = {name.lower(): (base + sector * 2048, n) for name, n, sector in listing if n}
out = pathlib.Path("private/models")
out.mkdir(parents=True, exist_ok=True)


def entries(path):
    pos, n = files[path]
    f.seek(pos)
    head = f.read(min(n, 65536))
    ents = iga.iga_entries(head)
    if not ents:
        return
    offs, names = struct.unpack_from("<II", head, 28)
    f.seek(pos + offs)
    names = f.read(names)
    for i, (o, len_, flag) in enumerate(ents):
        start = struct.unpack_from("<I", names, i * 4)[0]
        name = names[start:].split(b"\0", 1)[0].decode("latin-1")
        yield name, pos + o, len_, flag


def entry(pos, n, flag):
    f.seek(pos)
    data = f.read(n)
    if flag == 0xFFFFFFFF:
        return data
    return iga.unpack(lambda o, n: data[o : o + n], 0, n)


if extras:
    import tempfile
    from PIL import Image

    hats, scenes = pathlib.Path("private/hats"), pathlib.Path("private/scenes")
    hats.mkdir(exist_ok=True)
    scenes.mkdir(exist_ok=True)
    for path in sorted(files):
        if not re.fullmatch(r"/outfit/hat_[0-9]{3}\.bld", path):
            continue
        for name, offset, length, flags in entries(path):
            if name.lower() == "level.bld":
                (hats / (path.split("/")[-1] + "0")).write_bytes(entry(offset, length, flags))
                break

    for name, offset, length, flags in entries("/permanent/global.arc"):
        scene = re.search(r"ui_levelfullscreen2/(fullscreen_2[0-9]{2}\.png)/", name)
        if not scene:
            continue
        with tempfile.TemporaryDirectory() as td:
            raw = pathlib.Path(td) / "scene.igz"
            raw.write_bytes(entry(offset, length, flags))
            meta = subprocess.check_output(["private/giants-textures", raw, td], text=True)
            texture, width, height, *_ = meta.split()
            rgba = (raw.parent / texture).read_bytes()
            Image.frombytes("RGBA", (int(width), int(height)), rgba).save(scenes / scene[1])
    sys.exit(0)


# Giants IGZ v6. Same pool and delta tables as src/shared/art/alchemy_archive.cpp.
def extract(b):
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

# Separate level archives contain the actual alternate meshes and their materials.
editions=out/"editions"
editions.mkdir(exist_ok=True)
for path in sorted(files):
    if not re.match(r"^/character/\d{3}_.*_(legendary|alt|dark|red)\.bld$", path):
        continue
    raw=editions/pathlib.Path(path).with_suffix(".igz").name
    if not raw.exists():
        source=next(args for name,*args in entries(path) if name.lower()=="level.bld")
        raw.write_bytes(entry(*source))

seen=set()
for path in sorted(files,key=len):
    match=re.match(r"^/character/(\d{3})_.+\.bld$",path)
    if path.endswith(("113_sniper.bld","_legendary.bld","_dark.bld","_alt.bld","_red.bld")):continue
    if not match or match[1]=="099" or match[1] in seen: continue
    id=int(match[1])
    try:
        for name,pos,size,flag in entries(path):
            if name.lower()!="level.bld": continue
            raw=out/pathlib.Path(path).with_suffix(".igz").name
            if not raw.exists(): raw.write_bytes(entry(pos,size,flag))
            parts=extract(raw.read_bytes())
            seen.add(match[1])
            print(id,[len(v) for v,i in parts],flush=True)
            if not parts: continue
            with (out/(str(id)+".mesh")).open("wb") as dest:
                for vs,idx in parts:
                    dest.write(struct.pack("<II",len(vs),len(idx)))
                    for row in vs:dest.write(struct.pack("<3f",*row))
                    dest.write(struct.pack("<%dH"%len(idx),*idx))
    except Exception as e:
        print(path,repr(e),flush=True)
