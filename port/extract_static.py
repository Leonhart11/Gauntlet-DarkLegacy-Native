"""Extract the three assets the game keeps inside main.dol (the static model, its animations and the 8x8 font)
for the PC build, the same bytes dtk's `extract:` step gives the GameCube build (config/GUNE5D/config.yml).
Addresses and sizes come from config/GUNE5D/symbols.txt.
usage: python extract_static.py <main.dol> <output include folder>   (writes <folder>/assets/*.inc)"""
import os, re, struct, sys

ASSETS = {"gStaticModelData": "static_model", "gStaticAnimData": "static_anim", "gDefaultFontData": "default_font"}
here = os.path.dirname(os.path.abspath(__file__))


def symbols():
    out = {}
    with open(os.path.join(here, "..", "config", "GUNE5D", "symbols.txt")) as f:
        for line in f:
            m = re.match(r"(\w+) = \.\w+:0x([0-9A-Fa-f]+); // .*size:0x([0-9A-Fa-f]+)", line)
            if m and m.group(1) in ASSETS:
                out[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16))
    return out


def dol_read(dol, addr, size):
    """bytes at a GameCube address, through the DOL's section table (7 text and 11 data sections)"""
    for i in range(18):
        off, = struct.unpack_from(">I", dol, i * 4)
        start, = struct.unpack_from(">I", dol, 0x48 + i * 4)
        length, = struct.unpack_from(">I", dol, 0x90 + i * 4)
        if start <= addr and addr + size <= start + length:
            return dol[off + addr - start: off + addr - start + size]
    sys.exit("address 0x%08X is not in main.dol" % addr)


def main():
    dol = open(sys.argv[1], "rb").read()
    outdir = os.path.join(sys.argv[2], "assets")
    os.makedirs(outdir, exist_ok=True)
    syms = symbols()
    for sym, name in ASSETS.items():
        if sym not in syms:
            sys.exit("no %s in symbols.txt" % sym)
        data = dol_read(dol, *syms[sym])
        lines = [", ".join("0x%02X" % b for b in data[i:i + 16]) + "," for i in range(0, len(data), 16)]
        with open(os.path.join(outdir, name + ".inc"), "w") as f:
            f.write("\n".join(lines) + "\n")
        print("%s: %d bytes" % (name, len(data)))


if __name__ == "__main__":
    main()
