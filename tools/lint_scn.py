#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""シナリオのフェアさの検査（仕様 §7.4, `make lint`）。`make` の後に走らせる（build/hints.txt を読む）。

  1. 依頼の結果のうち「断る・やったふり・へま・消える・半端」が起こりうる人物には、その性格を示す @hint が、
     依頼が始まる夜（REQUEST_NIGHT）より前に 2 つ以上あること（結果を乱数でなく性格で決めるので、性格を先に見せる）。
     その人物が初めて部屋に来るのが REQUEST_NIGHT 以降なら、初めて来た夜までの @hint を数える（まろん）。
     失踪中のシオンへの依頼は、なりすましている人が返事を書くので数えない。
     結果の種類と性格の対応は KIND_TRAITS（どれか 1 つの性格の手がかりが 2 つ以上あればよい）。
  2. 突きつけ（contra.csv）に使う手がかりは、依頼に頼らない経路（シナリオか、報告以外の文書）で手に入ること。
  3. 立てるだけで読まれないフラグ・読むだけで立たないフラグ・どこにも出ない手がかりが無いこと。
  4. 人物ごとの文体の決まり（npc.csv の pronoun / face）を、ほかの人物の一人称・顔文字で破っている発言は警告
     （なりすましの `chat X/Y` は除く。偽者は崩れるのが正しい）。
