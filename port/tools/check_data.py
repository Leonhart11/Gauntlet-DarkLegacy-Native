"""Made-up game files for port/tools/check.py. They hold nothing from the disc: every file is written from the structs
the game's own loaders read, with simple shapes, flat levels and one boss, just enough to start, play a level, fight and
save. Names come from the game's source, so that lookups by name find something.

make(folder, path) writes the file the game asked for (and those that belong to it); False when it doesn't know it."""
import glob
import os
import re
import struct

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CODE = os.path.join(ROOT, "src", "code")
WORLDS = ("battle", "castle", "desert", "dream", "forest", "hell", "ice", "mount", "temple", "tower", "town")
HERO_MODEL_NAMES = 60       # a hero's model slot holds 46 KB
BOSS_LEVEL = 5              # the sixth level of every world is the dragon's; on the disc that is so in the mountains (205)
pack = struct.pack


def source(pattern):
    for f in sorted(glob.glob(os.path.join(CODE, pattern), recursive=True)):
        with open(f, encoding="latin-1") as h:
            yield h.read()


NAMES = sorted({n for text in source("**/*.c*") for n in re.findall(r'"([A-Z][A-Z0-9_]{2,14})"', text)})
TREES = sorted({n for text in source("game/*.c") for n in re.findall(r'AtreeMatch\([^;"]*"([A-Z0-9_]+)"', text)})
WORLD_OBJECTS = sorted({n for text in source("game/*.c") for n in re.findall(r'FindWorldObject\("([^"%]{1,15})"\)', text)})


def pad(b, n):
    return b + b"\0" * (-len(b) % n)


def text(s, n):
    return s.encode()[:n - 1].ljust(n, b"\0")


def wad(parts):
    """parts: (tag, bytes, count)"""
    offset, table, body = 16 + 16 * len(parts), b"", b""
    for tag, data, count in parts:
        table += pack("<IIII", struct.unpack(">I", tag.encode())[0], offset + len(body), count, 0)
        body += pad(data, 16)
    return pack("<4I", 16, len(parts), 0, 0) + table + body


# ---------------------------------------------------------------- models and animation trees

def model(names, name):
    """objects.ngc and textures.ngc: one object and one 8x8 texture for each name"""
    n = len(names)
    objects = 0xA0
    textures = objects + n * 0x40
    objdefs = textures + n * 0x40
    texdefs = objdefs + n * 0x18
    subobjs = (texdefs + n * 0x24 + 15) & ~15
    geom = (subobjs + n * 8 + 31) & ~31
    bits = geom + n * 64
    end = (bits + n + 31) & ~31
    obj = sub = tex = pixels = b""
    for i in range(n):
        two = i % 5 == 0        # every fifth object has a second part
        obj += pack("<ffIiHHHhIIiiiI16x", 1.0, 1.0, 0, 2 if two else 1, 1, i % n, 0, 0, subobjs + i * 8 if two else 0, geom + i * 64, 3, 1, i, 0)
        sub += pack("<HHHh", 1, (i + 1) % n, 0, 0)
        tex += pack("<BbBBHHHHIHHHHHHI", 0x02 if i % 2 else 0x10, 0, 0, 1, 3, 3, 0, 0, len(pixels), 0, 0, 1, 8, 8, 0, 0) + b"\0" * 0x20
        pixels += pack("<I", 0x80008000 | i) * (160 if i % 2 == 0 else 32)
    head = (pack("<32s32sI4I", b"dir", name.encode(), 0xF00B000D, n, n, n, n)
            + pack("<10I", objects, textures, objdefs, texdefs, subobjs, geom, bits, end, end + len(pixels), bits) + pack("<HHI28x", 0, 0, 0))
    out = head + obj + tex + b"".join(pack("<16sfhh", x.encode(), 1.0, i, 1) for i, x in enumerate(names))
    out += b"".join(pack("<30shHH", x.encode(), i, 8, 8) for i, x in enumerate(names))
    return (out.ljust(subobjs, b"\0") + sub).ljust(end, b"\0"), pixels


def particles():
    b = pack("<IhbbIIIiII", 0x102, 0, ord("A"), 0, 0, 0, 0, 16, 4, 4) + pack("<4f", 1, 1, 1, 1) + pack("<IIfi", 0, 0, .5, 1) + text("FIRE", 32)
    return b.ljust(0x138, b"\0")


