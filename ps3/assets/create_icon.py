#!/usr/bin/env python3
from PIL import Image, ImageDraw, ImageFont
import os, sys

out = sys.argv[1] if len(sys.argv) > 1 else "ps3/build/ICON0.PNG"
W, H = 320, 176
im = Image.new("RGB", (W, H))
p = im.load()
for y in range(H):
    t = y / max(1, H-1)
    for x in range(W):
        p[x,y] = (int(5+7*t), int(25+27*t), int(43+35*t))
d = ImageDraw.Draw(im)
d.rounded_rectangle((5,5,W-6,H-6), radius=18, outline=(52,183,225), width=3)
d.rounded_rectangle((16,16,160,H-17), radius=13, fill=(8,42,64), outline=(39,145,184), width=2)
d.ellipse((47,28,129,110), fill=(226,244,250), outline=(111,211,239), width=3)
d.polygon([(68,31),(78,17),(87,29),(99,17),(108,32)], fill=(245,196,75))
d.rounded_rectangle((55,54,121,88), radius=12, fill=(8,27,45), outline=(53,174,220), width=2)
d.ellipse((68,65,82,78), fill=(72,205,255))
d.ellipse((94,65,108,78), fill=(72,205,255))
d.arc((64,83,112,108), start=15, end=165, fill=(53,177,219), width=3)
d.rounded_rectangle((69,115,107,123), radius=4, fill=(58,179,220))
try:
    font_big = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 24)
    font_small = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 13)
except OSError:
    font_big = ImageFont.load_default()
    font_small = ImageFont.load_default()
d.text((177,47), "CELESTIE", font=font_big, fill=(239,249,255))
d.text((178,78), "MAN MOD", font=font_big, fill=(83,207,244))
d.line((178,112,296,112), fill=(53,151,190), width=2)
d.text((179,122), "PLAYSTATION 3", font=font_small, fill=(173,207,222))
os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
im.save(out, "PNG", optimize=True)
