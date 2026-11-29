#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""画面の文言（data/text/ui.txt）を Shift-JIS の文字列のページ（build/textN.dat）と
id のヘッダ（src/data/text_ids.h）にする（前作 DECISIONS #16）。

    build_data.py <out text_ids.h> <最大ページ数>

ui.txt の 1 行は「キー<TAB>文字列」。# で始まる行と空行は飛ばす。C には T_<キー> だけを書く。
文字は漢字ROM にある字（JIS X 0208 の非漢字 1〜7 区・第 1・第 2 水準）だけ。ほかの字が混ざったらビルドを止める
（機種依存文字は Phase 1 で {化:①} の書き方を足す。仕様 §5.3）。
文字列のページ: TEXT0 の先頭に目次 [件数 u16][{ページ u8, 位置 u16} × 件数]、続けて文字列（0 で終わる）。
文字列はページをまたがない。
目次が 1 ページに入らない（DIR_PER_PAGE 本を超える）ときは、目次を続くページに分ける: 目次のページ d は
[件数 u16][id が d × DIR_PER_PAGE から始まる {ページ, 位置} × 最大 DIR_PER_PAGE]。文字列は最後の目次のページの続きから。
ページの番号は、どれもその集まりの最初のページから数える（src/sys/text.c の txt_ptr と揃える）。
"""
import re
import sys
from pathlib import Path

PAGE_BODY = 8192 - 16
TEXT_COLS = 64
DIR_PER_PAGE = (PAGE_BODY - 2) // 3     # 1 ページの目次に入る件数（src/sys/text.c の TXT_DIR_PER_PAGE）


def die(msg):
    sys.exit(f"build_data: {msg}")


def jis_row(sj):
    """Shift-JIS 2 バイトの JIS の区（1..94）"""
    s1 = sj[0] - (0x40 if sj[0] >= 0xE0 else 0)
    row = (s1 - 0x81) * 2 + 1
    return row + 1 if sj[1] >= 0x9F else row


def encode(text, where):
    out = bytearray()
    for ch in text:
        try:
            b = ch.encode("cp932")
        except UnicodeEncodeError:
            die(f"{where}: '{ch}' は Shift-JIS にない")
        if len(b) == 2:
            row = jis_row(b)
            # 8 区（罫線）は漢字ROM の字形が空（FS-A1ST の ROM で確かめた, DECISIONS #15）。
            # 9〜15 区は NEC の特殊文字（丸数字など）、85 区より後は NEC・IBM の拡張漢字: 漢字ROM に無い
            if 8 <= row <= 15 or row >= 85:
                die(f"{where}: '{ch}'（{row} 区）は漢字ROM に無い")
        out += b
    return bytes(out)


def width(sj):
    w, i = 0, 0
    while i < len(sj):
        lead = 0x81 <= sj[i] <= 0x9F or 0xE0 <= sj[i] <= 0xFC
        i += 2 if lead else 1
        w += 2 if lead else 1
    return w


def load_ui(path, fix=None):
    rows = []
    seen = set()
    for ln, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        if "\t" not in line:
            die(f"{path}:{ln}: キーと文字列はタブで区切る")
        key, text = line.split("\t", 1)
        text = text.replace("{sp}", " ")       # 行末の空白は編集で消えやすいので、訳の文言では {sp} と書ける
        if fix:
            text = fix(text)
        if not re.fullmatch(r"[A-Z][A-Z0-9_]*", key):
            die(f"{path}:{ln}: キー '{key}' は英大文字・数字・_ だけ")
        if key in seen:
            die(f"{path}:{ln}: キー '{key}' が重複")
        seen.add(key)
        sj = b"\x03".join(encode(t, f"{path}:{ln}") for t in text.split("{相手}"))   # {相手} = 依頼の相手の名前（03h）
        if width(sj) > TEXT_COLS:
            die(f"{path}:{ln}: {width(sj)} 桁で 1 行（{TEXT_COLS} 桁）に入らない")
        rows.append((key, sj))
    return rows


def pack(strings, max_pages):
    n = len(strings)
    ndir = max(1, -(-n // DIR_PER_PAGE))
    pages = []
    for d in range(ndir):
        cnt = min(DIR_PER_PAGE, n - d * DIR_PER_PAGE) if n else 0
        pg = bytearray(2 + 3 * cnt)
        pg[0:2] = n.to_bytes(2, "little")
        pages.append(pg)
    for k, s in enumerate(strings):
        body = s + b"\0"
        if len(pages[-1]) + len(body) > PAGE_BODY:
            pages.append(bytearray())
        pos = len(pages[-1])
        d, e = divmod(k, DIR_PER_PAGE)
        pages[d][2 + e * 3:5 + e * 3] = bytes([len(pages) - 1, pos & 255, pos >> 8])
        pages[-1] += body
    if len(pages) > max_pages:
        die(f"文字列が {len(pages)} ページで、割り当ての {max_pages} ページに入らない")
    return pages


def localize(rows):
    """英語版（GAME_LANG=en）: data/en/ui.txt の同じキーの文言に置き換える。キーの並び（= T_ の番号）は日本語のまま。
    訳の無いキーは日本語のまま残し、数を出す"""
    import i18n
    if i18n.LANG == "ja":
        return rows
    en = dict(load_ui("data/en/ui.txt", i18n.glyphs))
    extra = sorted(set(en) - {k for k, _s in rows})
    if extra:
        die(f"data/en/ui.txt に日本語版に無いキー: {', '.join(extra)}")
    missing = [k for k, _s in rows if k not in en]
    print(f"build_data: 英語 画面の文言 {len(rows) - len(missing)} / {len(rows)} 本" +
          (f"（未訳: {', '.join(missing[:8])}{' ほか' if len(missing) > 8 else ''}）" if missing else ""))
    return [(k, en.get(k, sj)) for k, sj in rows]


def main(out_h, max_pages):
    rows = localize(load_ui("data/text/ui.txt"))
    pages = pack([sj for _k, sj in rows], max_pages)
    Path("build").mkdir(exist_ok=True)
    for old in Path("build").glob("text[0-9]*.dat"):
        old.unlink()
    for n, pg in enumerate(pages):
        Path(f"build/text{n}.dat").write_bytes(bytes(pg))
    Path("build/text_ui_pages.txt").write_text(f"{len(pages)}\n")   # シナリオの文字列はこの後ろ（build_scn.py）
    lines = ["/* text_ids.h — tools/build_data.py の生成物（data/text/ui.txt）。手で編集しない */",
             "#ifndef DATA_TEXT_IDS_H", "#define DATA_TEXT_IDS_H"]
    lines += [f"#define T_{k} {i}" for i, (k, _s) in enumerate(rows)]
    lines += [f"#define TEXT_COUNT {len(rows)}", "#endif", ""]
    text = "\n".join(lines)
    p = Path(out_h)
    if not p.exists() or p.read_text(encoding="utf-8") != text:
        p.write_text(text, encoding="utf-8")
    print(f"build_data: 文字列 {len(rows)} 本, {sum(len(p) for p in pages)} B = {len(pages)} / {max_pages} ページ")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], int(sys.argv[2]))