def anim(trees, sequences=24, nodes=4, repeat=1):
    """anim.ps2: every tree has the same few nodes and sequences S0, S1, ... of 10 frames"""
    first = (0x18 + 0x24 * len(trees) + 15) & ~15
    info = body = b""
    for k, tree in enumerate(trees):
        header = 0x38 + 0x30 * sequences
        node = header + 0x1C + 32 + 32 * sequences + 0x40
        objanim = node + 0x3C * nodes
        psys = (objanim + 8 + 0x28 * sequences + 7) & ~7
        b = pack("<4Iii30sh", 0x38, header, objanim, node, nodes, sequences, b"", 0)
        b += b"".join(text("S%d" % i, 32) + pack("<6hI", 10, 30, repeat if i else 1, 0, 1 if i == 0 else 0, 0, 0) for i in range(sequences))
        keys = 0x3C + 32 * sequences
        b += pack("<5III", 0x1C, 0x1C, 0x1C, keys, keys, 1, 1) + pack("<8f", *[0.1] * 8)
        b += b"".join(pack("<HHI", 0x4077, 1, 0) for _ in range(sequences * 4)) + b"\0" * 64

        def one(name, kind, offset, parent):
            return text(name, 0x14) + pack("<6f", 0, 1, 0, 0, 0, 0) + pack("<hhiii", kind, 0, 0, offset, parent)
        b += one(NAMES[k % len(NAMES)], 1, 0x3C, -1) + one(NAMES[(k + 1) % len(NAMES)], 1, 0x3C + 8 * sequences, 0)
        b += one("", 2, 8, 0) + one("PSYSA", 4, psys - 0x38, 0)
        b += b"".join(one(NAMES[(k + j) % len(NAMES)], 0, 0, 1) for j in range(4, nodes))
        b += pack("<ii", 8, sequences) + (text(NAMES[2], 32) + pack("<ihh", 0, 4, 0)) * sequences
        info += text(tree, 32) + pack("<i", first + len(body))
        body += pad(b.ljust(psys, b"\0") + particles(), 16)
    texmod = pack("<hh32s32siihhii", 0, 0, text(NAMES[0], 32), text(NAMES[1], 32), 0, 1, 2, 0, 1, 0)
    end = first + len(body)
    head = pack("<hhIiIiI", len(trees), 8, 0x18, 1, end, 1, end + 0x58)
    return (head + info).ljust(first, b"\0") + body + texmod + particles()


def anim_for(folder):
    if folder.endswith("/anim"):        # players/<hero>/anim
        return anim([folder.split("/")[-2].upper()], 200, 26)
    if "/sfx" in folder:
        return anim(["WND_THROW%d" % i for i in range(1, 7)] + ["WEAP_HOLD_" + c for c in ("RED", "BLU", "YEL", "GRE")]
                    + ["FAMILIAR1", "FAMILIAR2", "FAMILIAR_SPIT"], 2)
    if "/players/" in folder:
        return anim(["WND_THROW0", "AXE_THROW0"], 2)
    if folder.endswith("/monsters/dragon"):
        return anim(["DRAGON", "GMETER"], 24, repeat=0)
    return anim(TREES + NAMES[:400], 2)


# ---------------------------------------------------------------- levels

