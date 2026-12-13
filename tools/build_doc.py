#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""文書（data/doc/*.doc: メール・掲示板の書き込み・ホームページ）をバイトコードにする（docs/DOC_FORMAT.md）。
tools/build_scn.py から呼ばれ、文字列の表・条件・手がかりの番号・暦を共有する。

1 つの文書の形（リトルエンディアン。src/core/doc.h と揃える）:
  [0] 種類 1=メール 2=書き込み 3=ページ  [1] 人物（0 = 人物でない）  [2] 組（掲示板 / サイトの人物）
  [3] 番号（書き込みの No. / サイトの中のページ）  [4] 見え始める夜  [5,6] その夜の分  [7,8] 条件の位置（0 = 無し）
  [9,10] 題  [11,12] 付記 1（メール・書き込みの日時 / ページのアドレス）  [13,14] 付記 2（差出人・ホスト・最終更新日）
  [15..18] カウンタ  [19] 1 夜ごとの増え方  [20] 曲  [21] 地の色  [22,23] ステータスバーに流す文（0 = 無し）
  [24,25] 行の数
  続いて行 × 行の数: [文字列 u16][色][桁][属性][引数]
桁: 下 7 ビットが左端の桁。ビット 7 は「前の行の続き」（元の 1 行を折り返した 2 行目から。メモ帳へは元の 1 行ごと写す。DECISIONS #72）
属性: ビット 0 録音の添付（引数 = PCM の番号。引数 0 は直前の録音の説明の行）/ ビット 1 画像の 1 段（文字列の欄 = 何段目、引数 = 画像の番号、桁 = 左端）/ 2 ページへのリンク（引数 = ページ）/
      3 手がかり（引数）/ 4 ゲストブックへ / 5 別のサイトへ（引数 = 人物）/ 6 メールのヘッダ（ヘッダを出すときだけ見える）/
      7 流れる文字（右から左へ）
