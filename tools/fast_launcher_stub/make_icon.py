# The project's own icon (no game art): a dark rounded square, pink speed stripes, "FUSION" set in Bahnschrift.
# usage: python make_icon.py <out folder>  ->  icon_1024.png, icon.png (256), icon.ico
import sys, os
from PIL import Image, ImageDraw, ImageFont

out = sys.argv[1]
N = 1024
img = Image.new("RGBA", (N, N), (0, 0, 0, 0))
mask = Image.new("L", (N, N), 0)
ImageDraw.Draw(mask).rounded_rectangle((0, 0, N - 1, N - 1), radius=190, fill=255)
bg = Image.new("RGBA", (N, N), (14, 16, 22, 255))
d = ImageDraw.Draw(bg)
PINK = (255, 20, 120, 255)
# slanted stripes, bottom left to top right
for i, (x, w, a) in enumerate([(-120, 150, 255), (110, 90, 170), (260, 50, 110)]):
    d.polygon([(x, N), (x + w, N), (x + w + 620, 0), (x + 620, 0)], fill=(255, 20, 120, a))
# the band the letters sit in
d.polygon([(70, 640), (954, 640), (1014, 400), (130, 400)], fill=(14, 16, 22, 255))
d.polygon([(90, 624), (940, 624), (992, 416), (142, 416)], fill=PINK)
try:
    font = ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 180)
except OSError:
    font = ImageFont.load_default()
txt = "FUSION"
box = d.textbbox((0, 0), txt, font=font)
d.text(((N - (box[2] - box[0])) / 2 - box[0] + 14, 520 - (box[3] - box[1]) / 2 - box[1]), txt, font=font, fill=(255, 255, 255, 255))
img.paste(bg, (0, 0), mask)
os.makedirs(out, exist_ok=True)
img.save(os.path.join(out, "icon_1024.png"))
img.resize((256, 256), Image.LANCZOS).save(os.path.join(out, "icon.png"))
img.save(os.path.join(out, "icon.ico"), sizes=[(256, 256), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)])
