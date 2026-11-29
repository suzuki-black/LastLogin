#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""ホームページの画像（data/art/*.py のレシピ）を、画面の 16 色に合わせて ROM のページ（build/art{n}.bin）にする。
tools/build_doc.py が「どの画像を、どの地の色のページで使うか」を渡す（透明なところはページの地の色で埋める）。

レシピは ARTS = [("NAME", 関数)] を定義する。関数は (Image, ImageDraw, ImageFont, 地の色の RGB) を受け取り、
PIL の画像（RGB）か、その列（2 枚まで。動く GIF の代わりに交互に出す）を返す。幅は 8 ドット、高さは 16 ドットの倍数。
色は src/sys/vdp.c のパレットの一番近い色にする（誤差拡散はしない。当時の 16 色の GIF の荒さはそのままに）。
ネットから拾った絵は入れない（憲法 8）。人物の顔は描かない（仕様 §14）。

ART0 の先頭: [画像の数][{ページ, 位置 u16, 幅（バイト）, 高さ（ドット）, 枚数} × 画像]。1 つの画像はページをまたがない。
"""
import sys
from pathlib import Path

PAGE_BODY = 8192 - 16
FIXED = ("ICON_", "SCR_")       # コードから番号で使う絵の名前の頭
# src/sys/vdp.c の palette（0RRR0BBB, 00000GGG）を 8bit の RGB にしたもの
PAL3 = [(0, 0, 0), (1, 1, 3), (3, 3, 3), (5, 5, 5), (7, 7, 7), (7, 1, 1), (4, 2, 1), (7, 4, 0),
        (6, 6, 1), (1, 6, 2), (0, 4, 4), (1, 5, 6), (1, 2, 7), (4, 1, 6), (7, 2, 4), (7, 7, 5)]
PALETTE = [tuple(round(c * 255 / 7) for c in rgb) for rgb in PAL3]


def die(msg):
    sys.exit(f"build_art: {msg}")


def nearest(rgb):
    r, g, b = rgb[:3]
    return min(range(16), key=lambda i: (PALETTE[i][0] - r) ** 2 * 3 + (PALETTE[i][1] - g) ** 2 * 4 +
               (PALETTE[i][2] - b) ** 2 * 2)


class Art:
    def __init__(self, folder):
        from PIL import Image, ImageDraw, ImageFont
        self.pil = (Image, ImageDraw, ImageFont)
        self.recipes = {}
        for f in sorted(Path(folder).glob("*.py")):
            ns = {}
            exec(compile(f.read_text(encoding="utf-8"), str(f), "exec"), ns)
            for name, fn in ns.get("ARTS", []):
                if name in self.recipes:
                    die(f"{f}: 画像 '{name}' が重複")
                self.recipes[name] = fn
        self.used = {}               # (名前, 地の色) → 番号
        self.info = []               # 番号 → (名前, 地の色, 幅バイト, 高さ, 枚数, データ)

    def use(self, name, bg, where):
        """ページで使う画像の番号と（幅の桁, 行の数）を返す"""
        if name not in self.recipes:
            die(f"{where}: 画像 '{name}' が data/art に無い")
        key = (name, bg)
        if key not in self.used:
            self.used[key] = len(self.info)
            self.info.append(self.render(name, bg))
        _n, _bg, wb, h, _f, _d = self.info[self.used[key]]
        return self.used[key], wb * 2 // 8, h // 16

    def render(self, name, bg):
        img = self.recipes[name](*self.pil, PALETTE[bg])
        frames = img if isinstance(img, (list, tuple)) else [img]
        if not 1 <= len(frames) <= 2:
            die(f"{name}: 絵は 1 枚か 2 枚")
        w, h = frames[0].size
        if w % 8 or h % 16 or not 8 <= w <= 504 or not 16 <= h <= 128:
            die(f"{name}: 大きさ {w}x{h}（幅は 8 の倍数で 504 まで、高さは 16 の倍数で 128 まで）")
        data = bytearray()
        for fr in frames:
            if fr.size != (w, h):
                die(f"{name}: 2 枚の大きさが違う")
            px = fr.convert("RGB").load()
            cache = {}
            for y in range(h):
                for x in range(0, w, 2):
                    a = cache.setdefault(px[x, y], nearest(px[x, y]))
                    b = cache.setdefault(px[x + 1, y], nearest(px[x + 1, y]))
                    data.append((a << 4) | b)
        if len(data) > PAGE_BODY:
            die(f"{name}: {len(data)} B で 1 ページに入らない")
        return name, bg, w // 2, h, len(frames), bytes(data)

    def fixed(self):
        """ICON_（アイコン）と SCR_（画面の絵）で始まる絵は、コードから番号で使うので先に登録する。黒い地のまま 1 枚"""
        for name in sorted(n for n in self.recipes if n.startswith(FIXED)):
            self.use(name, 0, "data/art")

    def write_ids(self, out_h):
        lines = ["/* art_ids.h — tools/build_art.py の生成物（data/art の ICON_ と SCR_）。手で編集しない */",
                 "#ifndef DATA_ART_IDS_H", "#define DATA_ART_IDS_H"]
        lines += [f"#define ART_{name} {k}" for (name, bg), k in self.used.items() if name.startswith(FIXED)]
        lines += ["#endif", ""]
        text = "\n".join(lines)
        p = Path(out_h)
        if not p.exists() or p.read_text(encoding="utf-8") != text:
            p.write_text(text, encoding="utf-8")

    def write(self, max_pages):
        n = len(self.info)
        pages = [bytearray(1 + 6 * n)]
        pages[0][0] = n
        for k, (_name, _bg, wb, h, nf, data) in enumerate(self.info):
            if len(pages[-1]) + len(data) > PAGE_BODY:
                pages.append(bytearray())
            pos = len(pages[-1])
            pages[0][1 + 6 * k:7 + 6 * k] = bytes([len(pages) - 1, pos & 255, pos >> 8, wb, h, nf])
            pages[-1] += data
        if len(pages) > max_pages:
            die(f"画像が {len(pages)} ページで、割り当ての {max_pages} ページに入らない")
        for old in Path("build").glob("art[0-9]*.bin"):
            old.unlink()
        for i, pg in enumerate(pages):
            Path(f"build/art{i}.bin").write_bytes(bytes(pg))
        prev = Path("build/art_preview")
        prev.mkdir(exist_ok=True)
        self.preview(prev)
        return n, len(pages), sum(len(p) for p in pages)

    def preview(self, folder):
        """確かめる用に、16 色にした絵を PNG で出す（build/art_preview）"""
        Image = self.pil[0]
        for name, bg, wb, h, nf, data in self.info:
            for f in range(nf):
                im = Image.new("RGB", (wb * 2, h))
                px = im.load()
                base = f * wb * h
                for y in range(h):
                    for x in range(wb):
                        v = data[base + y * wb + x]
                        px[2 * x, y] = PALETTE[v >> 4]
                        px[2 * x + 1, y] = PALETTE[v & 15]
                im.save(folder / f"{name}_bg{bg}_{f}.png")