"""
import datetime
import re
import sys
import i18n
from pathlib import Path

KIND = {"mail": 1, "post": 2, "page": 3}
A_SOUND, A_IMAGE, A_LINK, A_CLUE, A_GUEST, A_SITE, A_HEADER, A_MARQUEE = 1, 2, 4, 8, 16, 32, 64, 128
DOC_COLS = 62
C_CONT = 0x80               # 桁の欄のビット 7: 折り返した続きの行（src/core/doc.h の DC_CONT）
POST_INDENT = 2
WDAY_EN = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
MON_EN = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]
NEVER = 255
REPORT = 0xFE               # 見え始める夜がこの値なら、依頼の報告（src/core/doc.c）
COL_BLACK, COL_BLUE, COL_GRAY = 0, 12, 3


def die(msg):
    sys.exit(f"build_doc: {msg}")


class Doc:
    def __init__(self, kind, name, where):
        self.kind, self.name, self.where = kind, name, where
        self.fields, self.lines = {}, []      # lines: (種類, 値, 場所)
        self.group = self.page = 0
        self.extra = []                      # header 行


class Calendar:
    """作中の日時（夜の番号と分 ⇔ 実際の日時）"""

    def __init__(self, nights):
        self.nights = nights

    def night_dt(self, n, minute):
        d = self.nights[n - 1].date
        return datetime.datetime(d.year, d.month, d.day) + datetime.timedelta(minutes=minute)

    def parse(self, s, where):
        m = re.fullmatch(r"(\d+):(\d{1,2}):(\d\d)", s)
        if m:
            n = int(m.group(1))
            if not 1 <= n <= len(self.nights):
                die(f"{where}: 夜 {n} はまだ無い")
            minute = int(m.group(2)) * 60 + int(m.group(3))
            return self.night_dt(n, minute), (n, minute)
        try:
            dt = datetime.datetime.strptime(s, "%Y-%m-%d %H:%M")
        except ValueError:
            die(f"{where}: 日時 '{s}' は 2:23:41 か 1998-11-22 14:05")
        return dt, self.visible_from(dt)

    def visible_from(self, dt):
        """実際の日時から、見え始める（夜, 分）。夜の間ならその時刻、昼間なら次の夜の始め"""
        for k, n in enumerate(self.nights, 1):
            if dt < self.night_dt(k, 23 * 60):
                return (k, 0)
            if dt <= self.night_dt(k, n.end):
                return (k, int((dt - self.night_dt(k, 0)).total_seconds() // 60))
        return (NEVER, 0)

    @staticmethod
    def ja(dt):
        if i18n.LANG == "en":                  # 英語版は曜日を省く（受信箱の欄の幅に収めるため）
            return f"{dt.year}/{dt.month:02d}/{dt.day:02d} {dt.hour:02d}:{dt.minute:02d}"
        return f"{dt.year}/{dt.month:02d}/{dt.day:02d}({i18n.weekday(dt.weekday())}) {dt.hour:02d}:{dt.minute:02d}"

    @staticmethod
    def rfc(dt):
        return (f"{WDAY_EN[dt.weekday()]}, {dt.day} {MON_EN[dt.month - 1]} {dt.year} "
                f"{dt.hour:02d}:{dt.minute:02d}:00 +0900")


def read_docs(folder):
    docs, cur = [], None
    for f in sorted(Path(folder).glob("*.doc")):
        for ln, raw in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
            where = f"{f}:{ln}"
            line = raw.split("#", 1)[0].rstrip()
            if cur is None:
                if not line.strip():
                    continue
                m = re.fullmatch(r"@(mail|post|page)\s+(.+)", line.strip())
                if not m:
                    die(f"{where}: @mail / @post / @page で始める")
                cur = Doc(m.group(1), m.group(2).strip(), where)
                continue
            if line.strip() == "@end":
                docs.append(cur)
                cur = None
                continue
            cur.lines.append((line, where))
        if cur is not None:
            die(f"{cur.where}: @end が無い")
    return docs


HEAD_WORDS = {
    "mail": {"from", "from_name", "to", "date", "report", "subject", "header", "if", "attach"},
    "post": {"who", "name", "date", "host", "if"},
    "page": {"title", "url", "bg", "bgm", "counter", "updated", "status", "if"},
}


class DocBuilder:
    def __init__(self, b, npcs, cal, art):
        self.b, self.npcs, self.cal, self.art = b, npcs, cal, art
        self.npc_no = b.npc_no

    def npc(self, k, where):
        return self.b.npc(k, where)

    def split(self, d):
        """見出しと本文に分ける"""
        body, in_body = [], False
        for line, where in d.lines:
            s = line.strip()
            word = s.split(" ", 1)[0] if s else ""
            if not in_body and word in HEAD_WORDS[d.kind]:
                val = s[len(word):].strip()
                if word == "header":
                    d.extra.append(val)
                else:
                    d.fields[word] = (val, where)
                continue
            if not in_body and not s:
                continue
            in_body = True
            body.append((line, where))
        return body

    def text_rows(self, text, width, where):
        from build_scn import sj_text, wrap
        if not text:
            return [b""]
        return wrap(sj_text(text, where), width, where, max_rows=40)

    def rows_plain(self, body, width, indent, color):
        """本文: 1 行ずつ折り返す。clue の行は直前の行に付ける"""
        rows = []
        for line, where in body:
            s = line.strip()
            m = re.fullmatch(r"clue\s+(C_\w+)", s)
            if m:
                if not rows:
                    die(f"{where}: clue の前に本文の行が無い")
                rows[-1][3] |= A_CLUE
                rows[-1][4] = self.b.clues.get(m.group(1), where)
                continue
            if self.sound_row(rows, s, indent, where):
                continue
            for k, r in enumerate(self.text_rows(s, width, where)):
                rows.append([r, color, indent | (C_CONT if k else 0), 0, 0])
        return rows

    def sound_row(self, rows, s, indent, where):
        """録音の添付（sound PCM名 見出し）と、その説明（caption 本文。音の説明の設定が入のときだけ、再生の後に出す）"""
        from build_scn import sj_text, sj_width
        m = re.fullmatch(r"sound\s+(\w+)\s+(.+)", s)
        if m:
            if m.group(1) not in self.b.pcm:
                die(f"{where}: 録音 '{m.group(1)}' が data/pcm に無い")
            sj = sj_text("［添付］" + m.group(2), where)
            if sj_width(sj) > DOC_COLS:
                die(f"{where}: 添付の見出しは 1 行（{DOC_COLS} 桁）に収める")
            rows.append([sj, COL_BLUE, indent, A_SOUND, self.b.pcm[m.group(1)]])
            return True
        m = re.fullmatch(r"caption\s+(.+)", s)
        if not m:
            return False
        if not rows or rows[-1][3] != A_SOUND or not rows[-1][4]:
            die(f"{where}: caption は sound の行のすぐ後に置く")
        sj = sj_text(m.group(1), where)
        if sj_width(sj) > 56:
            die(f"{where}: 音の説明は 1 行（56 桁）に収める")
        rows.append([sj, COL_GRAY, indent, A_SOUND, 0])
        return True

    def page_rows(self, d, body, pages):
        from build_scn import sj_text, sj_width
        rows = []
        for line, where in body:
            s = line.strip()
            if not s:
                rows.append([b"", COL_BLACK, 0, 0, 0])
                continue
            m = re.fullmatch(r"clue\s+(C_\w+)", s)
            if m:
                rows[-1][3] |= A_CLUE
                rows[-1][4] = self.b.clues.get(m.group(1), where)
                continue
            m = re.fullmatch(r"link\s+(\S+)\s+(.+)", s)
            if m:
                tgt, text = m.groups()
                attr, arg = self.link_target(d, tgt, pages, where)
                sj = sj_text(text, where)
                rows.append([sj, COL_BLUE, max(0, (64 - sj_width(sj)) // 2), attr, arg])
                continue
            m = re.fullmatch(r"image\s+(\w+)(?:\s+(left|center|right))?", s)
            if m:
                img, wcols, n = self.art.use(m.group(1), d.bg, where)
                align = m.group(2) or "center"
                col = 1 if align == "left" else (64 - wcols) // 2 if align == "center" else max(1, 63 - wcols)
                rows += [[k, 0, col, A_IMAGE, img] for k in range(n)]
                continue
            m = re.fullmatch(r"marquee\s+(\d+)\s+(.+)", s)
            if m:
                sj = sj_text(m.group(2), where)
                if sj_width(sj) > 64:
                    die(f"{where}: 流れる文字は 64 桁まで")
                rows.append([sj, int(m.group(1)) & 15, 0, A_MARQUEE, 0])
                continue
            m = re.fullmatch(r"(left|center|right)\s+(\d+)\s+(.*)", s)
            if not m:
                die(f"{where}: ページの行は left/center/right 色 本文、image、marquee、link、clue のどれか")
            align, color, text = m.group(1), int(m.group(2)), m.group(3)
            for k, r in enumerate(self.text_rows(text, DOC_COLS, where)):
                w = sj_width(r)
                col = 1 if align == "left" else (64 - w) // 2 if align == "center" else max(1, 63 - w)
                rows.append([r, color & 15, col | (C_CONT if k else 0), 0, 0])
        return rows

    def link_target(self, d, tgt, pages, where):
        site = d.group
        if tgt == "GUEST":
            return A_GUEST, site
        if tgt.startswith("SITE:"):
            return A_SITE, self.npc(tgt[5:], where)
        key = (site, tgt)
        if key not in pages:
            die(f"{where}: ページ '{tgt}' がこのサイトに無い")
        return A_LINK, pages[key]

    # ---- 種類ごとの見出し ----
    def head_mail(self, d):
        f = d.fields
        if "report" in f:                    # 依頼の報告: 届く日時は実行のときに決まる（夜 = REPORT、分 = 報告の番号）
            dt, vis = None, (REPORT, 0)
        else:
            if "date" not in f:
                die(f"{d.where}: メールには date か report を書く")
            dt, vis = self.cal.parse(f["date"][0], f["date"][1])
        if "from" in f:
            who = self.npc(f["from"][0], f["from"][1])
            row = list(self.npcs.values())[who - 1]
            frm = f"{row['handle']} <{row['mail']}>"
            host = row["host"]
        else:
            who, frm, host = 0, f.get("from_name", ("Virtual Town", ""))[0], ""
        hdr = [f"From: {frm}", "To: {あなた}"] + ([f"Date: {self.cal.rfc(dt)}"] if dt else [])
        if host:
            hdr.append(f"Received: from {host}")
        hdr += d.extra
        return who, dt, vis, f.get("subject", ("（無題）", ""))[0], self.cal.ja(dt) if dt else "", frm, hdr

    def build(self, docs):
        out = []
        pages = {}
        for d in docs:                       # ページの番号を先に決める（リンクが後ろのページを指せるように）
            if d.kind == "page":
                m = re.fullmatch(r"(\w+)\s+(\w+)(?:\s+from=(\d+))?", d.name)
                if not m:
                    die(f"{d.where}: @page サイト ページ from=夜")
                d.group = self.npc(m.group(1), d.where)
                d.pname, d.from_night = m.group(2), int(m.group(3) or 1)
                if d.pname != "TOP" and (d.group, d.pname) not in pages:
                    pages[(d.group, d.pname)] = 1 + sum(1 for k in pages if k[0] == d.group)
                pages.setdefault((d.group, "TOP"), 0) if d.pname == "TOP" else None
                d.page = pages[(d.group, d.pname)]
        for d in docs:
            out.append(self.one(d, pages))
        self.number_posts(out)
        self.check_guestbooks(out)
        self.write_test_hints(out)
        out.sort(key=lambda r: (r["kind"], r["dt"]))
        self.reports = {}
        for i, r in enumerate(out):         # 報告の番号は並べた後の順。見え始める分の欄に入れる
            if r.get("report"):
                r["vis"] = (REPORT, len(self.reports))
                self.reports[r["name"]] = (len(self.reports), i)
        Path("build/report_names.txt").write_text(            # make walk の報告に名前を出すため
            "".join(f"{k}\t{name}\n" for name, (k, _d) in sorted(self.reports.items(), key=lambda kv: kv[1])),
            encoding="utf-8")
        return out

    def one(self, d, pages):
        from build_scn import sj_text
        body = self.split(d)
        f = d.fields
        rec = {"kind": KIND[d.kind], "name": d.name.split()[0] if d.kind != "post" else d.name.split()[1],
               "who": 0, "group": d.group, "page": d.page, "counter": 0, "cinc": 0, "bgm": 0, "bg": 4, "status": ""}
        cond = self.b.cond(f["if"][0], f["if"][1]) if "if" in f else b""
        if d.kind == "mail":
            who, dt, vis, subj, meta, frm, hdr = self.head_mail(d)
            rows = [[r, COL_GRAY, 1 | (C_CONT if k else 0), A_HEADER, 0]
                    for h in hdr for k, r in enumerate(self.text_rows(h, DOC_COLS, d.where))]
            rows += self.rows_plain(body, DOC_COLS, 1, COL_BLACK)
            rec.update(who=who, dt=dt or datetime.datetime.max, vis=vis, title=subj, meta=meta, meta2=frm,
                       report=vis[0] == REPORT)
        elif d.kind == "post":
            m = re.fullmatch(r"(ROOM|GUEST_(\w+))\s+(\w+)", d.name)
            if not m:
                die(f"{d.where}: @post ROOM か GUEST_<人物> と、書き込みの名前")
            rec["group"] = 0 if m.group(1) == "ROOM" else self.npc(m.group(2), d.where)
            who = self.npc(f["who"][0], f["who"][1]) if "who" in f else 0
            dt, vis = self.cal.parse(f["date"][0], f["date"][1])
            name = f["name"][0] if "name" in f else list(self.npcs.values())[who - 1]["handle"] if who else "名無し"
            host = f["host"][0] if "host" in f else list(self.npcs.values())[who - 1]["host"] if who else ""
            rows = self.rows_plain(body, DOC_COLS - POST_INDENT, 1 + POST_INDENT, COL_BLACK)
            rec.update(who=who, dt=dt, vis=vis, title=name, meta=self.cal.ja(dt), meta2=host)
        else:
            vis = (d.from_night, 0)
            cnt = re.fullmatch(r"(\d+)\s*(?:\+(\d+))?", f.get("counter", ("0", ""))[0])
            bgm = f.get("bgm", ("", ""))[0].upper()
            if bgm and bgm not in self.b.bgm:
                die(f"{d.where}: 曲 '{bgm}' が data/bgm に無い")
            d.bg = int(f.get("bg", ("4", ""))[0]) & 15         # 指定が無ければ白（当時のブラウザの既定。DECISIONS #39）
            rows = self.page_rows(d, body, pages)
            rec.update(dt=self.cal.night_dt(d.from_night, 0) if d.from_night <= len(self.cal.nights) else datetime.datetime.max,
                       vis=vis, title=f.get("title", ("", ""))[0], meta=f.get("url", ("", ""))[0],
                       meta2=(i18n.label("最終更新日：", "Last updated: ") + f["updated"][0].replace("-", "/")) if "updated" in f else "",
                       counter=int(cnt.group(1)), cinc=int(cnt.group(2) or 0), bgm=self.b.bgm.get(bgm, 0),
                       bg=d.bg, who=d.group, status=f.get("status", ("", ""))[0])
        rec["cond"], rec["rows"], rec["where"] = cond, rows, d.where
        if len(rows) > 400:
            die(f"{d.where}: 行が多すぎる（{len(rows)}）")
        return rec

    def check_guestbooks(self, recs):
        """ゲストブックへは各人のサイトのリンクからだけ入る（DECISIONS #37）。書き込みのある人のサイトにはリンクが要る"""
        linked = {r["group"] for r in recs if r["kind"] == 3 for row in r["rows"] if row[3] & A_GUEST}
        for g in sorted({r["group"] for r in recs if r["kind"] == 2 and r["group"]}):
            if g not in linked:
                die(f"{list(self.npcs)[g - 1]} のゲストブックに書き込みがあるのに、サイトに link GUEST が無い")

    @staticmethod
    def write_test_hints(recs):
        """自動試験（openmsx/check.tcl）用: 各サイトのトップの版ごとに、ゲストブックへのリンクが画面で何行目か。
        閲覧画面はページの前にカウンタ・最終更新日・空行の 3 行を置く（src/ui/view.c の lead）"""
        lines = []
        for r in recs:
            if r["kind"] != 3 or r["page"] != 0:
                continue
            for k, row in enumerate(r["rows"]):
                if row[3] & A_GUEST:
                    lines.append(f"set ::GUEST_ROW({r['group']},{r['vis'][0]}) {3 + k}")
                    break
        Path("build/guest_rows.tcl").write_text("\n".join(lines) + "\n", encoding="utf-8")

    @staticmethod
    def number_posts(recs):
        boards = {}
        for r in sorted((r for r in recs if r["kind"] == 2), key=lambda r: r["dt"]):
            boards[r["group"]] = boards.get(r["group"], 0) + 1
            r["page"] = boards[r["group"]]

    def blob(self, r):
        from build_scn import sj_text
        t = self.b.texts
        tid = lambda s: t.add(sj_text(s, r["where"])) if s else 0           # noqa: E731
        head = bytearray([r["kind"], r["who"], r["group"], r["page"] & 255, min(r["vis"][0], NEVER)])
        head += r["vis"][1].to_bytes(2, "little") + b"\0\0"
        head += tid(r["title"]).to_bytes(2, "little") + tid(r["meta"]).to_bytes(2, "little")
        head += tid(r["meta2"]).to_bytes(2, "little")
        head += r["counter"].to_bytes(4, "little") + bytes([r["cinc"], r["bgm"], r["bg"]])
        head += tid(r["status"]).to_bytes(2, "little") + len(r["rows"]).to_bytes(2, "little")

        def cell(s):                          # 文字列の id。画像の段は段の番号をそのまま
            return s.to_bytes(2, "little") if isinstance(s, int) else t.add(s).to_bytes(2, "little") if s else b"\0\0"
        rows = b"".join(cell(s) + bytes([c, col, a, g]) for s, c, col, a, g in r["rows"])
        out = head + rows
        if r["cond"]:
            out[7:9] = len(out).to_bytes(2, "little")
            out += r["cond"]
        return bytes(out)
