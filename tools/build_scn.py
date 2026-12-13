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
    whisper 話者 本文         話者からプレイヤーへのささやき（1 対 1 の内緒話。ほかの人には見えない。第 10 夜から）
                              行末の @hint(話者, 性格) は lint 用の印（画面には出ない。仕様 §7.4）
    sys 本文                  入室・退室以外のシステムの行
    enter 話者 / leave 話者   入退室（入室者一覧と「〜さんが入室しました」の行）
    here 話者                 最初からいる（入室者一覧に入れるだけで、行は出さない）
    set F_x / clr F_x / clue C_x / trust 話者 +1 / count N_x +1
    bgm 名前 / bgm off / pcm 名前 / host on|off
    open mail|bbs|log|memo|people / open web 人物      情報源を開ける（docs/DOC_FORMAT.md）
    open whisper / open verdict                         ささやき（第 10 夜）・推理の提出（第 12 夜）を使えるようにする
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
import i18n
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_data import encode, width, pack, PAGE_BODY  # noqa: E402
from scn_expr import ExprMixin  # noqa: E402

ART_PAGES = 12            # docs/MEMORY_MAP.md の ART
TEXT_COLS = 57            # 時刻（58 桁目から）の手前まで
HANDLE_COLS = 8           # {あなた} の幅
NIGHT_DEFAULT_END = 26 * 60
OP = {"SAY": 1, "CONT": 2, "SYS": 3, "SET": 4, "CLR": 5, "CLUE": 6, "TRUST": 7, "COUNT": 8,
      "ENTER": 9, "LEAVE": 10, "BGM": 11, "PCM": 12, "HOST": 13, "CHOICE": 14, "OPEN": 15, "ENTERBY": 16,
      "GONE": 17, "PANIC": 18, "END": 0xFF}
GLYPHS = {"①": 1}          # {字:①}: 漢字ROM に無い字。src/sys/text.c の専用の字形（02h + 番号）
OPEN = {"verdict": 0, "mail": 1, "bbs": 2, "web": 3, "log": 4, "memo": 5, "people": 6, "whisper": 7}   # src/core/scn_ops.h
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
    """本文を Shift-JIS に。{あなた} はハンドルの印 01h、{字:①} は専用の字形の印 02h + 番号。
    {桁:N} は行の頭から N 桁目まで飛ぶ印 04h + N（ハンドルのように幅の決まらないものの後ろで桁を揃える）、
    {時刻} はいまの作中の時刻（HH:MM）の印 05h（どちらも結末の文の最終ログインの一覧で使う。src/sys/text.c の put）"""
    out = bytearray()
    text = i18n.tr(text, where)                 # 英語版なら訳に置き換える（tools/i18n.py）
    for k, piece in enumerate(re.split(r"(\{あなた\}|\{字:.\}|\{桁:\d+\}|\{時刻\})", text)):
        if piece == "{あなた}":
            out += b"\x01"
        elif piece == "{時刻}":
            out += b"\x05"
        elif piece.startswith("{桁:"):
            n = int(piece[3:-1])
            if not 1 <= n < 64:
                die(f"{where}: {piece} は 1〜63")
            out += bytes([4, n])
        elif piece.startswith("{字:"):
            ch = piece[3]
            if ch not in GLYPHS:
                die(f"{where}: {piece} の字形は無い（使えるのは {''.join(GLYPHS)}）")
            out += bytes([2, GLYPHS[ch]])
        elif piece:
            out += encode(piece, where)
    return bytes(out)


def sj_width(sj):
    w = 0
    for c in chars(sj):
        if c[0] == 4:
            w = max(w, c[1])                    # {桁:N}
        elif c == b"\x01":
            w += HANDLE_COLS
        elif c == b"\x05":
            w += 5                              # {時刻} = HH:MM
        else:
            w += 2 if (len(c) == 2) else 1      # 全角・専用の字形は 2 桁
    return w


def chars(sj):
    """Shift-JIS を 1 字ずつに分ける（専用の字形 02h + 番号、桁の印 04h + N は 1 字）"""
    i, out = 0, []
    while i < len(sj):
        lead = 0x81 <= sj[i] <= 0x9F or 0xE0 <= sj[i] <= 0xFC or sj[i] in (2, 4)
        n = 2 if lead else 1
        out.append(sj[i:i + n])
        i += n
    return out


def wrap(sj, limit, where, max_rows=4):
    """limit 桁で折り返す。半角英数字の語（Windows など）は途中で切らず、行頭に句読点・閉じ括弧が来ないよう 1 字前で折る"""
    rows = wrap_en(sj, limit) if i18n.LANG == "en" else wrap_ja(sj, limit)
    if len(rows) > max_rows:
        die(f"{where}: {max_rows} 行に入らない。分ける")
    return rows