エラーがあれば 1 で終わる。警告だけなら 0。
"""
import csv
import re
import sys
from pathlib import Path

REQUEST_NIGHT = 5
KIND_TRAITS = {
    "REFUSE": {"COOP", "COURAGE", "PANIC"},
    "FAKE": {"LIAR"},
    "BLUNDER": {"REASON", "PANIC"},
    "MISSING": {"COURAGE", "REASON"},
    "PARTIAL": {"REASON", "CURIOSITY", "LIAR", "COURAGE", "PANIC", "COOP"},   # 見落とし・おびえ・誇張など理由はいろいろ
}
errors, warnings = [], []


def rows(path):
    if not Path(path).exists():
        return []
    with open(path, encoding="utf-8") as f:
        return [r for r in csv.DictReader(f) if r[next(iter(r))] and not r[next(iter(r))].startswith("#")]


def strip_comment(line):
    return line.split("#", 1)[0]


def scan_sources():
    """フラグを立てる・読む場所、手がかりを得る場所を集める"""
    sets, reads, clues = {}, {}, {}
    files = sorted(Path("data/scn").glob("*.scn")) + sorted(Path("data/doc").glob("*.doc"))
    for f in files:
        report = f.name == "report.doc"
        for ln, raw in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
            line = strip_comment(raw)
            where = f"{f}:{ln}"
            for m in re.finditer(r"\b(set|clr)\s+(F_\w+)", line):
                sets.setdefault(m.group(2), []).append(where)
            for m in re.finditer(r"\bclue\s+(C_\w+)", line):
                clues.setdefault(m.group(1), []).append(("report" if report else "story", where))
            cond = re.search(r"(?:@at\s+\S+\s+if\s+|^\s*if\s+)(.*)", line)
            if cond:
                for m in re.finditer(r"\b(F_\w+|C_\w+)", cond.group(1)):
                    reads.setdefault(m.group(1), []).append(where)
    for name in ("data/request_types.csv", "data/requests.csv", "data/contra.csv"):
        for n, r in enumerate(rows(name), 2):
            where = f"{name}:{n}"
            for col in ("avail", "cond"):
                for m in re.finditer(r"\b(F_\w+|C_\w+)", r.get(col) or ""):
                    reads.setdefault(m.group(1), []).append(where)
            for m in re.finditer(r"\b(set|clr)\s+(F_\w+)", r.get("effects") or ""):
                sets.setdefault(m.group(2), []).append(where)
            for m in re.finditer(r"\bclue\s+(C_\w+)", r.get("effects") or ""):
                clues.setdefault(m.group(1), []).append(("request", where))
            for col in ("clue_a", "clue_b"):
                if r.get(col):
                    reads.setdefault(r[col], []).append(where)
    return sets, reads, clues


def first_nights():
    """人物が初めて発言・入室する夜"""
    first = {}
    for f in sorted(Path("data/scn").glob("*.scn")):
        night = 0
        for raw in f.read_text(encoding="utf-8").splitlines():
            line = strip_comment(raw)
            m = re.match(r"\s*@night\s+(\d+)", line)
            if m:
                night = int(m.group(1))
            m = re.match(r"\s*(?:chat|enter|here)\s+(\w+)(?=[\s/])", line)
            if m and night:
                first.setdefault(m.group(1), night)
    return first


def check_hints():
    hints = {}
    path = Path("build/hints.txt")
    if not path.exists():
        errors.append("build/hints.txt が無い（make を先に）")
        return
    first = first_nights()
    for line in path.read_text(encoding="utf-8").splitlines():
        night, _who, npc, trait, _where = line.split("\t")
        limit = max(REQUEST_NIGHT, first.get(npc, 0) + 1)
        if int(night) < limit:
            hints.setdefault((npc, trait), 0)
            hints[(npc, trait)] += 1
    for n, r in enumerate(rows("data/requests.csv"), 2):
        traits = KIND_TRAITS.get(r["kind"])
        if not traits or r["npc"] in ("*", "SHION"):
            continue
        if r["req"] == "*" and "talked" in r["cond"]:   # 顔なじみでない人の断り（性格ではなく「まだ話していない」が理由。DECISIONS #67）
            continue
        best = max(hints.get((r["npc"], t), 0) for t in traits)
        if best < 2:
            errors.append(f"requests.csv:{n}: {r['npc']} の {r['kind']} に、第 {REQUEST_NIGHT} 夜より前の性格の手がかり"
                          f"（{'/'.join(sorted(traits))} の @hint）が 2 つ以上無い（{best}）")


def check_flags_and_clues(sets, reads, clues):
    for f in sorted(set(sets) - set(reads)):
        if not f.startswith(("F_N", "F_RPT")):          # 選択肢の記録（F_N1_ など）は後の夜や結末で使う見込み
            warnings.append(f"フラグ {f} は立てるだけで、どこでも読まれていない（{sets[f][0]}）")
    for f in sorted(x for x in reads if x.startswith("F_") and x not in sets):
        errors.append(f"フラグ {f} は読まれているのに、どこでも立たない（{reads[f][0]}）")
    for c in sorted(x for x in reads if x.startswith("C_") and x not in clues):
        errors.append(f"手がかり {c} は使われているのに、どこでも得られない（{reads[c][0]}）")
    for n, r in enumerate(rows("data/contra.csv"), 2):
        for col in ("clue_a", "clue_b"):
            got = clues.get(r[col], [])
            if not any(kind == "story" for kind, _w in got):
                errors.append(f"contra.csv:{n}: {r[col]} を依頼に頼らずに得る経路が無い（シナリオか、報告以外の文書に置く）")


def check_style():
    npcs = rows("data/npc.csv")
    marks = {r["id"]: {x for x in (r["pronoun"], r["face"]) if x and x != "-"} for r in npcs}
    for f in sorted(Path("data/scn").glob("*.scn")):
        for ln, raw in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
            m = re.match(r"\s*chat\s+(\w+)(/\w+)?\s+(.*)", strip_comment(raw))
            if not m or m.group(2) or m.group(1) not in marks:
                continue
            text = re.sub(r"@hint\([^)]*\)", "", m.group(3))
            for other, ms in marks.items():
                if other == m.group(1):
                    continue
                for x in ms - marks[m.group(1)]:
                    if len(x) >= 2 and x in text:
                        warnings.append(f"{f}:{ln}: {m.group(1)} の発言に {other} の「{x}」")


def check_differs():
    """同じ依頼を別の人物に頼むと違う結果になる種類が 3 つ以上（Phase 3 の受け入れ）"""
    kinds = {}
    for r in rows("data/requests.csv"):
        if r["npc"] != "*":
            kinds.setdefault(r["req"], {}).setdefault(r["npc"], set()).add(r["kind"])
    differ = sorted(t for t, by in kinds.items() if len({frozenset(v) for v in by.values()}) >= 2)
    print(f"人によって結果が違う依頼: {len(differ)} 種（{' '.join(differ)}）")
    if len(differ) < 3:
        errors.append(f"人によって結果が違う依頼が {len(differ)} 種しか無い（3 種以上にする）")


def main():
    check_differs()
    sets, reads, clues = scan_sources()
    check_hints()
    check_flags_and_clues(sets, reads, clues)
    check_style()
    for w in warnings:
        print(f"警告: {w}")
    for e in errors:
        print(f"エラー: {e}")
    print(f"lint_scn: エラー {len(errors)}・警告 {len(warnings)}")
    sys.exit(1 if errors else 0)


if __name__ == "__main__":
    main()
