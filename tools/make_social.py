# SPDX-License-Identifier: MIT
"""GitHub の Social preview（1280x640）を docs/media の画面写真から作る。macOS のヒラギノ角ゴシックを使う。

使い方: python3 tools/make_social.py docs/media docs/media/social_preview.png"""
import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
M = sys.argv[1]; out = sys.argv[2]
W, H = 1280, 640
crop = (64, 28, 576, 452)
title = Image.open(f"{M}/title_ja.png").convert("RGB").crop(crop)
shot = Image.open(f"{M}/mail_en.png").convert("RGB").crop(crop)
bg = title.resize((W, int(424 * W / 512)), Image.LANCZOS).crop((0, 0, W, H)).filter(ImageFilter.GaussianBlur(24))
bg = Image.eval(bg, lambda v: v * 0.18)
im = bg.copy()
L = title.resize((768, 636), Image.NEAREST)
im.paste(L, (0, 2))
d = ImageDraw.Draw(im)
d.line([(768, 0), (768, H)], fill=(40, 44, 70), width=2)
F = lambda w, s: ImageFont.truetype(f"/System/Library/Fonts/ヒラギノ角ゴシック W{w}.ttc", s)
cx = 768 + 256
def c(y, text, font, fill):
    w = d.textlength(text, font=font); d.text((cx - w / 2, y), text, font=font, fill=fill)
c(34, "MSX turboR", F(8, 52), (255, 206, 92))
c(110, "Network armchair-detective mystery", F(6, 24), (240, 240, 245))
c(146, "ネットワーク安楽椅子探偵ミステリー", F(5, 20), (200, 200, 212))
c(178, "12 nights · 8 endings · English / 日本語", F(4, 18), (170, 172, 190))
c(210, "Free download on GitHub", F(4, 20), (140, 170, 255))
sw = 430; sh = int(424 * sw / 512)
S2 = shot.resize((sw, sh), Image.LANCZOS)
x, y = cx - sw // 2, 250
d.rectangle([x - 3, y - 3, x + sw + 2, y + sh + 2], outline=(255, 206, 92), width=3)
im.paste(S2, (x, y))
im.save(out, optimize=True)
print(im.size, y + sh)
