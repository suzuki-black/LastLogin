#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""シナリオ（data/scn/*.scn）と人物（data/npc.csv）をバイトコードと文字列のページにする（仕様 §6）。

    build_scn.py <out scn_ids.h> <SCN の最大ページ数> <文字列のページの数（画面の文言と合わせて）>

書式（1 行 1 命令、UTF-8。# から行末はコメント。行頭の空白は無視。本文の中の # は ＃ と書く）:
    @night 1 1998-11-20       夜の区切り。最初の夜は日付、それ以降は「+3d」（前の夜から何日後）か日付
    @end 25:30                切断の時刻（既定 26:00）
    @dial normal|busy|slow    その夜の接続の演出（仕様 §4.3）
    @at 23:10 [if 条件]       ここから次の @at までが 1 つの出来事。その時刻を過ぎて最初のリロードで、条件を見て出す
    chat 話者 本文            発言（話者は npc.csv の id）。本文の {あなた} はプレイヤーのハンドル
                              行末の @hint(話者, 性格) は lint 用の印（画面には出ない。仕様 §7.4）
    sys 本文                  入室・退室以外のシステムの行
    enter 話者 / leave 話者   入退室（入室者一覧と「〜さんが入室しました」の行）
    here 話者                 最初からいる（入室者一覧に入れるだけで、行は出さない）
    set F_x / clr F_x / clue C_x / trust 話者 +1 / count N_x +1
    bgm 名前 / bgm off / pcm 名前 / host on|off
    choice until 23:20        自分の発言を選ぶ（次の行から > の行が 2〜4 個、- の行が 0〜1 個）
      > 本文 -> 効果 …        選んだときの効果（set F_x  clr F_x  clue C_x  trust(話者,±n)  count(N_x,±n)）
          chat 話者 返事      > より深く字下げした行は、その選択肢の返事（自分の発言の次のリロードで出る）
      - -> 効果 …             選ばずに until を過ぎたとき（黙っていた）の効果と返事
条件: ! && || ( ) F_x C_x  trust(話者) >= n  count(N_x) < n（比べるのは >= <= > < == !=）

出力: build/scn{n}.bin（SCN のページ）、build/text{k}.dat（文字列のページ。画面の文言の後ろから）、
      src/data/scn_ids.h（F_/C_/N_/NPC_ の番号、夜の数、文字列のページの先頭）、build/hints.txt（lint 用）