def word(c):
    """英数字の語の字（Windows など。ドメインやアドレスの . - @ _ も含めて、途中で折らない）"""
    return len(c) == 1 and (c.isalnum() or c in (b".", b"-", b"@", b"_"))


def wrap_ja(sj, limit):
    rows, cur = [], []
    for c in chars(sj):
        if sj_width(b"".join(cur + [c])) > limit:
            k = len(cur)
            while k > 0 and word(cur[k - 1]) and word(c):
                k -= 1                                     # 語の頭まで戻る（ドメイン・アドレスも 1 語。DECISIONS #75）
            if 0 < k < len(cur):
                rows.append(b"".join(cur[:k]))
                cur = cur[k:]
            elif cur and c.decode("cp932", "replace") in NO_HANG and len(cur) > 1:
                k = len(cur) - 1                           # 前の字と一緒に送る。前の字が語の中なら、語ごと
                while k > 0 and word(cur[k - 1]) and word(cur[k]):
                    k -= 1
                if k == 0:
                    k = len(cur) - 1
                rows.append(b"".join(cur[:k]))
                cur = cur[k:]
            else:
                rows.append(b"".join(cur))
                cur = []
        cur.append(c)
    if cur:
        rows.append(b"".join(cur))
    return rows


def wrap_en(sj, limit):
    """英語版: 空白でだけ折る（「I'm」「(ROTFL)」「(^o^)」「!!」を割らない）。折った所の空白は捨てる。
    1 語が 1 行より長いときだけ、語の途中で折る"""
    rows, cur = [], []
    for c in chars(sj):
        if c == b" " and not cur and rows:
            continue                                       # 折り返した行の頭に空白を置かない
        if sj_width(b"".join(cur + [c])) > limit:
            if c == b" ":
                rows.append(b"".join(cur))
                cur = []
                continue
            sp = max((i for i, x in enumerate(cur) if x == b" "), default=0)
            if sp > 0:
                rows.append(b"".join(cur[:sp]))
                cur = cur[sp + 1:]
            else:
                rows.append(b"".join(cur))
                cur = []
        cur.append(c)
    if cur:
        rows.append(b"".join(cur))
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


