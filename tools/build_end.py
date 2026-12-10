#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""結末の表（data/ending.txt）を 1 つのバイト列にする（仕様 §9, docs/ENDING_FORMAT.md）。
tools/build_scn.py から呼ばれ、条件・文字列・人物の番号を共有する。

並び（リトルエンディアン。src/core/ending.c と揃える）:
  [結末の数] {条件 u16, 行の列 u16} × 結末
  [強い証拠の数] {手がかり} × 数
  どの結末の後にも出す行の列 u16、スタッフロールの行の列 u16
  行の列: [行の数 u16] {条件 u16（0 = いつも）, 文字列 u16（0 = 空き行）, 形} × 行
    形: 0 = ふつう / 1 = 見出し（黄）/ 2 = 改ページ
条件と行の列は、このバイト列の先頭からの位置。

提出の答えは、カウンタ N_V1〜N_V4・N_VTO・N_VSTRONG・N_VEV に入る（src/ui/verdict.c が書く）。
条件では v1 v2 v3 v4 to strong ev と書ける（count(N_V1) などに読み替える）。値の名前は VALUES。
"""
import re
import sys
from pathlib import Path

VARS = {"v1": "N_V1", "v2": "N_V2", "v3": "N_V3", "v4": "N_V4", "to": "N_VTO", "strong": "N_VSTRONG", "ev": "N_VEV",
        "e1": "N_VE1", "e2": "N_VE2", "e3": "N_VE3"}
# src/core/ending.h と揃える。人物は npc.csv の番号（SHION = シオン本人）
VALUES = {"OUTSIDER": 9, "NOBODY": 9, "EVENT": 1, "ACCIDENT": 2, "VANISH": 3, "STAGED": 4,
          "ALL": 9, "ONLY": 10, "NOONE": 11}
STYLE = {"": 0, "*": 1}
END_COLS = 58               # src/ui/ending.c の 1 行（3 桁目から）
NONE = 0


def die(msg):
    sys.exit(f"build_end: {msg}")


class EndBuilder:
    def __init__(self, b, sj_text, wrap):
        self.b, self.sj_text, self.wrap = b, sj_text, wrap
        for v in VARS.values():                 # 書いていなくても番号を持たせる（verdict.c が使う）
            b.counters.get(v, "build_end")

    def cond(self, src, where):
        def one(m):
            name, op, val = m.group(1), m.group(2), m.group(3)
            if val in VALUES:
                num = VALUES[val]
            elif val.isdigit():
                num = int(val)
            else:
                num = self.b.npc(val, where)
            return f"count({VARS[name]}) {op} {num}"
        src = re.sub(r"\b(" + "|".join(VARS) + r")\s*(==|!=|>=|<=|>|<)\s*(\w+)", one, src)
        return self.b.cond(src, where)

    def parse(self, path):
        self.strong, self.endings, self.sections = [], [], {"after": [], "roll": []}
        cur = None
        for ln, raw in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
            where = f"{path}:{ln}"
            line = raw.split("#", 1)[0].rstrip()
            if not line.strip():
                continue
            s = line.strip()
            if s.startswith("@strong"):
                self.strong += [self.b.clues.get(c, where) for c in s.split()[1:]]
                continue
            m = re.fullmatch(r"@ending\s+(\w+)\s*(?:if\s+(.+))?", s)
            if m:
                cur = []
                self.endings.append((m.group(1), m.group(2), cur, where))
                continue
            if s in ("@after", "@roll"):
                cur = self.sections[s[1:]]
                continue
            if cur is None:
                die(f"{where}: 行は @ending / @after / @roll の後に書く")
            cur.append((s, where))
        if len(self.endings) != 8:                      # 仕様 §9 の 7 つ＋第 1 夜に黙って去る結末（DECISIONS #67）
            die(f"{path}: 結末は 8 つ（いま {len(self.endings)}）")
        if self.endings[-1][1]:
            die(f"{path}: 最後の結末は条件なし（どれにも当たらないときの受け皿）")

    def lines(self, items, out):
        """行の列を out の後ろに置いて、その位置を返す"""
        rows = []
        for s, where in items:
            cond = 0
            if s.startswith("?("):                  # ?(条件) 本文。条件の中の括弧を数えて閉じを探す
                depth, k = 0, 1
                while k < len(s):
                    depth += {"(": 1, ")": -1}.get(s[k], 0)
                    if depth == 0:
                        break
                    k += 1
                if depth:
                    die(f"{where}: ?( の閉じ括弧が無い")
                cond = self.cond(s[2:k], where)
                s = s[k + 1:].strip()
            if s == "----":
                rows.append((cond, 0, 2))
                continue
            if s == ".":
                rows.append((cond, 0, 0))
                continue
            style = STYLE["*"] if s.startswith("*") else 0
            sj = self.sj_text(s.lstrip("*").strip(), where)
            for part in self.wrap(sj, END_COLS, where):
                rows.append((cond, self.b.texts.add(part), style))
        conds = []
        for c, _t, _s in rows:
            conds.append(len(out) if c else 0)
            if c:
                out += c
        pos = len(out)
        out += len(rows).to_bytes(2, "little")
        for (_c, t, st), co in zip(rows, conds):
            out += co.to_bytes(2, "little") + t.to_bytes(2, "little") + bytes([st])
        return pos

    def blob(self, path="data/ending.txt"):
        if not Path(path).exists():
            out = bytearray([0, 0, 0, 0, 0, 0])
            return bytes(out), []
        self.parse(path)
        n = len(self.endings)
        head = 1 + 4 * n + 1 + len(self.strong) + 4
        out = bytearray(head)
        out[0] = n
        names = []
        for k, (name, cond, items, where) in enumerate(self.endings):
            coff = 0
            if cond:
                coff = len(out)
                out += self.cond(cond, where)
            loff = self.lines(items, out)
            out[1 + 4 * k:5 + 4 * k] = coff.to_bytes(2, "little") + loff.to_bytes(2, "little")
            names.append(name)
        p = 1 + 4 * n
        out[p] = len(self.strong)
        out[p + 1:p + 1 + len(self.strong)] = bytes(self.strong)
        p += 1 + len(self.strong)
        out[p:p + 2] = self.lines(self.sections["after"], out).to_bytes(2, "little")
        out[p + 2:p + 4] = self.lines(self.sections["roll"], out).to_bytes(2, "little")
        return bytes(out), names