def level():
    """worlds.ps2: a flat square with every kind of item, starts, exits and cameras"""
    cells, side = 8, 400.0
    half = side / 2

    def thing(name, flags, following, child, tris, first, pos):
        return text(name, 16) + pack("<ihbbI3fIhhfbbhi", flags, 0, 0, 0, 0, *pos, 1, following, child, 500.0, 0, 0, tris, first)

    def triangle(corner, a, b):
        return pack("<hhf3f3f4h", -1, 1, 1 / 16.0, 0, 1, 0, *corner, *[int(x * 16) for x in a + b])

    def place(kind, number, pos):
        return pack("<BBh3f3f", kind, 10, number, *pos, 0, 0, 0)

    n = 12 + len(WORLD_OBJECTS)
    names = NAMES[:12] + WORLD_OBJECTS
    things = [thing(names[0], 0xFF, 1, 4, 2, 0, (0, 0, 0)), thing(names[1], 0, 2, -1, 0, 0, (5, 0, 0)),
              thing(names[2], 0, 3, -1, 0, 0, (10, 0, 0)), thing("PSYSA", 0x800, -1, -1, 0, 0, (3, 1, 3))]
    things += [thing(names[i], 0, i + 1 if i < n - 1 else -1, -1, 0, 0, (i * 4.0 - 20, 2, 10)) for i in range(4, n)]
    ground = triangle((-half, 0, -half), (0, side), (side, 0)) + triangle((half, 0, half), (0, -side), (-side, 0))

    # powerups of every sort but the obelisk (the game leaves it out), then every other type
    items = [(1, k) for k in range(1, 16) if k != 12] + [(t, k) for t in (2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13) for k in range(3)]
    kinds = places = b""
    for i, (kind, sub) in enumerate(items):
        kinds += pack("<iihh7f", kind, sub, 1, 0, 2.0, 2.0, 2.0, 2.0, 0, 0, 0) + text(NAMES[20 + i], 16)
        kinds += pack("<IIhhhhhhI", 0, 0, 10, 0, 20, 0, 0, 0, 0)
        places += (pack("<hbbhh", i, 0, 0, -1, 0) + b"\0" * 16 + pack("<6f", i % 12 * 8.0 - 50, 0, -20.0 - 8 * (i // 12), 0, 0, 0)
                   + pack("<6h", 1, 0, 1, 0, 0, 0))

    spots = b"".join(place(k, i, p) for k, i, p in (
        (1, 0, (0, 20, 30)), (2, 1, (5, 20, 30)), (2, 2, (-15, 20, 30)), (2, 3, (5, 20, -30)), (2, 0, (45, 20, 30)), (3, 0, (0, 20, 30)),
        (4, 0, (10, 20, 30)), (6, 0, (-20, 0, 20)), (7, 0, (0, 0, 0)), (5, 0, (10, 0, 10)), (8, -1, (30, 0, 30)), (9, 0, (0, 20, 20))))
    cameras = [*range(0xC9, 0xCE), 0xC6, *range(0xF0, 0xFE), *range(0xDC, 0xEA), *range(0xAA, 0xB8)]     # the tower's (LinkTriggerToCam)
    spots += b"".join(place(9, c, (k * 2.0 - 40, 20, 30)) for k, c in enumerate(cameras))
    moves = pack("<5III", 0x1C, 0x1C, 0x1C, 0x3C, 0x3C, 1, 1) + pack("<8f", *[.1] * 8) + pack("<HHI", 0x4077, 1, 0) * 4 + b"\0" * 64

    parts = [b"".join(things), ground, pack("<I", 1 << 22) * cells * cells, pack("<4h", 0, 2, 0, 1) + b"\0" * 8,
             b"".join(pack("<HHI", 0, cells - 1, i * cells) for i in range(cells)), kinds, places, spots, moves]
    at, body = [], b""
    for part in parts:
        at.append(0x80 + len(body))
        body += pad(part, 16)
    for part in (b"".join(pack("<hhHhfI", 4 + k, 30, 0, 0, 0.0, at[8] + 0x3C + 8 * k) for k in range(2)), particles()):
        at.append(0x80 + len(body))
        body += pad(part, 16)
    head = pack("<9i", n, at[0], 2, at[1], 0, at[2], 0, at[3], at[4]) + pack("<7f", -half, -10, -half, half, 50, half, side / cells)
    head += pack("<14I", cells, cells, len(items), at[5], len(items), at[6], len(spots) // 0x1C, at[7], 0xF00BAB02, at[8], 2, at[9], 1, at[10])
    return head.ljust(0x80, b"\0") + body


def world_wad(kind, name, letter):
    """wdata/<world>.wad: six levels"""
    levels = b""
    for i in range(6):
        boss = i == BOSS_LEVEL
        b = pack("<ihh4shh4s16s16s16sii6h3hxx4I", 0, 3, 1, text("%s%d" % (letter, i + 1), 4), 600, 0, b"", text("Level %d" % i, 16), b"", b"",
                 0x22 if boss else -1, 0, *((6, -1, -1, -1, -1, -1) if boss else range(6)), 0, 0, 0, 0, 0, 0, 0)
        b += pack("<7f", 0, 0, 10, 1000, 1, 1000, 1) + pack("<4h", 0, 20, 0, 0) + pack("<19f", *[1.0] * 19)
        levels += b[:0xE0] + pack("<3i", 1000, 100, 1000) + pack("<8f", .5, 0, -1, 0, 1, 1, 1, 1)
    enemies = b"".join(pack("<ii8s8s", i, 0, b"NONE", b"GRU") for i in range(6)) + pack("<ii8s8s", 0x22, 9, b"NONE", b"DRAGON")
    camera = pack("<hhf", 0, 0, .5) + pack("<7f", *[1.0] * 7) + pack("<BBh", 0, 0, 0) + pack("<3f", *[1.0] * 3) + pack("<hh", 10, 10) + pack("<13f", *[1.0] * 13)
    audio = text("NONE", 16) + pack("<hhi16shh8h", 0, 0, 0, b"NONE", 1, 0, *[1] * 8)
    world = pack("<i16sHhhh7I", kind, text(name, 16), 0, 0, 6, 1, *[0] * 7)
    return wad([("WRLD", world, 1), ("LEVL", levels, 6), ("ENMY", enemies, 7), ("CAMS", camera, 1), ("AUDS", audio, 1),
                ("SNDS", text("NONE", 16) + pack("<ihh", 0, 1, 1), 1), ("MAPS", b"\0" * 72, 1), ("BCAM", pack("<I20f", 0, *[1.0] * 20), 1)])


# ---------------------------------------------------------------- the boss, heroes and small files

def boss():
    """critter/dragon.wad: a body and a part joined to it, with every kind of move and attack but the falling rocks"""
    def effect(flags, following, name):
        return pack("<Iiii16s16s3fffhhIf", flags, following, -1, -1, text(name, 16), b"", 0, 1, 0, 1.0, 5.0, 0, 100, 0xFFFFFFFF, 1.0)
    effects = effect(0, -1, NAMES[3]) + effect(0x01000000, -1, NAMES[4]) + effect(0x02000000, 0, NAMES[5]) + effect(0x100, -1, NAMES[6])
    damage = b"".join(pack("<hhI6f3f5f4hff", t, 0, 1, 3, 60, 0, 0, .5, 0, 0, 1, 0, 5.0, 20, 40, 1, 2, t % 4, 1, 2, 3, .2, 0)
                      for t in (0, 1, 2, 3, 4, 5, 1, 7, 8, 9, 10, 11))
    target = pack("<8f", 0, 0, 0, -1, 0, 0, 0, 0)
    kinds = [0, 1, 0x10, 0x11, *range(0x20, 0x24), *range(0x31, 0x39), 0x40, 0x41, 0x42, *range(0x80, 0x89), 0xF0]
    moves = b""
    for i, t in enumerate(kinds):
        dies, attacks = t == 0x11, t >= 0x80
        moves += pack("<iiihh16s16s16siihhfhhhhhhhh", t, 0, 0xF00 if dies else i, -1, -1, text("MV%02X" % t, 16), text("S%d" % (i % 24), 16),
                      text(NAMES[1], 16), 2, 5, i % 12 if attacks else -1, (i + 5) % 12 if attacks else -1, 3.0, 8, 9, -1,
                      0 if dies else i % 4, i % 4, 1, -1, 0) + target + pack("<4f", 0, 0 if dies else 5, .1, 2.0 if dies else 0)
    patterns = b"".join(pack("<16shhfff8h", text("P%d" % k, 16), 0, 0, 1.0, 0, 0, *[19 + (k * 3 + j) % 9 for j in range(3)], *[-1] * 5) + target
                        for k in range(4))
    nodes = b"".join(pack("<16s4hff3ff16s4f", text(x, 16), 0, -1, -1, 0, 0, 1.0, 0, 1, 0, 3.0, text(x, 16), 1.0, 1.0, 0, 0) for x in NAMES[1:3])

    def part(sub, child, parent, lev):
        whole = parent < 0
        b = pack("<16s16s16s16s16shhbbhhhI", b"", text(NAMES[1], 16), text(NAMES[1], 16), text(NAMES[2], 16), b"", 0, sub, lev, 0, -1, -1, -1, 0x804)
        b += pack("<8f", 1, 1, 1, 1, 0, 0, 6, 4) + target + pack("<16f", 0, 999, 0, 50, 0, 3, 5, 0, 0, 2, 0, 6, 0, 0, 0, 1)
        b += pack("<Iffff", 0, 400, 100, 0, 0) + pack("<6h", 0, 1, 2, 60, 2, 2) + pack("<3fI", 0, 8, 0, 0)
        b += pack("<8h", len(kinds) if whole else 19, 0, 4 if whole else 0, 0, 2, 0, child, parent)
        return b.ljust(0x140, b"\0")
    return effects, damage, moves, patterns, nodes, part, len(kinds)


def boss_wad(with_part):
    effects, damage, moves, patterns, nodes, part, n = boss()
    parts = part(0, 1 if with_part else -1, -1, 0) + part(-1, -1, 0, 1)
    return wad([("SFXX", effects, 4), ("DAMG", damage, 12), ("MOVE", moves, n), ("PTRN", patterns, 4), ("NODE", nodes, 2),
                ("DESC", pack("<16s16shhhhII", b"dragon", b"DRAGON", 4, -1, 0, 0, 0, 0), 1), ("TYPE", parts, 2),
                ("ADDA", pack("<hhIII8s8s4f", 0, 1, 0, 0, 0, b"GMETER", text(NAMES[1], 8), 0, 1, 0, 0), 1)])


def hero_wad():
    values = [0.0] + [100, 900] * 4 + [5, 1.5, 4.4, 2.5, 1] + [1.0] * 73
    data = pack("<hhII", 4, 4, 0, 0).ljust(0x24, b"\0") + pack("<%df" % len(values), *values)
    effects = (pack("<4i", 0, -1, -1, -1) + b"HEROFX").ljust(0x50, b"\0") * 4      # no row leads to another; the name is looked up as a hero joins
    damage = b"".join(pack("<hhI16f8h", 4, 0, 33, 3, 5, 0, .25, 0, 1, 1, 1, 0, 0, 0, 2, 30, 10, 20, 1, i, -1, -1, -1, 6, 20, 0, 0) for i in range(4))
    return wad([("PDAT", data, 1), ("SFXX", effects, 4), ("DAMG", damage, 4)])


def texts(name):
    n, lists = 600, 100
    known = ("WelcomeMessage DemoWelcome DemoLevel GarmMessage NeedGargItems DemoClosed NeedCrystals UnlockSection UnlockLevel NewRunes Rune13No "
             "All12RunesNo All12RunesYes Rune13Yes NewShards MoreShards AllShards AllCoins").split()
    known += ["SCROLLS%s%d" % (a, b) for a in "ABCDEFGHIJKLST" for b in range(1, 6)] + ["SCROLLS" + a for a in "ABCDEFGHIJKLST"]
    lines, defs = [b"Text %d\0" % i for i in range(n)], [(known[i] if i < len(known) else "D%d" % i).encode() + b"\0" for i in range(n)]

    def offsets(parts):
        at = [0]
        for p in parts:
            at.append(at[-1] + len(p))
        return at[:-1]
    count = 4 if name.startswith("e") else 1        # english.rom, hints_e.rom, scroll_e.rom
    strings = b"".join(pack("<iiiff", count, min(i, n - 4), 0, 1.0, 1.0) for i in range(n))
    return wad([("FONT", b"FONT32".ljust(20, b"\0"), 1), ("TEXT", b"".join(lines), sum(map(len, lines))), ("TOFF", pack("<%di" % n, *offsets(lines)), n),
                ("STRS", strings, n), ("LOFF", pack("<%di" % n, *range(n)), n),
                ("LIST", b"".join(pack("<ii", count, i * 4) for i in range(lists)), lists), ("DEFS", b"".join(defs), sum(map(len, defs))),
                ("SDEF", pack("<%di" % n, *offsets(defs)), n), ("LDEF", pack("<%di" % lists, *offsets(defs)[:lists]), lists)])


def picture(width, height, frames):
    """a big-endian .tpl with a palette"""
    head = 12 + 8 * frames
    pixels = (head + 36 * frames + 12 + 31) & ~31
    colours = pixels + width * height * frames * 2
    b = pack(">3I", 0x20AF30, frames, 12) + b"".join(pack(">2I", head + 36 * i, head + 36 * frames) for i in range(frames))
    b += b"".join(pack(">hhII4If4B", height, width, 5, pixels + width * height * i * 2, 0, 0, 1, 1, 0.0, 0, 0, 0, 0) for i in range(frames))
    b += pack(">hhII", 256, 0, 2, colours)
    return b.ljust(pixels, b"\0") + bytes(x * 7 & 255 for x in range(width * height * frames * 2)) + pack(">256H", *[0x8000 | x * 9 for x in range(256)])


def sound_modes():
    """the sound table without a single sound part; the game also asks for banks by number, up to 0x58"""
    size, banks, sounds = 16 + 4 + 32 * 0x124, 128, 512
    modes = b"".join(text(n, 16).ljust(size, b"\0") for n in ("NONE", "ALL", "ATTRACT", "GAME"))
    table = b"".join((text("BANK%d" % i, 16) + text("BANK%d" % i, 16)).ljust(0x2C, b"\0") for i in range(banks))
    end = 0x18 + len(modes)
    return pack("<6i", 4, banks, sounds, 0x18, end, end + len(table)) + modes + table + b"".join(text("SOUND%d" % i, 16).ljust(0x1C, b"\0") for i in range(sounds))


def shop():
    return wad([("ITEM", b"".join(text(NAMES[i], 32) + text("Item %d" % i, 32) + pack("<fiii", 1, i % 8 + 1, 10, 1) for i in range(24)), 24)])


FONT = pack("<III", 0, 16, 12) + b"".join(pack("<4I", 33 + i, 8, i % 16 * 8, i // 16 * 16) for i in range(94)) + b"\0" * 16


def make(root, path, boss_part=True):
    folder, name = path.rsplit("/", 1)

    def put(data, to=path):
        to = os.path.join(root, to.lstrip("/"))
        os.makedirs(os.path.dirname(to), exist_ok=True)
        with open(to, "wb") as f:
            f.write(data)
        return True

    if name in ("objects.ngc", "textures.ngc"):
        objects, pixels = model(NAMES[:HERO_MODEL_NAMES] if "/players/" in folder else NAMES, folder.rsplit("/", 1)[1])
        put(objects, folder + "/objects.ngc")
        put(pixels, folder + "/textures.ngc")
        put(anim_for(folder), folder + "/anim.ps2")
        return put(level(), folder + "/worlds.ps2") if "/levels/" in folder else True
    if name == "anim.ps2":
        return put(anim_for(folder))
    if name == "worlds.ps2":
        return put(level())
    if folder.endswith("/wdata"):
        table = next(source("game/gauntworld.c")).split("worlddatas[14]")[1][:1500]
        for i, (world, letter) in enumerate(re.findall(r'"([a-z]+)(?:\\0)+([A-Z])"', table)):
            put(world_wad((1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 12, 0)[i], world, letter), folder + "/%s.wad" % world)
        return os.path.exists(os.path.join(root, path.lstrip("/")))
    if folder.endswith("/critter"):
        return put(boss_wad(boss_part)) if name == "dragon.wad" else False
    if folder.endswith("/pdata"):
        return put(hero_wad())
    if folder.endswith("/text"):
        return put(texts(name))
    if folder.endswith("/carddemo"):
        return put(picture(96, 32, 1), folder + "/banner.tpl") and put(picture(32, 32, 8), folder + "/icon.tpl")
    if name.endswith(".fnt"):
        return put(FONT)
    known = {"audatps2.rom": sound_modes, "shop.wad": shop, "opening.bnr": lambda: b"BNR1".ljust(0x1960, b"\0"), "check.txt": lambda: b"check"}
    return put(known[name]()) if name in known else False


def static_model():
    """the text of static_model.inc, which a build otherwise takes from main.dol"""
    objects, pixels = model(NAMES, "static")
    return ",".join(map(str, objects + pixels)) + ","


def main_dol():
    """a main.dol that holds only the made-up static model, at its real address (config/GUNE5D/symbols.txt)"""
    objects, pixels = model(NAMES, "static")
    head, body = bytearray(0x100), b""
    with open(os.path.join(ROOT, "config", "GUNE5D", "symbols.txt")) as f:
        symbols = f.read()
    for i, (name, data) in enumerate((("gStaticModelData", bytes(objects + pixels)), ("gStaticAnimData", b""), ("gDefaultFontData", b"")), 7):
        m = re.search(r"^%s = \.\w+:0x([0-9A-Fa-f]+); // .*size:0x([0-9A-Fa-f]+)" % name, symbols, re.M)
        address, size = int(m.group(1), 16), int(m.group(2), 16)
        for at, value in ((0, 0x100 + len(body)), (0x48, address), (0x90, size)):
            struct.pack_into(">I", head, at + i * 4, value)
        body += data[:size].ljust(size, b"\0")
    return bytes(head) + body


HEROES = "arc dwf fal hye jac jes kni med min ogr sor sum tig uni val war wiz".split()
LEVELS = "A2 A4 A5 B3 B6 C1 C2 D1 E1 F1 G1 H1 I1 J1 L1 T1".split()


def disc(files, dol, out):
    """a disc image of a folder of made-up files, for the setup; the program takes it with GDL_TEST_DISC set"""
    entries, names, data = [], b"", []
    dol_at, table_at = 0x2440, (0x2440 + len(dol) + 0xFF) & ~0xFF

    def add(folder, parent):
        nonlocal names
        for name in sorted(os.listdir(folder)):
            path, at, i = os.path.join(folder, name), len(names), len(entries) + 1
            names += name.encode() + b"\0"
            if os.path.isdir(path):
                entries.append([1 << 24 | at, parent, 0])
                add(path, i)
                entries[i - 1][2] = len(entries) + 1
            else:
                entries.append([at, len(data), os.path.getsize(path)])
                data.append(path)
    add(files, 0)
    size = 12 * (len(entries) + 1) + len(names)
    at = (table_at + size + 0x7FFF) & ~0x7FFF
    for e in entries:
        if not e[0] >> 24:
            e[1], at = at, at + ((e[2] + 31) & ~31)
    table = struct.pack(">3I", 1 << 24, 0, len(entries) + 1) + b"".join(struct.pack(">3I", *e) for e in entries) + names
    boot = bytearray(0x440)
    boot[:8] = b"GUNE5D\0\1"
    boot[0x1C:0x20] = bytes.fromhex("C2339F3D")
    boot[0x420:0x430] = struct.pack(">4I", dol_at, table_at, size, size)
    with open(out, "wb") as f:
        for where, what in [(0, bytes(boot)), (dol_at, dol), (table_at, table)]:
            f.seek(where)
            f.write(what)
        for (_, where, _), path in zip([e for e in entries if not e[0] >> 24], data):
            f.seek(where)
            with open(path, "rb") as g:
                f.write(g.read())
        f.truncate(max(at, 0x8000))


def everything(root):
    """the files a run usually asks for (check.py makes the others when the game misses them)"""
    folders = ["INVENTORY", "group1", "powerups", "select", "sony", "static", "title", "weapons"]
    folders += ["items/" + w for w in WORLDS] + ["items/levelA", "items/levelB", "items/levelB6", "items/levelcastle"]
    folders += ["monsters/" + m for m in "death demaux dragon gru kniaux rat sco tro".split()]
    folders += ["players/sor/sfx" + c for c in ("blu", "gre", "red", "yel")] + ["players/sor/%s00" % c for c in ("blu", "gre", "red", "yel")]
    folders += ["levels/level" + x for x in LEVELS] + ["maps/level" + x for x in LEVELS]
    files = [f + "/objects.ngc" for f in folders] + ["items/anim.ps2"] + ["players/%s/anim/anim.ps2" % h for h in HEROES]
    files += ["pdata/%s.wad" % h for h in HEROES] + ["wdata/battle.wad", "critter/dragon.wad", "shpdata/shop.wad", "audio/audatps2.rom"]
    files += ["text/%s.rom" % t for t in ("english", "hints_e", "scroll_e")]
    files += ["fonts/%s.fnt" % f for f in "8Hifonts arrows bars font32 font8x8 initials kanji10a kanji10b kanji20a namefont scoratt scoratt8 score shopatt9".split()]
    for path in ["/check.txt", "/opening.bnr", "/carddemo/banner.tpl"] + ["/gauntlet/" + f for f in files]:
        make(root, path)
