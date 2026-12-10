#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""シナリオの条件式と効果の読み取り（tools/build_scn.py の Builder が使う）。
条件は逆ポーランドのバイト列にし（src/core/scn_cond.c が評価する）、効果は実行器の命令の列にする。"""
import re
import sys

COND = {"FLAG": 1, "NOT": 2, "AND": 3, "OR": 4, "COUNT": 5, "CONST": 6, "CLUE": 7, "TRUST": 8, "GONE": 15,
        "TALKED": 16, "GE": 9, "LT": 10, "EQ": 11, "NE": 12, "GT": 13, "LE": 14, "END": 0xFF}
OP = {"SET": 4, "CLR": 5, "CLUE": 6, "TRUST": 7, "COUNT": 8, "GONE": 17, "PANIC": 18}
TARGET = 0          # 依頼の表の trust>=6 の「頼んだ相手」（src/core/scn_cond.c が g_req_target に読み替える）


def die(msg):
    sys.exit(f"build_scn: {msg}")


class ExprMixin:
    # ---- 条件 ----
    def cond(self, src, where):
        src = re.sub(r"\btrust\s*(?=[<>=!])", "trust(*)", src)      # 依頼の表: trust>=6 は頼んだ相手の信頼度
        toks = re.findall(r"\(|\)|!=|==|>=|<=|>|<|&&|\|\||!|[A-Za-z_]\w*\([^)]*\)|[A-Za-z_]\w*|-?\d+", src)
        if "".join(toks) != re.sub(r"\s+", "", src):
            die(f"{where}: 条件 '{src}' を読めない")
        pos = [0]
        out = bytearray()

        def peek():
            return toks[pos[0]] if pos[0] < len(toks) else None

        def take():
            pos[0] += 1
            return toks[pos[0] - 1]

        def atom():
            t = take()
            if t == "(":
                expr()
                if take() != ")":
                    die(f"{where}: ) が無い")
            elif t == "!":
                atom()
                out.append(COND["NOT"])
            elif t.startswith("F_"):
                out.extend(bytes([COND["FLAG"], self.flags.get(t, where)]))
            elif t.startswith("C_"):
                out.extend(bytes([COND["CLUE"], self.clues.get(t, where)]))
            elif t == "talked":                                       # 主人公が発言した回数（顔なじみの度合い）
                out.append(COND["TALKED"])
                op = take()
                names = {">=": "GE", "<": "LT", "==": "EQ", "!=": "NE", ">": "GT", "<=": "LE"}
                if op not in names:
                    die(f"{where}: talked の後は比べる記号")
                out.extend(bytes([COND["CONST"], int(take()) & 255, COND[names[op]]]))
            elif re.fullmatch(r"gone\(\w+\)", t or ""):
                out.extend(bytes([COND["GONE"], self.npc(t[5:-1], where)]))
            else:
                m = re.fullmatch(r"(trust|count)\((\w+|\*)\)", t or "")
                if not m:
                    die(f"{where}: 条件の '{t}' を読めない")
                if m.group(1) == "trust":
                    tgt = TARGET if m.group(2) == "*" else self.npc(m.group(2), where)
                    out.extend(bytes([COND["TRUST"], tgt]))
                else:
                    out.extend(bytes([COND["COUNT"], self.counters.get(m.group(2), where)]))
                op = take()
                names = {">=": "GE", "<": "LT", "==": "EQ", "!=": "NE", ">": "GT", "<=": "LE"}
                if op not in names:
                    die(f"{where}: {t} の後は比べる記号")
                out.extend(bytes([COND["CONST"], int(take()) & 255, COND[names[op]]]))

        def conj():
            atom()
            while peek() == "&&":
                take()
                atom()
                out.append(COND["AND"])

        def expr():
            conj()
            while peek() == "||":
                take()
                conj()
                out.append(COND["OR"])

        expr()
        if peek() is not None:
            die(f"{where}: 条件の後ろに '{peek()}' が余っている")
        out.append(COND["END"])
        return bytes(out)

    # ---- 効果（選んだとき・黙っていたとき・本文の中） ----
    def effects(self, src, where):
        out = bytearray()
        pat = re.compile(r"\s*(?:(set|clr|clue)\s+(\w+)|(trust|count|panic)\(\s*(\w+)\s*,\s*([+-]\d+)\s*\)|gone\(\s*(\w+)\s*\))\s*;?")
        pos = 0
        while pos < len(src.rstrip()):
            m = pat.match(src, pos)
            if not m:
                die(f"{where}: 効果 '{src[pos:].strip()}' を読めない")
            if m.group(6):
                out += bytes([OP["GONE"], self.npc(m.group(6), where)])
            elif m.group(1):
                ids = self.clues if m.group(1) == "clue" else self.flags
                out += bytes([OP[m.group(1).upper()], ids.get(m.group(2), where)])
            else:
                kind = m.group(3)
                tgt = self.npc(m.group(4), where) if kind in ("trust", "panic") else self.counters.get(m.group(4), where)
                out += bytes([OP[kind.upper()], tgt, int(m.group(5)) & 255])
            pos = m.end()
        return bytes(out)