class Builder(ExprMixin):
    def __init__(self, npcs, bgm, pcm):
        self.npcs = npcs
        self.npc_no = {k: i + 1 for i, k in enumerate(npcs)}    # 0 = プレイヤー
        self.bgm, self.pcm = bgm, pcm
        self.flags, self.clues, self.counters = Ids("F_", FLAG_MAX), Ids("C_", CLUE_MAX), Ids("N_", COUNTER_MAX)
        self.texts = Texts()
        self.nights = []
        self.hints = []
        self.as_lines = []          # なりすましの発言（lint は文体の決まりを見ない）
        self.npc_name_ids = [self.texts.add(sj_text(r["handle"], "npc.csv")) for r in npcs.values()]
        self.npc_host_ids = [self.texts.add(sj_text(f"({r['host']})", "npc.csv")) for r in npcs.values()]
        # 入室の行「＊名前入室 (ホスト)」が時刻の前（57 桁）に収まるか。収まらないと、ホストの .example が欄の端で切れる
        # （src/ui/chat_draw.c・view.c。T_CHAT_ENTER_HOST の幅は data/text/ui.txt / data/en/ui.txt と揃える。DECISIONS #75）
        star, enter = (1, 3) if i18n.LANG == "en" else (2, 4)
        shion = next(iter(npcs.values()))           # なりすましの入室は、シオンの名前に別の人のホスト
        for r in npcs.values():
            for name in (r["handle"], shion["handle"]):
                end = 1 + star + width(sj_text(name, "npc.csv")) + enter + 1 + width(sj_text(f"({r['host']})", "npc.csv"))
                if end > 57:
                    die(f"data/npc.csv: {name} の入室の行にホスト（{r['host']}）が入らない（{end} 桁 > 57）")

    def npc(self, name, where):
        if name not in self.npc_no:
            die(f"{where}: 人物 '{name}' は npc.csv に無い")
        return self.npc_no[name]

    # ---- 1 行の命令 ----
    def say(self, who, text, where, whisper=False):
        hint = re.search(r"@hint\(\s*(\w+)\s*,\s*(\w+)\s*\)\s*$", text)
        if hint:
            text = text[:hint.start()].rstrip()
            self.hints.append((self.cur_night.no, who, hint.group(1), hint.group(2).upper(), where))
        spk = self.npc(who, where)
        namew = width(sj_text(self.npcs[who]["handle"], where)) + 2     # 訳した名前の幅（英語版では長くなる）
        rows = wrap(sj_text(text, where), TEXT_COLS - 1 - namew, where)
        out = bytearray()
        for k, r in enumerate(rows):
            tid = self.texts.add(r)
            out += bytes([OP["SAY"], spk | (0x40 if whisper else 0)]) if k == 0 else bytes([OP["CONT"]])
            out += tid.to_bytes(2, "little")
        return out

    def command(self, word, rest, where):
        if word == "chat":
            m = re.match(r"(\w+)(?:/(\w+))?\s+(.+)", rest)
            if not m:
                die(f"{where}: chat 話者 本文（なりすましは 話者/書いた人）")
            if m.group(2):
                self.npc(m.group(2), where)
                self.as_lines.append((m.group(1), m.group(2), where))
            return self.say(m.group(1), m.group(3), where)
        if word == "whisper":
            m = re.match(r"(\w+)\s+(.+)", rest)
            if not m:
                die(f"{where}: whisper 話者 本文")
            return self.say(m.group(1), m.group(2), where, whisper=True)
        if word == "sys":
            rows = wrap(sj_text(rest, where), TEXT_COLS - 3, where)
            return b"".join(bytes([OP["SYS"]]) + self.texts.add(r).to_bytes(2, "little") for r in rows)
        m = re.fullmatch(r"enter\s+(\w+)\s+by\s+(\w+)", f"{word} {rest.strip()}")
        if m:                                      # なりすましの入室: 入室の行のホストは、実際に入った人のもの
            return bytes([OP["ENTERBY"], self.npc(m.group(1), where), self.npc(m.group(2), where)])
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
        if word == "open":
            m = re.fullmatch(r"(\w+)(?:\s+(\w+))?", rest.strip())
            if not m or m.group(1) not in OPEN or (m.group(1) == "web") != bool(m.group(2)):
                die(f"{where}: open mail|bbs|log|memo|people|whisper|verdict、または open web 人物")
            return bytes([OP["OPEN"], OPEN[m.group(1)], self.npc(m.group(2), where) if m.group(2) else 0])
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
    docs = []
    if Path("data/doc").is_dir():
        from build_doc import Calendar, DocBuilder, read_docs
        from build_art import Art
        art = Art("data/art")
        art.fixed()
        art.write_ids("src/data/art_ids.h")
        db = DocBuilder(b, npcs, Calendar(b.nights), art)
        docs = [db.blob(r) for r in db.build(read_docs("data/doc"))]
        nimg, apages, abytes = art.write(ART_PAGES)
        print(f"build_art: 画像 {nimg}（地の色ごと）, {abytes} B = {apages} / {ART_PAGES} ページ")
    if len(docs) > 255:
        die(f"文書が {len(docs)} 個で、255 個を超えた（メモ帳が 1 バイトで指す）")
    from build_req import ReqBuilder
    req, b.req_rows = ReqBuilder(b, sj_text, db.reports if docs else {}).blob()
    if len(req) > PAGE_BODY:
        die(f"依頼の表が {len(req)} B で 1 ページに入らない")
    from build_end import EndBuilder
    end, end_names = EndBuilder(b, sj_text, wrap).blob()
    if len(end) > PAGE_BODY:
        die(f"結末の表が {len(end)} B で 1 ページに入らない")
    Path("build/ending_names.txt").write_text("".join(f"{k}\t{n}\n" for k, n in enumerate(end_names)), encoding="utf-8")
    # SCN0 の先頭: [夜の数][{ページ, 位置} × 夜][文書の数 u16][{ページ, 位置} × 文書][依頼の表の {ページ, 位置}][結末の表の {ページ, 位置}]
    head = 1 + 3 * len(blobs) + 2 + 3 * len(docs) + 6
    pages = [bytearray(head)]
    pages[0][0] = len(blobs)
    pages[0][1 + 3 * len(blobs):3 + 3 * len(blobs)] = len(docs).to_bytes(2, "little")
    for k, blob in enumerate(blobs + docs + [req, end]):
        if len(pages[-1]) + len(blob) > PAGE_BODY:
            pages.append(bytearray())
        pos = len(pages[-1])
        at = 1 + 3 * k if k < len(blobs) else 3 + 3 * k
        pages[0][at:at + 3] = bytes([len(pages) - 1, pos & 255, pos >> 8])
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
          f"{len(pages)} / {max_pages} ページ, 文書 {len(docs)}, フラグ {len(b.flags.names)} / 手がかり {len(b.clues.names)}")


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
    lines.append("#define NPC_HOST_IDS " + ", ".join(f"0x{t:04X}" for t in b.npc_host_ids))
    lines.append("#define NPC_TRUST0 " + ", ".join(r["trust"] for r in npcs.values()))
    lines += ["#endif", ""]
    text = "\n".join(lines)
    p = Path(out_h)
    if not p.exists() or p.read_text(encoding="utf-8") != text:
        p.write_text(text, encoding="utf-8")
    i18n.TABLE.report()


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(sys.argv[1], int(sys.argv[2]), int(sys.argv[3]))
