# Draws port/assets/prompts.png: button prompt pictures for each controller family, the key cap and mouse pictures
# for keyboard and mouse, and the menu pointer, drawn in the style of the game's own BUTTON_* pictures (bevelled round face, gloss from the top
# left, thin black outline, engraved symbol). Atlas 1024x384, 128x128 cells in this order (port/host/prompts.c):
# Xbox A B X Y, PlayStation A B X Y, Nintendo A B X Y (by position), key cap, mouse L R M 4 5; pointer 32x32 at (896,256).
# Key labels are drawn by the game at run time. usage: python gen_prompt_art.py <out.png>  (needs Pillow)
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops
import sys
S = 256; N = 128
BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

def lerp(a, b, t): return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(len(a)))

def button(face, rim, symbol_fn, pill=False):
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    box = (14, 40, S - 14, S - 40) if pill else (14, 14, S - 14, S - 14)
    d.ellipse(box, fill=(0, 0, 0, 255))                     # outline
    inner = (box[0] + 10, box[1] + 10, box[2] - 10, box[3] - 10)
    d.ellipse(inner, fill=rim + (255,))                       # rim
    face_box = (inner[0] + 14, inner[1] + 14, inner[2] - 14, inner[3] - 14)
    # face with a vertical gradient (light from the top left)
    g = Image.new("RGBA", (S, S))
    gd = ImageDraw.Draw(g)
    for y in range(S):
        t = y / S
        gd.line([(0, y), (S, y)], fill=lerp(tuple(min(255, c + 40) for c in face), tuple(max(0, c - 25) for c in face), t) + (255,))
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).ellipse(face_box, fill=255)
    im.paste(g, (0, 0), m)
    # gloss
    gl = Image.new("L", (S, S), 0)
    gld = ImageDraw.Draw(gl)
    gld.ellipse((face_box[0] + 12, face_box[1] + 6, face_box[2] - 40, face_box[1] + (face_box[3] - face_box[1]) * 0.55), fill=90)
    gl = gl.filter(ImageFilter.GaussianBlur(10))
    gl = ImageChops.multiply(gl, m)
    im = Image.composite(Image.new("RGBA", (S, S), (255, 255, 255, 255)), im, gl)
    symbol_fn(im, face_box)
    return im.resize((N, N), Image.LANCZOS)

def engraved(im, mask, col, hi=(255, 255, 255, 110)):
    # pale edge at the lower right, then the symbol
    off = ImageChops.offset(mask, 5, 5)
    im.paste(Image.new("RGBA", im.size, hi), (0, 0), off)
    im.paste(Image.new("RGBA", im.size, col), (0, 0), mask)

def letter(ch, col=(10, 10, 10, 255), size=130, hi=(255, 255, 255, 110)):
    def f(im, fb):
        m = Image.new("L", im.size, 0)
        d = ImageDraw.Draw(m)
        font = ImageFont.truetype(BOLD, size)
        cx, cy = (fb[0] + fb[2]) / 2, (fb[1] + fb[3]) / 2
        d.text((cx, cy + 4), ch, font=font, fill=255, anchor="mm")
        engraved(im, m, col, hi)
    return f

def shape(kind, col):
    def f(im, fb):
        m = Image.new("L", im.size, 0)
        d = ImageDraw.Draw(m)
        cx, cy = (fb[0] + fb[2]) / 2, (fb[1] + fb[3]) / 2
        r = (fb[2] - fb[0]) * 0.27
        w = 16
        if kind == "cross":
            d.line((cx - r, cy - r, cx + r, cy + r), fill=255, width=w)
            d.line((cx - r, cy + r, cx + r, cy - r), fill=255, width=w)
        elif kind == "circle":
            d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=255, width=w)
        elif kind == "square":
            d.rectangle((cx - r * 0.85, cy - r * 0.85, cx + r * 0.85, cy + r * 0.85), outline=255, width=w)
        elif kind == "triangle":
            p = [(cx, cy - r * 1.05), (cx + r, cy + r * 0.75), (cx - r, cy + r * 0.75)]
            d.line(p + [p[0], p[1]], fill=255, width=w, joint="curve")
        engraved(im, m, col, (0, 0, 0, 120))
    return f

def keycap():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((10, 18, S - 10, S - 10), 46, fill=(0, 0, 0, 255))
    d.rounded_rectangle((20, 28, S - 20, S - 20), 38, fill=(70, 70, 78, 255))      # side
    top = Image.new("RGBA", (S, S))
    td = ImageDraw.Draw(top)
    for y in range(S):
        td.line([(0, y), (S, y)], fill=lerp((200, 198, 190), (150, 148, 140), y / S) + (255,))
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).rounded_rectangle((34, 34, S - 34, S - 48), 30, fill=255)
    im.paste(top, (0, 0), m)
    return im

