"""Draws the launcher's icon, gauntlet.ico: a sword through a gold ring on a dark stone shield, with a green glow
(our own drawing).
usage: python make_icon.py [preview.png]     needs Pillow"""
import io, math, os, struct, sys
from PIL import Image, ImageDraw, ImageFilter

Q = 1024                                     # drawn big, then scaled down
GOLD, LIGHT, DARK, EDGE = (214, 172, 82), (255, 226, 150), (140, 100, 36), (40, 26, 8)
STONE, STONE2 = (58, 54, 66), (30, 28, 36)
GREEN = (124, 196, 67)

def draw(small):
    im = Image.new('RGBA', (Q, Q), (0, 0, 0, 0)); d = ImageDraw.Draw(im); c = Q / 2
    # the stone disc
    d.ellipse([20, 20, Q - 20, Q - 20], fill=EDGE)
    d.ellipse([44, 44, Q - 44, Q - 44], fill=STONE2)
    d.ellipse([70, 60, Q - 90, Q - 100], fill=STONE)
    d.ellipse([90, 90, Q - 90, Q - 90], fill=STONE2 if small else (44, 41, 51))
    # green glow behind the sword
    glow = Image.new('RGBA', (Q, Q), (0, 0, 0, 0)); g = ImageDraw.Draw(glow)
    g.ellipse([c - 260, c - 260, c + 260, c + 260], fill=GREEN + (150,))
    im.alpha_composite(glow.filter(ImageFilter.GaussianBlur(90)))
    d = ImageDraw.Draw(im)
    # the ring
    t = 70 if small else 48
    d.ellipse([c - 250, c - 250, c + 250, c + 250], outline=EDGE, width=t + 24)
    d.ellipse([c - 238, c - 238, c + 238, c + 238], outline=GOLD, width=t)
    if not small: d.arc([c - 238, c - 238, c + 238, c + 238], 200, 300, fill=LIGHT, width=18)
    # the sword, point down
    w = 64 if small else 46
    d.polygon([(c - w, 150), (c + w, 150), (c + w, 690), (c, 860), (c - w, 690)], fill=EDGE)
    d.polygon([(c - w + 16, 166), (c, 166), (c, 836), (c - w + 16, 684)], fill=(236, 236, 230))
    d.polygon([(c, 166), (c + w - 16, 166), (c + w - 16, 684), (c, 836)], fill=(170, 170, 176))
    d.rounded_rectangle([c - 220, 250, c + 220, 320], 28, fill=EDGE)          # cross-guard
    d.rounded_rectangle([c - 204, 262, c + 204, 308], 20, fill=GOLD)
    d.rectangle([c - 34, 60, c + 34, 250], fill=EDGE); d.rectangle([c - 20, 74, c + 20, 250], fill=(92, 58, 30))   # grip
    d.ellipse([c - 62, 10, c + 62, 134], fill=EDGE); d.ellipse([c - 46, 26, c + 46, 118], fill=GOLD)                # pommel
    return im

big, little = draw(False), draw(True)
pics = [(n, (little if n <= 32 else big).resize((n, n), Image.LANCZOS)) for n in (16, 20, 24, 32, 40, 48, 64, 128, 256)]
blobs = []
for n, p in pics:
    if n == 256: f = io.BytesIO(); p.save(f, 'PNG', optimize=True); blobs.append(f.getvalue()); continue
    px = p.convert('RGBA').transpose(Image.FLIP_TOP_BOTTOM); r, g, b, a = px.split()        # a plain 32-bit bitmap: every Windows tool reads it
    row = ((n + 31) // 32) * 4
    blobs.append(struct.pack('<IiiHHIIiiII', 40, n, 2 * n, 1, 32, 0, 0, 0, 0, 0, 0) + Image.merge('RGBA', (b, g, r, a)).tobytes() + bytes(row * n))
out = struct.pack('<HHH', 0, 1, len(pics)); at = 6 + 16 * len(pics)
for (n, _), x in zip(pics, blobs): out += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(x), at); at += len(x)
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gauntlet.ico'), 'wb').write(out + b''.join(blobs))
if len(sys.argv) > 1:
    sheet = Image.new('RGB', (760, 560), (32, 32, 32)); ImageDraw.Draw(sheet).rectangle([0, 280, 760, 560], fill=(240, 240, 240))
    for y in (12, 292):
        x = 10
        for n, p in reversed(pics): sheet.paste(p, (x, y), p); x += n + 12
    sheet.save(sys.argv[1])