作中の日付はすべてここで 1 つの暦から計算する（仕様 §3: 手で書かない）。
"""
import csv
import datetime
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_data import encode, width, pack, PAGE_BODY  # noqa: E402

TEXT_COLS = 57            # 時刻（58 桁目から）の手前まで
HANDLE_COLS = 8           # {あなた} の幅
NIGHT_DEFAULT_END = 26 * 60
OP = {"SAY": 1, "CONT": 2, "SYS": 3, "SET": 4, "CLR": 5, "CLUE": 6, "TRUST": 7, "COUNT": 8,
      "ENTER": 9, "LEAVE": 10, "BGM": 11, "PCM": 12, "HOST": 13, "CHOICE": 14, "END": 0xFF}
COND = {"FLAG": 1, "NOT": 2, "AND": 3, "OR": 4, "COUNT": 5, "CONST": 6, "CLUE": 7, "TRUST": 8,
        "GE": 9, "LT": 10, "EQ": 11, "NE": 12, "GT": 13, "LE": 14, "END": 0xFF}
DIAL = {"normal": 0, "busy": 1, "slow": 2, "fast": 3}
NO_HANG = set("、。，．」』）〕］｝〉》！？!?)]}ー～…・ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ")
FLAG_MAX, CLUE_MAX, COUNTER_MAX, NPC_MAX = 256, 128, 32, 8


def die(msg):
    sys.exit(f"build_scn: {msg}")


class Ids:
    """F_/C_/N_ の名前に番号を振る（出てきた順）"""

    def __init__(self, prefix, limit):
        self.prefix, self.limit, self.names = prefix, limit, {}

    def get(self, name, where):
        if not name.startswith(self.prefix):
            die(f"{where}: '{name}' は {self.prefix} で始める")
        if name not in self.names:
            if len(self.names) >= self.limit:
                die(f"{where}: {self.prefix} が {self.limit} 個を超えた")
            self.names[name] = len(self.names)
        return self.names[name]


class Texts:
    """シナリオの文字列。同じ文字列は 1 つにまとめる"""

    def __init__(self):
        self.list, self.index = [], {}

    def add(self, sj):
        if sj not in self.index:
            self.index[sj] = len(self.list)
            self.list.append(sj)
        return 0x8000 | self.index[sj]       # 上位ビット = シナリオの文字列（sys/text.c）


def load_npcs(path):
    npcs = {}
    with open(path, encoding="utf-8") as f:
        for row in csv.DictReader(f):
            if not row["id"] or row["id"].startswith("#"):
                continue
            npcs[row["id"]] = row
    if not 0 < len(npcs) <= NPC_MAX:
        die(f"{path}: 人物は 1〜{NPC_MAX} 人")
    return npcs


def load_defines(path, prefix):
    out = {}
    for m in re.finditer(rf"#define {prefix}(\w+) (\d+)", Path(path).read_text(encoding="utf-8")):
        out[m.group(1)] = int(m.group(2))
    return out


def sj_text(text, where):
    """本文を Shift-JIS に。{あなた} はハンドルの印 01h"""
    parts = text.split("{あなた}")
    out = b"\x01".join(encode(p, where) for p in parts)
    return out


def sj_width(sj):
    return width(sj.replace(b"\x01", b"")) + sj.count(b"\x01") * HANDLE_COLS


def chars(sj):
    """Shift-JIS を 1 字ずつに分ける"""
    i, out = 0, []
    while i < len(sj):
        lead = 0x81 <= sj[i] <= 0x9F or 0xE0 <= sj[i] <= 0xFC
        n = 2 if lead else 1
        out.append(sj[i:i + n])
        i += n
    return out


def wrap(sj, limit, where):
    """limit 桁で折り返す。半角英数字の語（Performa など）は途中で切らず、行頭に句読点・閉じ括弧が来ないよう 1 字前で折る"""
    rows, cur = [], []
    for c in chars(sj):
        if sj_width(b"".join(cur + [c])) > limit:
            k = len(cur)
            while k > 0 and len(cur[k - 1]) == 1 and cur[k - 1].isalnum() and c.isalnum():
                k -= 1                                     # 語の頭まで戻る
            if 0 < k < len(cur):
                rows.append(b"".join(cur[:k]))
                cur = cur[k:]
            elif cur and c.decode("cp932", "replace") in NO_HANG and len(cur) > 1:
                carry = cur.pop()
                rows.append(b"".join(cur))
                cur = [carry]
            else:
                rows.append(b"".join(cur))
                cur = []
        cur.append(c)
    if cur:
        rows.append(b"".join(cur))
    if len(rows) > 4:
        die(f"{where}: 4 行に入らない。発言を分ける")
    return rows


def clock(s, where):
    m = re.fullmatch(r"(\d{1,2}):(\d\d)", s)
    if not m or int(m.group(2)) >= 60 or not 20 <= int(m.group(1)) <= 29:
        die(f"{where}: 時刻 '{s}' は 20:00〜29:59（24 時を過ぎたら 24:10 のように書く）")
    return int(m.group(1)) * 60 + int(m.group(2))


class Night:
    def __init__(self, no, date):
        self.no, self.date = no, date
        self.end, self.dial, self.bgm = NIGHT_DEFAULT_END, 0, 0
        self.blocks = []            # (時刻, 条件のバイト列, 本文の命令の列)


class Builder:
    def __init__(self, npcs, bgm, pcm):
        self.npcs = npcs
        self.npc_no = {k: i + 1 for i, k in enumerate(npcs)}    # 0 = プレイヤー
        self.bgm, self.pcm = bgm, pcm
        self.flags, self.clues, self.counters = Ids("F_", FLAG_MAX), Ids("C_", CLUE_MAX), Ids("N_", COUNTER_MAX)
        self.texts = Texts()
        self.nights = []
        self.hints = []
        self.npc_name_ids = [self.texts.add(sj_text(r["handle"], "npc.csv")) for r in npcs.values()]

    # ---- 条件 ----
    def cond(self, src, where):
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
            else:
                m = re.fullmatch(r"(trust|count)\((\w+)\)", t or "")
                if not m:
                    die(f"{where}: 条件の '{t}' を読めない")
                if m.group(1) == "trust":
                    out.extend(bytes([COND["TRUST"], self.npc(m.group(2), where)]))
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

    def npc(self, name, where):
        if name not in self.npc_no:
            die(f"{where}: 人物 '{name}' は npc.csv に無い")
        return self.npc_no[name]

    # ---- 効果（選んだとき・黙っていたとき・本文の中） ----
    def effects(self, src, where):
        out = bytearray()
        pat = re.compile(r"\s*(?:(set|clr|clue)\s+(\w+)|(trust|count)\(\s*(\w+)\s*,\s*([+-]\d+)\s*\))\s*;?")
        pos = 0
        while pos < len(src.rstrip()):
            m = pat.match(src, pos)
            if not m:
                die(f"{where}: 効果 '{src[pos:].strip()}' を読めない")
            if m.group(1):
                ids = self.clues if m.group(1) == "clue" else self.flags
                out += bytes([OP[m.group(1).upper()], ids.get(m.group(2), where)])
            else:
                kind = m.group(3)
                tgt = self.npc(m.group(4), where) if kind == "trust" else self.counters.get(m.group(4), where)
                out += bytes([OP[kind.upper()], tgt, int(m.group(5)) & 255])
            pos = m.end()
        return bytes(out)

    # ---- 1 行の命令 ----
    def say(self, who, text, where):
        hint = re.search(r"@hint\(\s*(\w+)\s*,\s*(\w+)\s*\)\s*$", text)
        if hint:
            text = text[:hint.start()].rstrip()
            self.hints.append((self.cur_night.no, who, hint.group(1), hint.group(2).upper(), where))
        spk = self.npc(who, where)
        namew = width(encode(self.npcs[who]["handle"], where)) + 2
        rows = wrap(sj_text(text, where), TEXT_COLS - 1 - namew, where)
        out = bytearray()
        for k, r in enumerate(rows):
            tid = self.texts.add(r)
            out += bytes([OP["SAY"], spk]) if k == 0 else bytes([OP["CONT"]])
            out += tid.to_bytes(2, "little")
        return out

    def command(self, word, rest, where):
        if word == "chat":
            m = re.match(r"(\S+)\s+(.+)", rest)
            if not m:
                die(f"{where}: chat 話者 本文")
            return self.say(m.group(1), m.group(2), where)
        if word == "sys":
            rows = wrap(sj_text(rest, where), TEXT_COLS - 3, where)
            return b"".join(bytes([OP["SYS"]]) + self.texts.add(r).to_bytes(2, "little") for r in rows)
        if word in ("enter", "leave"):
            return bytes([OP[word.upper()], self.npc(rest.strip(), where)])
        if word == "here":
            return bytes([OP["ENTER"], 0x80 | self.npc(rest.strip(), where)])
        if word in ("set", "clr", "clue", "trust", "count"):
            m = re.fullmatch(r"(\w+)\s+([+-]\d+)", rest.strip())
            if word in ("trust", "count"):
                if not m:
                    die(f"{where}: {word} 名前 +n")
                return self.effects(f"{word}({m.group(1)},{m.group(2)})", where)
            return self.effects(f"{word} {rest.strip()}", where)
        if word == "bgm":
            name = rest.strip().upper()
            if name != "OFF" and name not in self.bgm:
                die(f"{where}: 曲 '{name}' が data/bgm に無い")
            return bytes([OP["BGM"], 0 if name == "OFF" else self.bgm[name]])
        if word == "pcm":
            name = rest.strip().upper()
            if name not in self.pcm:
                die(f"{where}: PCM '{name}' が data/pcm に無い")
            return bytes([OP["PCM"], self.pcm[name]])
        if word == "host":
            return bytes([OP["HOST"], 1 if rest.strip() == "on" else 0])
        die(f"{where}: 知らない命令 '{word}'")

    # ---- 選択肢 ----
    def choice(self, until, opts, silent, where):
        """opts = [(本文, 効果, 場所, 返事の命令の列)], silent = (効果, 返事の命令の列)"""
        if not 2 <= len(opts) <= 4:
            die(f"{where}: 選択肢は 2〜4 個")
        head = bytearray([OP["CHOICE"]]) + until.to_bytes(2, "little") + bytes([len(opts)])
        tails = []
        for text, eff, w, replies in opts:
            sj = sj_text(text, w)
            if sj_width(sj) > TEXT_COLS - 1 - (HANDLE_COLS + 2):
                die(f"{w}: 自分の発言は 1 行（{TEXT_COLS - 1 - HANDLE_COLS - 2} 桁）に収める")
            tails.append((self.texts.add(sj), self.effects(eff, w) + b"".join(replies)))
        tails.append((0, self.effects(silent[0], where) + b"".join(silent[1])))
        return head, tails

    # ---- ファイル ----
    def parse(self, path):
        lines = Path(path).read_text(encoding="utf-8").splitlines()
        block, choice = None, None
        for ln, raw in enumerate(lines, 1):
            where = f"{path}:{ln}"
            line = raw.split("#", 1)[0].rstrip()
            if not line.strip():
                continue
            s = line.strip()
            indent = len(line) - len(line.lstrip())
            if choice is not None and indent > choice["indent"]:
                self.choice_line(choice, s, indent, where)
                continue
            if choice is not None:
                self.end_choice(block, choice)
                choice = None
            if s.startswith("@"):
                block = self.directive(s, where, block)
                continue
            if block is None:
                die(f"{where}: 命令は @at の後に書く")
            word, _, rest = s.partition(" ")
            if word == "choice":
                m = re.fullmatch(r"until\s+(\S+)", rest.strip())
                if not m:
                    die(f"{where}: choice until 23:20")
                choice = {"until": clock(m.group(1), where), "opts": [], "silent": None, "where": where,
                          "indent": indent, "cur": None}
                continue
            block[2].append(self.command(word, rest.strip(), where))
        if choice is not None:
            self.end_choice(block, choice)

    def choice_line(self, c, s, indent, where):
        """選択肢の中の 1 行: > / - の行か、それより深い字下げの返事"""
        if s[:1] in (">", "-") and (c["cur"] is None or indent <= c["cur"]["indent"]):
            m = re.fullmatch(r"([>-])\s*(.*?)\s*(?:->\s*(.*))?", s)
            item = {"indent": indent, "eff": m.group(3) or "", "replies": [], "where": where}
            if m.group(1) == ">":
                item["text"] = m.group(2)
                c["opts"].append(item)
            else:
                if c["silent"] is not None:
                    die(f"{where}: - の行は 1 つだけ")
                c["silent"] = item
            c["cur"] = item
            return
        if c["cur"] is None or indent <= c["cur"]["indent"]:
            die(f"{where}: 選択肢の返事は > / - の行より深く字下げする")
        word, _, rest = s.partition(" ")
        c["cur"]["replies"].append(self.command(word, rest.strip(), where))

    def end_choice(self, block, c):
        if c["until"] <= block[0]:
            die(f"{c['where']}: until は出来事の時刻より後")
        opts = [(o["text"], o["eff"], o["where"], o["replies"]) for o in c["opts"]]
        sil = c["silent"] or {"eff": "", "replies": []}
        block[2].append(self.choice(c["until"], opts, (sil["eff"], sil["replies"]), c["where"]))

    def directive(self, s, where, block):
        word, _, rest = s.partition(" ")
        rest = rest.strip()
        if word == "@night":
            m = re.fullmatch(r"(\d+)\s+(\+(\d+)d|\d{4}-\d\d-\d\d)", rest)
            if not m:
                die(f"{where}: @night 番号 日付（1998-11-20）か +3d")
            no = int(m.group(1))
            if no != len(self.nights) + 1:
                die(f"{where}: 夜は 1 から順に（{len(self.nights) + 1} のはず）")
            if m.group(3):
                if not self.nights:
                    die(f"{where}: 最初の夜は日付で書く")
                date = self.nights[-1].date + datetime.timedelta(days=int(m.group(3)))
            else:
                date = datetime.date.fromisoformat(m.group(2))
            if self.nights and date <= self.nights[-1].date:
                die(f"{where}: 日付が前の夜より前（暦が逆行）")
            self.cur_night = Night(no, date)
            self.nights.append(self.cur_night)
            return None
        n = getattr(self, "cur_night", None)
        if n is None:
            die(f"{where}: 先に @night")
        if word == "@end":
            n.end = clock(rest, where)
        elif word == "@dial":
            if rest not in DIAL:
                die(f"{where}: @dial は {'/'.join(DIAL)}")
            n.dial = DIAL[rest]
        elif word == "@bgm":
            name = rest.upper()
            if name not in self.bgm:
                die(f"{where}: 曲 '{name}' が無い")
            n.bgm = self.bgm[name]
        elif word == "@at":
            m = re.fullmatch(r"(\S+)(?:\s+if\s+(.+))?", rest)
            t = clock(m.group(1), where)
            if n.blocks and t < n.blocks[-1][0]:
                die(f"{where}: @at の時刻が前の出来事より前")
            if t < 23 * 60 or t >= n.end:
                die(f"{where}: 出来事は 23:00 から切断の時刻（@end）の前まで")
            block = (t, self.cond(m.group(2), where) if m.group(2) else b"", [])
            n.blocks.append(block)
            return block
        else:
            die(f"{where}: 知らない指定 '{word}'")
        return block

    # ---- 1 夜を組み立てる ----
    def night_blob(self, n):
        if len(n.blocks) > 128:
            die(f"夜 {n.no}: 出来事が 128 個を超えた（fired のビット数）")
        nchoices = sum(1 for b in n.blocks for c in b[2] if isinstance(c, tuple))
        if nchoices > 16:
            die(f"夜 {n.no}: 選択肢が 16 個を超えた")
        head = bytearray([len(n.blocks)]) + n.end.to_bytes(2, "little")
        head += bytes([n.dial, n.bgm, n.date.year - 1900, n.date.month, n.date.day, n.date.weekday()])
        table_at = len(head)
        body = bytearray(b"\0" * (6 * len(n.blocks)))
        blob = head + body
        for k, (t, cond, cmds) in enumerate(n.blocks):
            coff = 0
            if cond:
                coff = len(blob)
                blob += cond
            boff = len(blob)
            later = []
            for c in cmds:
                if isinstance(c, tuple):
                    h, tails = c
                    blob += h
                    later.append((len(blob), tails))
                    blob += b"\0" * (2 * (len(tails) - 1) + 2 * len(tails))
                else:
                    blob += c
            blob.append(OP["END"])
            for at, tails in later:          # 選択肢の効果は本文の後ろに置き、位置を埋める
                p = at
                for k2, (tid, eff) in enumerate(tails):
                    if k2 < len(tails) - 1:
                        blob[p:p + 2] = tid.to_bytes(2, "little")
                        p += 2
                    blob[p:p + 2] = len(blob).to_bytes(2, "little")
                    p += 2
                    blob += eff + bytes([OP["END"]])
            e = table_at + 6 * k
            blob[e:e + 6] = t.to_bytes(2, "little") + coff.to_bytes(2, "little") + boff.to_bytes(2, "little")
        if len(blob) > PAGE_BODY:
            die(f"夜 {n.no}: {len(blob)} B で 1 ページに入らない")
        return bytes(blob)


def main(out_h, max_pages, text_pages):
    npcs = load_npcs("data/npc.csv")
    b = Builder(npcs, load_defines("src/data/bgm_data.h", "BGM_"), load_defines("src/data/pcm_data.h", "PCM_"))
    files = sorted(Path("data/scn").glob("*.scn"))
    if not files:
        die("data/scn に .scn が無い")
    for f in files:
        b.parse(f)
    blobs = [b.night_blob(n) for n in b.nights]
    pages = [bytearray([len(blobs)]) + bytearray(3 * len(blobs))]
    for k, blob in enumerate(blobs):
        if len(pages[-1]) + len(blob) > PAGE_BODY:
            pages.append(bytearray())
        pos = len(pages[-1])
        pages[0][1 + 3 * k:4 + 3 * k] = bytes([len(pages) - 1, pos & 255, pos >> 8])
        pages[-1] += blob
    if len(pages) > max_pages:
        die(f"シナリオが {len(pages)} ページで、割り当ての {max_pages} ページに入らない")
    for old in Path("build").glob("scn[0-9]*.bin"):
        old.unlink()
    for i, pg in enumerate(pages):
        Path(f"build/scn{i}.bin").write_bytes(bytes(pg))
    ui_pages = int(Path("build/text_ui_pages.txt").read_text())
    for old in Path("build").glob("text[0-9]*.dat"):
        if int(old.stem[4:]) >= ui_pages:
            old.unlink()
    tpages = pack(b.texts.list, text_pages - ui_pages)
    for i, pg in enumerate(tpages):
        Path(f"build/text{ui_pages + i}.dat").write_bytes(bytes(pg))
    write_header(out_h, b, npcs, ui_pages)
    Path("build/hints.txt").write_text("".join(f"{n}\t{w}\t{a}\t{p}\t{where}\n" for n, w, a, p, where in b.hints),
                                       encoding="utf-8")
    print(f"build_scn: {len(b.nights)} 夜, 出来事 {sum(len(n.blocks) for n in b.nights)}, "
          f"文字列 {len(b.texts.list)} 本 = {len(tpages)} ページ, バイトコード {sum(len(p) for p in pages)} B = "
          f"{len(pages)} / {max_pages} ページ, フラグ {len(b.flags.names)} / 手がかり {len(b.clues.names)}")


def write_header(out_h, b, npcs, ui_pages):
    lines = ["/* scn_ids.h — tools/build_scn.py の生成物（data/scn, data/npc.csv）。手で編集しない */",
             "#ifndef DATA_SCN_IDS_H", "#define DATA_SCN_IDS_H",
             f"#define SCN_TEXT_PAGE {ui_pages}       /* シナリオの文字列の目次のページ（TEXT0 から） */",
             f"#define NIGHT_COUNT {len(b.nights)}", f"#define NPC_COUNT {len(npcs)}"]
    lines += [f"#define NPC_{k} {b.npc_no[k]}" for k in npcs]
    lines += [f"#define {k} {v}" for k, v in b.flags.names.items()]
    lines += [f"#define {k} {v}" for k, v in b.clues.names.items()]
    lines += [f"#define {k} {v}" for k, v in b.counters.names.items()]
    lines.append("/* 人物の名前（文字列の id）と名前の色。添字は NPC_x - 1 */")
    lines.append("#define NPC_NAME_IDS " + ", ".join(f"0x{t:04X}" for t in b.npc_name_ids))
    lines.append("#define NPC_COLORS " + ", ".join(r["color"] for r in npcs.values()))
    lines.append("#define NPC_TRUST0 " + ", ".join(r["trust"] for r in npcs.values()))
    lines += ["#endif", ""]
    text = "\n".join(lines)
    p = Path(out_h)
    if not p.exists() or p.read_text(encoding="utf-8") != text:
        p.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(sys.argv[1], int(sys.argv[2]), int(sys.argv[3]))