def key_mask(label):
    m = Image.new("L", (S, S), 0)
    d = ImageDraw.Draw(m)
    size = 120 if len(label) == 1 else 76 if len(label) <= 3 else 56 if len(label) <= 4 else 46
    font = ImageFont.truetype(BOLD, size)
    d.text((S / 2, S / 2 - 6), label, font=font, fill=255, anchor="mm")
    return m.resize((N, N), Image.LANCZOS)

def mouse(btn):
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    body = (60, 16, S - 60, S - 12)
    d.rounded_rectangle(body, 66, fill=(0, 0, 0, 255))
    d.rounded_rectangle((body[0] + 10, body[1] + 10, body[2] - 10, body[3] - 10), 58, fill=(185, 183, 175, 255))
    cx = S / 2
    d.line((cx, body[1] + 10, cx, 118), fill=(0, 0, 0, 255), width=8)
    d.line((body[0] + 10, 118, body[2] - 10, 118), fill=(0, 0, 0, 255), width=8)
    hl = (200, 40, 30, 255)
    if btn == "L": d.rounded_rectangle((body[0] + 14, body[1] + 14, cx - 6, 112), 40, fill=hl)
    if btn == "R": d.rounded_rectangle((cx + 6, body[1] + 14, body[2] - 14, 112), 40, fill=hl)
    if btn == "M": d.rounded_rectangle((cx - 14, 50, cx + 14, 100), 12, fill=hl, outline=(0, 0, 0, 255), width=5)
    if btn in ("4", "5"):
        y = 150 if btn == "4" else 196
        d.rounded_rectangle((body[0] - 4, y - 20, body[0] + 22, y + 20), 10, fill=hl, outline=(0, 0, 0, 255), width=5)
    return im.resize((N, N), Image.LANCZOS)

def pointer():
    # a gold arrow with a dark outline, 32x32, hot spot at the tip (1,1)
    s = 128
    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    p = [(4, 4), (4, 100), (30, 76), (48, 118), (66, 110), (48, 70), (84, 70)]
    d.polygon(p, fill=(0, 0, 0, 255))
    q = [(14, 22), (14, 78), (32, 60), (52, 104), (56, 102), (38, 60), (62, 60)]
    g = Image.new("RGBA", (s, s))
    gd = ImageDraw.Draw(g)
    for y in range(s):
        gd.line([(0, y), (s, y)], fill=lerp((255, 226, 120), (176, 104, 20), y / s) + (255,))
    m = Image.new("L", (s, s), 0)
    ImageDraw.Draw(m).polygon(q, fill=255)
    im.paste(g, (0, 0), m)
    return im.resize((32, 32), Image.LANCZOS)

GREEN, RED, GREY = (40, 120, 60), (150, 30, 24), (115, 115, 132)
icons = {}
# by the GameCube input: A (bottom), B (right), X (left), Y (top)
icons["XBOX_A"] = button((40, 150, 60), (20, 90, 35), letter("A"))
icons["XBOX_B"] = button((190, 40, 35), (110, 15, 12), letter("B"))
icons["XBOX_X"] = button((40, 90, 190), (18, 45, 110), letter("X"))
icons["XBOX_Y"] = button((215, 170, 30), (130, 95, 10), letter("Y"))
dark, darkrim = (62, 62, 70), (30, 30, 36)
icons["PS_A"] = button(dark, darkrim, shape("cross", (130, 170, 235, 255)))
icons["PS_B"] = button(dark, darkrim, shape("circle", (235, 100, 110, 255)))
icons["PS_X"] = button(dark, darkrim, shape("square", (225, 140, 205, 255)))
icons["PS_Y"] = button(dark, darkrim, shape("triangle", (70, 205, 165, 255)))
nin = lambda ch: button(dark, darkrim, letter(ch, (235, 235, 235, 255), hi=(0, 0, 0, 120)))
icons["NIN_A"] = nin("B"); icons["NIN_B"] = nin("A"); icons["NIN_X"] = nin("Y"); icons["NIN_Y"] = nin("X")
icons["KEYCAP"] = keycap().resize((N, N), Image.LANCZOS)
for b in ("L", "R", "M", "4", "5"):
    icons["MOUSE_" + b] = mouse(b)
labels = [chr(c) for c in range(65, 91)] + [str(i) for i in range(10)] + ["ENTER", "ESC", "SPACE", "TAB", "SHIFT", "CTRL", "ALT", "BKSP", "?"]
vks = [c for c in range(65, 91)] + [48 + i for i in range(10)] + [13, 27, 32, 9, 16, 17, 18, 8, 0]


if __name__ == "__main__":
    atlas = Image.new("RGBA", (N * 8, N * 3), (0, 0, 0, 0))
    for i, k in enumerate(icons):
        atlas.paste(icons[k], ((i % 8) * N, (i // 8) * N))
    atlas.paste(pointer(), (7 * N, 2 * N))
    a = atlas.convert("RGBa").filter(ImageFilter.GaussianBlur(N / 128.0))  # a touch softer, like the game's own art
    atlas = a.convert("RGBA")
    atlas.save(sys.argv[1], optimize=True)
