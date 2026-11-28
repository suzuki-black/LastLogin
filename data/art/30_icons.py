# SPDX-License-Identifier: MIT
# デスクトップのアイコン（32x32）。当時の OS のアイコンの雰囲気だけを借りた自作の絵で、実在のソフトのアイコンは写さない。
# 黒（0, 0, 0）は透明（壁紙の上に、色 0 を飛ばして重ねる）。中身に黒を使わず、輪郭は濃い灰色にする。
# ICON_ で始まる絵は、ページの絵と違って地の色を問わず 1 枚だけ作り、番号が src/data/art_ids.h に出る。
import math

T = (0, 0, 0)
LINE = (73, 73, 73)


def canvas(Image, ImageDraw):
    im = Image.new("RGB", (32, 32), T)
    return im, ImageDraw.Draw(im)


def browser(Image, ImageDraw, ImageFont, bg):
    """WebVoyager: 地球と、それを巡る船の舵（航海 = Voyager）"""
    im, d = canvas(Image, ImageDraw)
    d.ellipse([5, 5, 26, 26], fill=(36, 109, 255), outline=LINE)
    d.polygon([(9, 10), (15, 8), (17, 14), (12, 18), (9, 15)], fill=(36, 182, 73))
    d.polygon([(18, 17), (23, 15), (23, 22), (19, 23)], fill=(36, 182, 73))
    d.arc([5, 11, 26, 20], 0, 360, fill=(182, 219, 255))
    for a in range(8):
        ang = a * math.pi / 4
        x, y = 26 + 4 * math.cos(ang), 26 + 4 * math.sin(ang)
        d.line([(26, 26), (x, y)], fill=(146, 73, 36), width=2)
    d.ellipse([23, 23, 29, 29], outline=(219, 182, 36), width=2)
    return im


def mail(Image, ImageDraw, ImageFont, bg):
    """PigeonMail: 封筒と、くわえて運ぶ鳩"""
    im, d = canvas(Image, ImageDraw)
    d.rectangle([3, 13, 26, 28], fill=(255, 255, 255), outline=LINE)
    d.line([(3, 13), (14, 22), (26, 13)], fill=LINE)
    d.ellipse([16, 3, 28, 11], fill=(219, 219, 219), outline=LINE)
    d.polygon([(18, 6), (12, 2), (15, 8)], fill=(182, 182, 182))
    d.point([(25, 6)], fill=(36, 36, 36))
    d.polygon([(28, 7), (31, 8), (28, 9)], fill=(255, 146, 0))
    return im


def note(Image, ImageDraw, ImageFont, bg):
    """メモ帳: 罫線のある紙と、らせんの綴じ"""
    im, d = canvas(Image, ImageDraw)
    d.rectangle([7, 4, 26, 29], fill=(255, 255, 255), outline=LINE)
    for y in range(10, 28, 4):
        d.line([(10, y), (24, y)], fill=(109, 146, 219))
    for y in range(6, 28, 5):
        d.ellipse([4, y, 9, y + 3], outline=LINE)
    return im


def people(Image, ImageDraw, ImageFont, bg):
    """人物メモ: 住所録のカードの束（顔は描かない）"""
    im, d = canvas(Image, ImageDraw)
    d.rectangle([8, 3, 28, 22], fill=(255, 255, 182), outline=LINE)
    d.rectangle([4, 9, 24, 28], fill=(255, 255, 255), outline=LINE)
    for y in (14, 18, 22):
        d.line([(7, y), (21, y)], fill=(146, 146, 146))
    d.rectangle([7, 11, 13, 12], fill=(255, 36, 36))
    return im


def dialup(Image, ImageDraw, ImageFont, bg):
    """ダイヤルアップ接続: 電話機とモニタを線でつなぐ"""
    im, d = canvas(Image, ImageDraw)
    d.rectangle([14, 3, 30, 15], fill=(219, 219, 219), outline=LINE)
    d.rectangle([16, 5, 28, 13], fill=(36, 73, 146))
    d.rectangle([19, 16, 25, 18], fill=(182, 182, 182))
    d.rectangle([2, 20, 16, 29], fill=(255, 219, 146), outline=LINE)
    d.arc([3, 16, 15, 24], 180, 360, fill=LINE, width=2)
    for x in (6, 9, 12):
        d.point([(x, 25)], fill=LINE)
    d.line([(16, 24), (22, 24), (22, 18)], fill=(36, 146, 36))
    return im


def trash(Image, ImageDraw, ImageFont, bg):
    """ごみ箱（飾り。開くと「空です」）"""
    im, d = canvas(Image, ImageDraw)
    d.polygon([(8, 9), (24, 9), (22, 29), (10, 29)], fill=(182, 182, 182), outline=LINE)
    for x in (12, 16, 20):
        d.line([(x, 12), (x - (x - 16) // 4, 27)], fill=(109, 109, 109))
    d.rectangle([6, 6, 26, 9], fill=(146, 146, 146), outline=LINE)
    return im


ARTS = [
    ("ICON_BROWSER", browser),
    ("ICON_MAIL", mail),
    ("ICON_NOTE", note),
    ("ICON_PEOPLE", people),
    ("ICON_DIAL", dialup),
    ("ICON_TRASH", trash),
]
