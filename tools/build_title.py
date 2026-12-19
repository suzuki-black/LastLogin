#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""タイトルと夜の扉の絵を、SCREEN 11（YJK＋YAE）のバイト列にする（DECISIONS #76・#77）。2 段に分かれる。
    build_title.py convert <src.png> <dir> [--leds]                 元の絵 → <dir>/pic.bin（と --leds なら <dir>/leds.txt）。git に入れる
    build_title.py header <dir> <pic.h> <out_prefix> <pages> <NAME>  それ → ROM のページ <out_prefix>{n}.bin と見出し（NAME_PIC_LINES など）
--leds はタイトルの絵だけ（モデムの灯の位置は、タイトルの元の絵の座標で決めてある）。
元の絵（data/art/src/、AI で作った絵）は生成の記録が入っているので git に入れず、作者の手元にだけ置く。
元の絵がある機械では make が convert からやり直し、無い機械では git の pic.bin からビルドする。
画面の上の LINES ラインだけが絵で、下は SCREEN 7 の字の欄（ui/title.c が行の割り込みでモードを切り替える）。
- 絵は 3:2 なので、下を鏡写しで足して 4:3 にしてから 256x212 に縮める（机が伸びるだけで、絵の全部が残る）。
- 下の端 FADE ラインを黒へぼかし、最後の CLEAR ラインはバイト 0 にする。0 は SCREEN 7 でも 11 でも黒なので、
  モードの切り替えが何ラインかずれても乱れが見えない。
- モデムの灯（LED_N 個）はパレットの色の点（YAE の A = 1）で描くので、元の絵の灯は消しておく。点滅は ui/title.c。
1 ページに 31 ライン（7,936 バイト）ずつ。title_pic.h に灯の位置と、灯の点のバイトの下位 3 ビット（J・K の一部）を出す。
"""
import os
import sys
from PIL import Image, ImageOps

W, LINES, FADE, CLEAR = 256, 128, 20, 4
PAGE_LINES = 31                          # (8192 - 16) // 256
# 灯の中心（元の絵 1536x1024 の座標。左の 4 個は点いていて、右の 4 個は消えている。消えた灯は間隔から延ばした）
LEDS = [(1002.5, 492.5), (1029.5, 491.5), (1056, 490.5), (1082, 488.5),
        (1108.7, 487.5), (1135.4, 486.5), (1162, 485.5), (1188.7, 484.5)]
LED_W, LED_H = 2, 2


def clamp(v, a, b):
    return a if v < a else b if v > b else v


def encode_block(cs):
    """4 ドットの RGB（0〜31）→ SCREEN 11 の 4 バイト。J・K は 4 ドットの平均、Y（4 ビット）はドットごとに誤差の最小"""
    ys = [b / 2 + r / 4 + g / 8 for r, g, b in cs]
    j = clamp(round(sum(r - y for (r, g, b), y in zip(cs, ys)) / 4), -32, 31)
    k = clamp(round(sum(g - y for (r, g, b), y in zip(cs, ys)) / 4), -32, 31)
    out = []
    for r, g, b in cs:
        best = None
        for y4 in range(16):
            y = y4 * 2
            e = ((clamp(y + j, 0, 31) - r) ** 2 + (clamp(y + k, 0, 31) - g) ** 2 +
                 (clamp(round((5 * y - 2 * j - k) / 4), 0, 31) - b) ** 2)
            if best is None or e < best[0]:
                best = (e, y4)
        out.append(best[1] << 4)
    kk, jj = k & 63, j & 63
    low = [kk & 7, kk >> 3, jj & 7, jj >> 3]
    return [v | l for v, l in zip(out, low)]


def convert(src, outdir, with_leds):
    im = Image.open(src).convert("RGB")
    sw, sh = im.size
    pad = sw * 3 // 4 - sh
    full = Image.new("RGB", (sw, sh + pad))
    full.paste(im, (0, 0))
    full.paste(ImageOps.flip(im.crop((0, sh - pad, sw, sh))), (0, sh))
    sx, sy = W / sw, 212 / (sh + pad)
    small = full.resize((W, 212), Image.LANCZOS).crop((0, 0, W, LINES))
    px = small.load()
    leds = [(round(cx * sx - LED_W / 2), round(cy * sy - LED_H / 2)) for cx, cy in (LEDS if with_leds else [])]
    for x0, y0 in leds:                          # 元の絵の灯を消す（灯はパレットの点で上書きする）
        for y in range(y0, y0 + LED_H):
            for x in range(x0, x0 + LED_W):
                px[x, y] = (0, 0, 0)
    last = LINES - CLEAR
    for y in range(last - FADE, LINES):
        f = max(0.0, (last - y) / FADE)
        for x in range(W):
            px[x, y] = tuple(int(v * f) for v in px[x, y])
    data = bytearray()
    for y in range(last):
        for x in range(0, W, 4):
            data += bytes(encode_block([tuple(v * 31 / 255 for v in px[x + i, y]) for i in range(4)]))
    with open(f"{outdir}/pic.bin", "wb") as f:
        f.write(data)
    if not with_leds:
        return
    with open(f"{outdir}/leds.txt", "w") as f:
        f.write("# モデムの灯の左上（256x212 の座標）。tools/build_title.py convert の生成物\n")
        f.write("".join(f"{x} {y}\n" for x, y in leds))


def header(indir, header_path, prefix, pages, name):
    data = open(f"{indir}/pic.bin", "rb").read()
    leds = []
    if os.path.exists(f"{indir}/leds.txt"):
        leds = [tuple(int(v) for v in ln.split()) for ln in open(f"{indir}/leds.txt") if ln.strip() and not ln.startswith("#")]
    last = len(data) // W
    if len(data) % W or last % PAGE_LINES or last // PAGE_LINES != pages:
        sys.exit(f"build_title: 絵の {last} ラインが {pages} ページ（1 ページ {PAGE_LINES} ライン）に合わない")
    for p in range(pages):
        with open(f"{prefix}{p}.bin", "wb") as f:
            f.write(data[p * PAGE_LINES * W:(p + 1) * PAGE_LINES * W])
    g = f"DATA_{name}_PIC_H"
    lines = [f"/* {os.path.basename(header_path)} — tools/build_title.py の生成物。手で編集しない */",
             f"#ifndef {g}", f"#define {g}",
             f"#define {name}_PIC_LINES {last}", f"#define {name}_PIC_PAGE_LINES {PAGE_LINES}",
             f"#define {name}_SPLIT {LINES}", f"#define {name}_LED_N {len(leds)}"]
    if leds:
        lines += ["/* 灯ごとに x, y と、2x2 の点のバイトの下位 3 ビット（左上・右上・左下・右下） */",
                  f"#define {name}_LEDS \\"]
        rows = []
        for x0, y0 in leds:
            lows = [data[(y0 + dy) * W + x0 + dx] & 7 for dy in range(LED_H) for dx in range(LED_W)]
            rows.append("    { %d, %d, { %s } }" % (x0, y0, ", ".join(str(v) for v in lows)))
        lines.append(", \\\n".join(rows))
    lines += ["#endif", ""]
    with open(header_path, "w") as f:
        f.write("\n".join(lines))


def main():
    a = sys.argv[1:]
    if len(a) in (3, 4) and a[0] == "convert" and a[3:] in ([], ["--leds"]):
        convert(a[1], a[2], a[3:] == ["--leds"])
    elif len(a) == 6 and a[0] == "header":
        header(a[1], a[2], a[3], int(a[4]), a[5])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
