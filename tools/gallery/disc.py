"""Bounded read-only XDVDFS and Giants IGA v8 access for the Android worker."""
import lzma
import os
import struct
import xdvdfs

LZ = [dict(id=lzma.FILTER_LZMA1, lc=3, lp=0, pb=2, dict_size=32768)]


class Disc:
    def __init__(self, path):
        self.stream = open(path, "rb")
        self.length = os.fstat(self.stream.fileno()).st_size
        base = xdvdfs.find_partition(self.stream)
        roots = self.read(base + 65556, 8)
        self.files = {}
        seen = set()

        def directory(sector, size, prefix):
            if sector in seen or len(seen) > 4096 or size > 4194304 or len(prefix) > 256:
                raise ValueError("Invalid disc directory")
            seen.add(sector)
            data = self.read(base + sector*2048, size)
            stack, offsets = [0], set()
            while stack:
                off = stack.pop()
                if off in offsets or off+14 > size:
                    continue
                offsets.add(off)
                l, r, s, n, flags, length = struct.unpack_from("<HHIIBB", data, off)
                if l == r == 65535:
                    continue
                stack.extend(k*4 for k in (l,r) if k)
                name = data[off+14:off+14+length].decode("latin1").lower()
                if not name or name in (".", "..") or "/" in name or "\0" in name:
                    raise ValueError("Invalid disc entry")
                path = prefix + "/" + name
                if flags & 16:
                    if n:
                        directory(s, n, path)
                elif n:
                    if len(self.files) > 100000:
                        raise ValueError("Too many disc entries")
                    self.files[path] = (base + s*2048, n)
        directory(*struct.unpack("<II", roots), "")
        if "/character/107_whale.bld" not in self.files or "/permanent/global.arc" not in self.files:
            raise ValueError("Choose a Giants Xbox 360 ISO")

    def read(self, pos, size):
        if not (0 <= size <= 64*1024*1024 and 0 <= pos <= self.length-size):
            raise ValueError("Invalid disc range")
        self.stream.seek(pos)
        block = self.stream.read(size)
        if len(block) != size:
            raise IOError("Disc unavailable")
        return block

    def entries(self, path):
        offset, size = self.files[path]
        head = self.read(offset, 52)
        if head[:8] != b'IGA\x1a\x08\0\0\0':
            raise ValueError("Unsupported Giants archive")
        count = struct.unpack_from("<I", head, 12)[0]
        start, length = struct.unpack_from("<II", head, 28)
        if count > 65536 or 52+16*count > size or start+length > size:
            raise ValueError("Invalid archive index")
        table = self.read(offset+52+4*count, 12*count)
        names = self.read(offset+start, length)
        for i, (p,n,flags) in enumerate(struct.iter_unpack("<III",table)):
            a = struct.unpack_from("<I", names, i*4)[0]
            label = names[a:names.index(b'\0',a)].decode("latin1")
            yield label, offset+p, n, flags, offset+size

    def entry(self, pos, size, flags, end):
        if not 0 < size <= 64*1024*1024 or pos >= end:
            raise ValueError("Invalid asset size")
        if flags == 0xffffffff:
            if pos+size > end:
                raise ValueError("Truncated asset")
            return self.read(pos, size)
        result = bytearray()
        while len(result) < size:
            n = min(size-len(result), 32768)
            header = self.read(pos, 7)
            if header[2:] == b'\x5d\x00\x80\0\0':
                used = 7 + int.from_bytes(header[:2], "little")
                chunk = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=LZ).decompress(
                    self.read(pos+7, min(used+1,end-pos-7)), n)
            else:
                used = n
                chunk = self.read(pos,n)
            if len(chunk) != n or pos+used > end:
                raise ValueError("Truncated archive")
            result.extend(chunk)
            pos += (used+255) & ~255
        return bytes(result)

    def level(self, path):
        return next(self.entry(*args) for name,*args in self.entries(path) if name.lower() == "level.bld")
