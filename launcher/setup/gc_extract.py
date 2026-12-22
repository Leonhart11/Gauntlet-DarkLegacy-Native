"""Extract a GameCube disc image (.iso, .gcm or .ciso) into <out>/sys and <out>/files, the layout Dolphin's
"Extract Entire Disc" gives. Used by setup.ps1; prints "progress N" lines (0-100) while it copies.
usage: python gc_extract.py <image> <out dir> [game id]   exit 2: not a GameCube image, 3: another game"""
import os, struct, sys

CHUNK = 4 << 20


class Image:
    def __init__(self, path):
        self.f = open(path, "rb")
        hdr = self.f.read(0x8000)
        self.ciso = hdr[:4] == b"CISO"
        if self.ciso:
            self.bs = struct.unpack_from("<I", hdr, 4)[0]
            self.pos, idx = {}, 0
            for i, b in enumerate(hdr[8:]):
                if b:
                    self.pos[i] = idx
                    idx += 1

    def read(self, off, n):
        if not self.ciso:
            self.f.seek(off)
            return self.f.read(n)
        r = bytearray()
        while n > 0:
            blk, o = divmod(off, self.bs)
            k = min(n, self.bs - o)
            if blk in self.pos:
                self.f.seek(0x8000 + self.pos[blk] * self.bs + o)
                r += self.f.read(k)
            else:
                r += bytes(k)
            off += k
            n -= k
        return bytes(r)


def main():
    src, out = sys.argv[1], sys.argv[2]
    img = Image(src)
    be = lambda d, o: struct.unpack_from(">I", d, o)[0]
    boot = img.read(0, 0x440)
    if len(boot) < 0x440 or be(boot, 0x1C) != 0xC2339F3D:      # the GameCube disc magic word
        print("not a GameCube disc image")
        sys.exit(2)
    gid = boot[:6].decode("latin-1")
    print("game " + gid, flush=True)
    if len(sys.argv) > 3 and gid != sys.argv[3]:
        sys.exit(3)
    dol_off, fst_off, fst_size = be(boot, 0x420), be(boot, 0x424), be(boot, 0x428)
    os.makedirs(os.path.join(out, "sys"), exist_ok=True)

    def w(p, d):
        with open(os.path.join(out, p), "wb") as f:
            f.write(d)
    dh = img.read(dol_off, 0x100)
    dsize = max(be(dh, i * 4) + be(dh, 0x90 + i * 4) for i in range(18))
    w("sys/main.dol", img.read(dol_off, dsize))
    w("sys/boot.bin", boot)
    w("sys/bi2.bin", img.read(0x440, 0x2000))
    apl = img.read(0x2440, 0x20)
    w("sys/apploader.img", img.read(0x2440, 0x20 + be(apl, 0x14) + be(apl, 0x18)))
    fst = img.read(fst_off, fst_size)
    w("sys/fst.bin", fst)
    n = be(fst, 8)
    strs = 12 * n
    total = sum(be(fst, i * 12 + 8) for i in range(1, n) if fst[i * 12] == 0) or 1
    done, shown = [0], [-1]

    def name(i):
        o = be(fst, i * 12) & 0xFFFFFF
        return fst[strs + o:fst.index(b"\0", strs + o)].decode("latin-1")

    def walk(i, end, path):
        while i < end:
            nm = name(i)
            if fst[i * 12] == 1:
                p = os.path.join(path, nm)
                os.makedirs(p, exist_ok=True)
                i = walk(i + 1, be(fst, i * 12 + 8), p)
                continue
            o, s = be(fst, i * 12 + 4), be(fst, i * 12 + 8)
            with open(os.path.join(path, nm), "wb") as f:
                while s > 0:
                    k = min(s, CHUNK)
                    f.write(img.read(o, k))
                    o += k
                    s -= k
                    done[0] += k
                    pc = done[0] * 100 // total
                    if pc != shown[0]:
                        shown[0] = pc
                        print("progress %d" % pc, flush=True)
            i += 1
        return i
    fd = os.path.join(out, "files")
    os.makedirs(fd, exist_ok=True)
    walk(1, n, fd)
    print("done")


if __name__ == "__main__":
    main()
