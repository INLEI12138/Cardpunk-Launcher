"""Cardpunk Launcher cover, 1200x675 (needs screenshots from the native simulator in S). Pixel title drawn from the firmware's own 5x7 glyphs."""
import random
from PIL import Image, ImageDraw, ImageFont, ImageFilter

random.seed(7)
W, H = 1200, 675
RED, DRED, YEL, LYEL, BLUE = (224, 20, 41), (88, 0, 0), (255, 214, 0), (255, 236, 82), (82, 190, 255)
S = "/home/claude/shots/cv/"
MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
MONOB = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"

G = {"C": [".####", "##...", "#....", "#....", "#....", "##...", ".####"],
     "A": [".####", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
     "R": ["####.", "#...#", "#...#", "####.", "#..#.", "#...#", "#...#"],
     "D": ["####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."],
     "P": ["####.", "#...#", "#...#", "####.", "#....", "#....", "#...."],
     "U": ["#...#", "#...#", "#...#", "#...#", "#...#", "#...#", "####."],
     "N": ["#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"],
     "K": ["#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"],
     "L": ["#....", "#....", "#....", "#....", "#....", "#....", "#####"],
     "H": ["#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
     "E": ["#####", "#....", "#....", "####.", "#....", "#....", "#####"]}


def word(d, s, x, y, sc, gap, sl, col, row_dx=None):
    for i, ch in enumerate(s):
        for r, line in enumerate(G[ch]):
            dx = (row_dx or {}).get(r, 0)
            for k, c in enumerate(line):
                if c == "#":
                    px = x + i * (5 * sc + gap) + k * sc + round((6 - r) * sl) + dx
                    d.rectangle([px, y + r * sc, px + sc - 1, y + r * sc + sc - 1], fill=col)


img = Image.new("RGB", (W, H), (6, 6, 9))
d = ImageDraw.Draw(img)

# scanlines and a soft red glow behind the title
for y in range(0, H, 4):
    d.line([(0, y), (W, y)], fill=(22, 3, 6))
glow = Image.new("RGB", (W, H), (0, 0, 0))
gd = ImageDraw.Draw(glow)
gd.ellipse([-120, 40, 700, 420], fill=(70, 6, 12))
gd.ellipse([620, 60, 1260, 560], fill=(8, 30, 52))
glow = glow.resize((W // 4, H // 4)).filter(ImageFilter.GaussianBlur(18)).resize((W, H))
img = Image.blend(img, Image.composite(glow, img, glow.convert("L").point(lambda v: 255 if v else 0)), 0.55)
d = ImageDraw.Draw(img)
for y in range(0, H, 4):
    d.line([(0, y), (W, y)], fill=(22, 3, 6))

# glitch bars on the edges
for _ in range(16):
    w = random.randint(30, 220)
    x = 0 if random.random() < .5 else W - w
    y = random.randint(20, H - 30)
    if x == 0:
        w = min(w, 44)  # keep the left bars clear of the text column
    d.rectangle([x, y, x + w, y + random.randint(2, 7)], fill=RED if random.random() < .35 else DRED)

# frame with chamfered corners
d.line([(18, 10), (W - 19, 10)], fill=RED, width=3)
d.line([(18, H - 11), (W - 19, H - 11)], fill=RED, width=3)
d.line([(10, 18), (10, H - 19)], fill=RED, width=3)
d.line([(W - 11, 18), (W - 11, H - 19)], fill=RED, width=3)
for a, b in [((10, 18), (18, 10)), ((W - 19, 10), (W - 11, 18)), ((10, H - 19), (18, H - 11)), ((W - 11, H - 19), (W - 19, H - 11))]:
    d.line([a, b], fill=RED, width=3)

# title: red ghost, yellow face, two torn rows
TX, TY, SC = 54, 118, 11
tear = {4: 9}
word(d, "CARDPUNK", TX - 5, TY + 4, SC, 12, 4, (150, 10, 26), tear)
word(d, "CARDPUNK", TX, TY, SC, 12, 4, YEL, tear)
d.rectangle([TX, TY + 7 * SC + 14, TX + 560, TY + 7 * SC + 19], fill=RED)
d.rectangle([TX + 430, TY + 7 * SC + 26, TX + 560, TY + 7 * SC + 28], fill=RED)
word(d, "LAUNCHER", TX, TY + 7 * SC + 38, 5, 6, 0, LYEL)

f_tag = ImageFont.truetype(MONOB, 25)
f_txt = ImageFont.truetype(MONO, 21)
f_chip = ImageFont.truetype(MONOB, 17)
f_small = ImageFont.truetype(MONO, 16)
ty = TY + 7 * SC + 98
d.text((TX, ty), "for M5Stack Cardputer / Cardputer ADV", font=f_tag, fill=(240, 240, 240))
lines = ["Glitch boot animation", "Icon carousel menu + APPS page", "Wi-Fi scan & auto-join at boot", "5 text x 5 background colours"]
for i, t in enumerate(lines):
    y = ty + 48 + i * 34
    d.rectangle([TX, y + 7, TX + 9, y + 16], fill=BLUE)
    d.text((TX + 22, y), t, font=f_txt, fill=(215, 215, 220))

# device: main screen + three thumbnails
def screen(name, scale):
    return Image.open(S + "raw_" + name + ".png").convert("RGB").resize((240 * scale, 135 * scale), Image.NEAREST)

DX, DY = 652, 100
bez = Image.new("RGB", (480 + 36, 270 + 36), (34, 34, 38))
bd = ImageDraw.Draw(bez)
bd.rounded_rectangle([0, 0, bez.width - 1, bez.height - 1], 18, fill=(36, 36, 40), outline=(70, 70, 78), width=2)
shadow = Image.new("L", (bez.width + 40, bez.height + 40), 0)
ImageDraw.Draw(shadow).rounded_rectangle([20, 20, bez.width + 19, bez.height + 19], 18, fill=150)
shadow = shadow.filter(ImageFilter.GaussianBlur(12))
img.paste((0, 0, 0), (DX - 10, DY - 6), shadow)
mask = Image.new("L", bez.size, 0)
ImageDraw.Draw(mask).rounded_rectangle([0, 0, bez.width - 1, bez.height - 1], 18, fill=255)
img.paste(bez, (DX, DY), mask)
img.paste(screen("wifimenu", 2), (DX + 18, DY + 18))

ty2 = DY + bez.height + 26
thumbs = ["appsmenu", "apps", "scan"]
tw, th = 160, 90
gap = (bez.width - 3 * tw) // 2
for i, n in enumerate(thumbs):
    x = DX + i * (tw + gap)
    d = ImageDraw.Draw(img)
    d.rectangle([x - 3, ty2 - 3, x + tw + 2, ty2 + th + 2], fill=(36, 36, 40), outline=(70, 70, 78))
    img.paste(Image.open(S + "raw_" + n + ".png").convert("RGB").resize((tw, th), Image.LANCZOS), (x, ty2))

# chips and footer
d = ImageDraw.Draw(img)
cx, cy = TX, ty + 48 + 4 * 34 + 30
for t in ["BOOT FX", "APPS", "WI-FI", "THEMES", "+ ORIGINAL"]:
    w = d.textlength(t, font=f_chip) + 26
    d.rectangle([cx, cy, cx + w, cy + 32], outline=BLUE, width=2)
    d.text((cx + 13, cy + 6), t, font=f_chip, fill=BLUE)
    cx += w + 12
d.text((TX, H - 52), "Based on Launcher by bmorcelli  ·  MIT  ·  github.com/INLEI12138/Cardpunk-Launcher",
       font=f_small, fill=(150, 150, 160))
img.save("/home/claude/cardpunk-launcher/assets/cardpunk/cover.png")
print("ok")
