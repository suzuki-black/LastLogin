# SPDX-License-Identifier: MIT
# 人物ごとのページの絵。どれもその人の「部屋での演じ方」の手がかりになるように選ぶ。顔は描かない（仕様 §14）。
import math


def shion_flowers(Image, ImageDraw, ImageFont, bg):
    """シオン: 淡い色の花と星を並べた飾り（女の子らしいページを演じている）"""
    im = Image.new("RGB", (160, 32), bg)
    d = ImageDraw.Draw(im)
    for i, x in enumerate(range(8, 160, 24)):
        c = [(255, 109, 146), (182, 109, 255), (255, 182, 36)][i % 3]
        for a in range(5):
            ang = a * 2 * math.pi / 5
            cx, cy = x + 6 * math.cos(ang), 14 + 6 * math.sin(ang)
            d.ellipse([cx - 4, cy - 4, cx + 4, cy + 4], fill=c)
        d.ellipse([x - 3, 11, x + 3, 17], fill=(255, 255, 182))
        d.line([(x, 22), (x, 30)], fill=(36, 146, 73), width=2)
    for x in (20, 68, 116):
        d.point([(x, 3), (x - 1, 4), (x + 1, 4), (x, 5)], fill=(255, 255, 255))
    return im


def haru_cup(Image, ImageDraw, ImageFont, bg):
    """ハル: 線だけのコーヒーカップ（落ち着いた大人を演じる。実際にそういう人）"""
    im = Image.new("RGB", (64, 48), bg)
    d = ImageDraw.Draw(im)
    d.rectangle([14, 18, 42, 40], outline=(36, 73, 36), width=2)
    d.arc([36, 22, 52, 34], -90, 90, fill=(36, 73, 36), width=2)
    d.line([(8, 42), (48, 42)], fill=(36, 73, 36), width=2)
    for x in (20, 28, 36):
        d.arc([x - 3, 4, x + 3, 16], 90, 270, fill=(146, 146, 146))
    return im


def ken_fire(Image, ImageDraw, ImageFont, bg):
    """KEN-1: 炎の上に大きく KEN-1（勢いだけ）"""
    im = Image.new("RGB", (160, 32), bg)
    d = ImageDraw.Draw(im)
    for x in range(0, 160, 10):
        h = 10 + (x * 7) % 13
        d.polygon([(x, 31), (x + 5, 31 - h - 6), (x + 10, 31)], fill=(255, 36, 36))
        d.polygon([(x + 2, 31), (x + 5, 31 - h), (x + 8, 31)], fill=(255, 146, 0))
        d.polygon([(x + 4, 31), (x + 5, 31 - h // 2), (x + 6, 31)], fill=(219, 219, 36))
    for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1)):
        d.text((54 + dx, 2 + dy), "KEN-1 !!", fill=(255, 255, 255))
    return im


def yuki_rabbit(Image, ImageDraw, ImageFont, bg):
    """ゆきうさぎ: 雪の中の白いうさぎの後ろ姿（おっとりして、怖がり）"""
    im = Image.new("RGB", (64, 48), bg)
    d = ImageDraw.Draw(im)
    d.rectangle([0, 38, 63, 47], fill=(255, 255, 255))
    d.ellipse([18, 20, 46, 42], fill=(255, 255, 255), outline=(146, 146, 146))
    d.ellipse([22, 8, 30, 26], fill=(255, 255, 255), outline=(146, 146, 146))
    d.ellipse([34, 8, 42, 26], fill=(255, 255, 255), outline=(146, 146, 146))
    d.ellipse([28, 34, 36, 42], fill=(255, 255, 255), outline=(219, 219, 219))
    for x, y in ((6, 6), (54, 10), (10, 26), (52, 30), (40, 2)):
        d.line([(x - 2, y), (x + 2, y)], fill=(255, 255, 255))
        d.line([(x, y - 2), (x, y + 2)], fill=(255, 255, 255))
    return im


def keibu_glass(Image, ImageDraw, ImageFont, bg):
    """警部: 虫めがね（それらしく見せているだけ。本物の警察の印は描かない）"""
    im = Image.new("RGB", (64, 48), bg)
    d = ImageDraw.Draw(im)
    d.ellipse([10, 6, 38, 34], outline=(219, 219, 36), width=3)
    d.ellipse([14, 10, 34, 30], fill=(182, 219, 255))
    d.line([(35, 31), (52, 44)], fill=(146, 73, 36), width=5)
    return im


def mugi_cake(Image, ImageDraw, ImageFont, bg):
    """ムギ: ショートケーキとカップ（昼間は喫茶店のマスター）"""
    im = Image.new("RGB", (64, 48), bg)
    d = ImageDraw.Draw(im)
    d.polygon([(6, 40), (34, 40), (34, 24), (6, 32)], fill=(255, 255, 219))
    d.line([(6, 36), (34, 30)], fill=(255, 109, 146), width=2)
    d.ellipse([16, 18, 24, 26], fill=(255, 36, 36))
    d.rectangle([40, 26, 56, 40], fill=(255, 255, 255), outline=(146, 73, 36))
    d.ellipse([38, 38, 60, 44], outline=(146, 73, 36))
    return im


ARTS = [
    ("SHION", shion_flowers),
    ("HARU", haru_cup),
    ("KEN", ken_fire),
    ("YUKI", yuki_rabbit),
    ("KEIBU", keibu_glass),
    ("MUGI", mugi_cake),
]
