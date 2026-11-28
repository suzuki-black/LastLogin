# SPDX-License-Identifier: MIT
# 1998 年の個人ページによくあった部品: 虹色の区切り線、工事中の看板（動く）、NEW!（点滅）、メールの封筒。
# 全部ここで図形から描く（素材集やネットの絵は使わない）。


def rainbow_line(Image, ImageDraw, ImageFont, bg):
    im = Image.new("RGB", (384, 16), bg)
    d = ImageDraw.Draw(im)
    colors = [(255, 36, 36), (255, 146, 0), (219, 219, 36), (36, 219, 73), (36, 182, 219), (36, 73, 255), (146, 36, 219)]
    seg = 384 // len(colors)
    for i, c in enumerate(colors):
        d.rectangle([i * seg, 6, (i + 1) * seg - 1, 9], fill=c)
    return im


def dot_line(Image, ImageDraw, ImageFont, bg):
    im = Image.new("RGB", (384, 16), bg)
    d = ImageDraw.Draw(im)
    for x in range(0, 384, 8):
        d.ellipse([x + 1, 6, x + 4, 9], fill=(255, 109, 146))
    return im


def kojichu(Image, ImageDraw, ImageFont, bg):
    """工事中: 黄色と黒の斜めの縞と、三角コーン。2 枚で縞がずれて、動いて見える"""
    frames = []
    for shift in (0, 8):
        im = Image.new("RGB", (128, 32), bg)
        d = ImageDraw.Draw(im)
        d.rectangle([0, 4, 95, 27], fill=(219, 219, 36))
        for x in range(-32, 128, 16):
            d.polygon([(x + shift, 27), (x + shift + 8, 27), (x + shift + 24, 4), (x + shift + 16, 4)], fill=(0, 0, 0))
        d.rectangle([4, 10, 91, 21], fill=(219, 219, 36))
        d.text((10, 10), "UNDER", fill=(0, 0, 0))
        d.text((50, 10), "CONST.", fill=(0, 0, 0))
        d.polygon([(112, 4), (100, 28), (124, 28)], fill=(255, 146, 0))
        d.rectangle([106, 14, 118, 18], fill=(255, 255, 255))
        d.rectangle([98, 28, 126, 30], fill=(255, 146, 0))
        frames.append(im)
    return frames


def new_badge(Image, ImageDraw, ImageFont, bg):
    frames = []
    for c in ((255, 36, 36), (219, 219, 36)):
        im = Image.new("RGB", (40, 16), bg)
        d = ImageDraw.Draw(im)
        d.rectangle([0, 2, 39, 13], fill=c)
        d.text((6, 3), "NEW!", fill=(255, 255, 255) if c[1] < 100 else (255, 36, 36))
        frames.append(im)
    return frames


def mail_icon(Image, ImageDraw, ImageFont, bg):
    im = Image.new("RGB", (32, 16), bg)
    d = ImageDraw.Draw(im)
    d.rectangle([2, 2, 29, 13], fill=(255, 255, 255), outline=(36, 73, 255))
    d.line([(2, 2), (15, 9), (29, 2)], fill=(36, 73, 255))
    return im


ARTS = [
    ("LINE_RAINBOW", rainbow_line),
    ("LINE_DOTS", dot_line),
    ("KOJICHU", kojichu),
    ("NEW", new_badge),
    ("MAIL", mail_icon),
]
