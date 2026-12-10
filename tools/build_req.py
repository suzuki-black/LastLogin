#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""依頼の種類・依頼の結果・突きつけの表（data/*.csv）を 1 つのバイト列にする（docs/REQUEST_FORMAT.md）。
tools/build_scn.py から呼ばれ、条件・効果・人物の番号・報告のメールの番号を共有する。

並び（リトルエンディアン。src/core/request.c と揃える）:
  [種類の数] {名前 u16, 頼む文 u16, 並ぶ条件 u16（0 = 常に）} × 種類
  [結果の行の数] {種類, 人物（0 = 誰でも）, 経路（0 = 何でも, 1 = チャット, 2 = メール, 3 = ささやき）, 条件 u16,
                   遅れの種類（0 = 次のリロード, 1 = 分, 2 = 次の夜）, 遅れ u16, 報告, 効果 u16} × 行
  [突きつけの行の数] {手がかり A, 手がかり B, 人物, 経路, 報告, 効果 u16} × 行
  [報告の数] {文書の番号} × 報告
  [断り] 人物 × 3 の報告の番号  [流す] 人物 × 1 の報告の番号
条件と効果は、このバイト列の先頭からの位置。報告の番号は 0xFF なら無し。
"""
import csv
import re
import sys
from pathlib import Path

VIA = {"*": 0, "chat": 1, "mail": 2, "whisper": 3}   # whisper の依頼は mail の行にも合う（src/core/request.c）
KINDS = {"DONE", "PARTIAL", "FAKE", "REFUSE", "BLUNDER", "MISSING"}
NONE = 0xFF
REPORT_MAX = int(re.search(r"#define\s+REPORT_MAX\s+(\d+)", open("src/config.h", encoding="utf-8").read()).group(1))   # src/config.h から（二重に持たない）


def die(msg):
    sys.exit(f"build_req: {msg}")


def rows(path):
    if not Path(path).exists():
        return []
    with open(path, encoding="utf-8") as f:
        return [r for r in csv.DictReader(f) if r[next(iter(r))] and not r[next(iter(r))].startswith("#")]


class ReqBuilder:
    def __init__(self, b, sj_text, reports):
        """reports: 報告のメールの名前 → (報告の番号, 文書の番号)（build_doc が振る）"""
        self.b, self.sj_text, self.reports = b, sj_text, reports
        self.types = {}
        self.tail = bytearray()            # 条件と効果を後ろに積む
        self.used_reports = set()

    def report(self, name, where):
        if name in ("-", ""):
            return NONE
        if name not in self.reports:
            die(f"{where}: 報告のメール '{name}' が data/doc/report.doc に無い")
        self.used_reports.add(name)
        return self.reports[name][0]

    def npc(self, name, where):
        return 0 if name == "*" else self.b.npc(name, where)

    def blob(self):
        types = rows("data/request_types.csv")
        results = rows("data/requests.csv")
        contra = rows("data/contra.csv")
        head = bytearray([len(types)])
        conds = []                          # (先頭からの位置を書く場所, バイト列)
        for k, t in enumerate(types):
            where = f"request_types.csv:{t['id']}"
            if t["id"] in self.types:
                die(f"{where}: 依頼の種類が重複")
            self.types[t["id"]] = k
            head += self.text(t["label"], where) + self.text(t["ask"], where)
            conds.append((len(head), self.b.cond(t["avail"], where) if t["avail"].strip() else b""))
            head += b"\0\0"
        head.append(len(results))
        for n, r in enumerate(results, 2):
            where = f"requests.csv:{n}"
            if r["req"] != "*" and r["req"] not in self.types:
                die(f"{where}: 依頼の種類 '{r['req']}' が request_types.csv に無い（* はどの依頼でも）")
            if r["kind"] not in KINDS:
                die(f"{where}: kind は {'/'.join(sorted(KINDS))}")
            dk, dv = self.delay(r["delay"], where)
            head += bytes([0xFF if r["req"] == "*" else self.types[r["req"]], self.npc(r["npc"], where), VIA[r["via"]]])
            conds.append((len(head), self.b.cond(r["cond"], where) if r["cond"].strip() not in ("", "*") else b""))
            head += b"\0\0" + bytes([dk]) + dv.to_bytes(2, "little") + bytes([self.report(r["report"], where)])
            conds.append((len(head), self.b.effects(r["effects"] if r["effects"] != "-" else "", where) + b"\xff"))
            head += b"\0\0"
        head.append(len(contra))
        for n, r in enumerate(contra, 2):
            where = f"contra.csv:{n}"
            head += bytes([self.b.clues.get(r["clue_a"], where), self.b.clues.get(r["clue_b"], where),
                           self.npc(r["npc"], where), VIA[r["via"]], self.report(r["report"], where)])
            conds.append((len(head), self.b.effects(r["effects"] if r["effects"] != "-" else "", where) + b"\xff"))
            head += b"\0\0"
        head += self.report_table()
        out = bytearray(head)
        for at, data in conds:
            if data:
                out[at:at + 2] = len(out).to_bytes(2, "little")
                out += data
        return bytes(out), results

    def report_table(self):
        by_index = sorted(self.reports.values())
        if len(by_index) > REPORT_MAX:
            die(f"報告のメールが {len(by_index)} 通で、セーブの欄（REPORT_MAX = {REPORT_MAX}, src/config.h）を超えた")
        out = bytearray([len(by_index)]) + bytes(doc for _ridx, doc in by_index)
        names = list(self.b.npcs)
        if not self.types:                  # 依頼の表がまだ無い（Phase 2 までの作り）: 断りも要らない
            return out + bytes([NONE] * (len(names) * 4))
        for who in names:                   # 断り 3 種と、突きつけを流す 1 種は全員ぶん要る
            for k in (1, 2, 3):
                out.append(self.report(f"R_REFUSE_{who}_{k}", "report.doc"))
        for who in names:
            out.append(self.report(f"R_SHRUG_{who}", "report.doc"))
        return out

    def text(self, s, where):
        return self.b.texts.add(self.sj_text(s.replace("{相手}", "\x03"), where)).to_bytes(2, "little")

    @staticmethod
    def delay(s, where):
        s = s.strip()
        if s == "0":
            return 0, 0
        m = re.fullmatch(r"\+(\d+)([mn])", s)
        if not m:
            die(f"{where}: delay は 0 / +30m / +1n")
        return (1 if m.group(2) == "m" else 2), int(m.group(1))
