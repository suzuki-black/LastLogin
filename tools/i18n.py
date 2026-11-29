#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""英語版（`make GAME_LANG=en`）の訳の表。シナリオ・文書・結末・依頼の表は日本語が原本で、
data/en/*.tsv の「日本語<TAB>英語」で、文字列を Shift-JIS にする直前（build_scn.py の sj_text）に置き換える。
筋の書き方（条件・手がかり・行の並び）は 1 つのまま、訳は文字列だけ。訳の無い文字列は日本語のまま出し、
build/untranslated_en.tsv に場所と一緒に書き出す（訳す人がこれを埋める）。
画面の文言（data/text/ui.txt）は、data/en/ui.txt の同じキーで置き換える（tools/build_data.py）。

表の書き方: 1 行に「日本語<TAB>英語」。# で始まる行と空行は飛ばす。{あなた}・{桁:N}・{時刻} などの印は、
英語の側にも同じ形で書く（{あなた} はプレイヤーのハンドルになる）。英語は半角（ASCII）で書く。
"""
import os
import re
import sys
from pathlib import Path

LANG = os.environ.get("GAME_LANG", "ja")
JA = re.compile(r"[　-ヿ一-鿿＀-￯]")    # 日本語の字が入っているか


def die(msg):
    sys.exit(f"i18n: {msg}")


class Table:
    def __init__(self):
        self.map, self.misses, self.hits = {}, {}, set()
        if LANG == "ja":
            return
        if LANG != "en":
            die(f"GAME_LANG は ja か en（{LANG}）")
        for f in sorted(Path("data/en").glob("*.tsv")):
            for ln, raw in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
                if not raw.strip() or raw.startswith("#"):
                    continue
                if raw.count("\t") != 1:
                    die(f"{f}:{ln}: 「日本語<TAB>英語」の 1 組にする")
                ja, en = raw.split("\t")
                if not en.strip():
                    continue                     # まだ訳していない行（untranslated_en.tsv から写したまま）
                if ja in self.map and self.map[ja] != en:
                    die(f"{f}:{ln}: 「{ja}」の訳が 2 つある")
                self.map[ja] = en

    def tr(self, text, where):
        """訳があれば英語を返す。無ければ日本語のまま（日本語の字を含むものだけ、訳の漏れとして覚える）"""
        if LANG == "ja" or not JA.search(text):
            return text
        if text in self.map:
            self.hits.add(text)
            return glyphs(self.map[text])
        self.misses.setdefault(text, where)
        return text

    def report(self):
        if LANG == "ja":
            return
        out = Path("build/untranslated_en.tsv")
        out.write_text("".join(f"# {w}\n{t}\t\n" for t, w in self.misses.items()), encoding="utf-8")
        print(f"i18n: 英語 訳 {len(self.hits)} 本・未訳 {len(self.misses)} 本（未訳の一覧 {out}）")


def glyphs(text):
    """英語の半角の「~」は、MSX の字では上線（‾）に化けるので、全角の「～」にする（シオンの書き癖の手がかりでもある）"""
    return text.replace("~", "～")


TABLE = Table()


def tr(text, where):
    return TABLE.tr(text, where)


def weekday(k):
    """曜日（0 = 月曜）。日付の欄に出す"""
    return ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"][k] if LANG == "en" else "月火水木金土日"[k]


def label(ja, en):
    """ツールが組み立てる文字列の、言語ごとの決まり文句"""
    return en if LANG == "en" else ja
