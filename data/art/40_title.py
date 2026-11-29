# SPDX-License-Identifier: MIT
# タイトルの絵: 正方形のドットで 160x96 に描き、SCREEN 7（横 512 ドット）で縦横の比が合うよう横を 2 倍にして、
# 左右 2 枚（160x96 ずつ。1 枚が 1 ページに収まるように）に分ける。 暗い部屋の机に、チャットの窓が光るモニタと、モデムとキーボード。人は描かない（仕様 §14）。
# 画面の中は、このゲームのチャットの窓をまねた抽象的な線（名前の色の短い線と、灰色の本文の線）で、字は描かない。
# モデムの灯は、タイトルの画面が点滅させる（ui/title.c の LED_*。ここで描く位置と揃える）。
# SCR_ で始まる絵は、地の色を問わず黒の地で 1 枚だけ作り、番号が src/data/art_ids.h に出る。

BLACK = (0, 0, 0)
NAVY = (36, 36, 109)
DGRAY = (109, 109, 109)
GRAY = (182, 182, 182)
WHITE = (255, 255, 255)
CREAM = (255, 255, 182)
BROWN = (146, 73, 36)
NAMES = [(146, 36, 219), (0, 146, 146), (255, 73, 146), (36, 73, 255), (255, 146, 0), (36, 182, 219)]


def title_desk(Image, ImageDraw, ImageFont, bg):
    im = Image.new("RGB", (160, 96), BLACK)
    d = ImageDraw.Draw(im)
    d.rectangle([0, 86, 159, 95], fill=BROWN)                        # 机
    d.rectangle([18, 2, 122, 74], fill=CREAM, outline=GRAY)          # モニタの枠
    d.rectangle([22, 6, 118, 66], fill=DGRAY)                         # ブラウン管のふち
    d.rectangle([26, 9, 114, 63], fill=WHITE)                         # 画面（チャットの窓）
    d.rectangle([26, 9, 114, 14], fill=NAVY)                          # 窓の題
    d.rectangle([110, 10, 113, 13], fill=GRAY)
    for k, y in enumerate(range(18, 58, 6)):                          # 発言の行: 名前の色の短い線 + 本文の灰色の線
        name = NAMES[(k * 5) % len(NAMES)]
        w = 6 + (k * 7) % 9
        d.line([(29, y), (29 + w, y)], fill=name, width=2)
        d.line([(33 + w, y), (33 + w + 18 + (k * 13) % 40, y)], fill=GRAY, width=2)
    d.rectangle([92, 16, 112, 60], fill=CREAM)                        # 入室者の欄
    for y in range(19, 44, 5):
        d.line([(95, y), (106, y)], fill=DGRAY)
    d.rectangle([60, 74, 80, 80], fill=GRAY)                          # 首と台
    d.rectangle([48, 80, 92, 85], fill=CREAM, outline=GRAY)
    d.rectangle([128, 62, 156, 80], fill=CREAM, outline=GRAY)         # モデム
    d.rectangle([128, 74, 156, 80], fill=GRAY)
    for x in range(131, 154, 5):                                      # 灯の窓（消えた色）
        d.rectangle([x, 66, x + 2, 68], fill=DGRAY)
    d.line([(142, 80), (142, 86)], fill=DGRAY)                        # 電話線
    d.rectangle([20, 87, 116, 93], fill=CREAM, outline=GRAY)          # キーボード
    for x in range(23, 113, 4):
        d.point([(x, 89), (x + 1, 91)], fill=DGRAY)
    d.rectangle([125, 88, 137, 94], fill=CREAM, outline=GRAY)         # マウス（線は机の下へ）
    return im


def half(k):
    def render(Image, ImageDraw, ImageFont, bg):
        wide = title_desk(Image, ImageDraw, ImageFont, bg).resize((320, 96), Image.NEAREST)
        return wide.crop((160 * k, 0, 160 * k + 160, 96))
    return render


ARTS = [
    ("SCR_TITLE_L", half(0)),
    ("SCR_TITLE_R", half(1)),
]
