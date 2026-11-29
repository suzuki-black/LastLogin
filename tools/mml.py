#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""BGM と効果音の MML（data/bgm/*.mml）を OPLL ドライバ（src/sys/bgmdrv.c）用のバイト列にする。

    mml.py <out.h> <最大ページ数> <曲.mml>...

1 行 = 1 本の行。# から行末はコメント。同じ名前の行は後ろへつながる。
    A: 〜 I:   音の行（最大 9 本。リズムを使う曲は A: 〜 F: の 6 本まで）
    R:         リズムの行（あると 6 音 + リズム 5 音の曲になる）
    U1: 〜 U9: ユーザー音色の定義（16 進 8 バイト。OPLL の R#0〜R#7）。行の中で @u1 と書くと音色 0 に入る

音の行:
    T6      16 分音符のフレーム数（60 フレーム = 1 秒。T7.5 のような小数も可）
    @n      音色（1..15 は内蔵、0 はユーザー音色）   @u1  ユーザー音色 U1 を音色 0 に入れる
    vN      音量（0 = 最大, 15 = 無音）
    oN > <  オクターブ（1..7）、1 つ上、1 つ下
    c d e f g a b   音（後に + か # で半音上、- で半音下）、長さ 1 2 4 8 16 …（. で付点）
    &       タイ（c4&c8、または c4&8）       r  休み       lN  省略したときの長さ
    qN      音の終わりの N フレーム前で切る（0 = つなげる）
    s1 s0   サスティン（鍵を離した後の伸び）の入り切り
    kN      デチューン（F ナンバーに足す。k-2 のように負も可）
    [ … ]N  N 回くりかえす（2 重まで）
    L       ここに戻ってループ（無ければ曲の終わりで止まる = ジングル）
リズムの行:
    b s t c h   バスドラム・スネア・タム・シンバル・ハイハット。続けて書くと同時（bh8 h8 sh8 h8）
    r 休み、l 長さ、T、[ ]、L は音の行と同じ
    v a,b,c,d,e  音量（バスドラム, スネア, タム, シンバル, ハイハット。0 = 最大）

ファイル名が sfx_ で始まるものは効果音（SFX_<名前>）、それ以外は曲（BGM_<名前>。先頭の数字は並び順だけ）。
効果音は 2 本まで（曲の末尾 2 音を借りる）で、内蔵音色だけを使う。

出力のバイト: 00-7F 音（オクターブ×12+音名。リズムの行は太鼓のビット）+ 長さ, 80 休み + 長さ, 81 音色, 82 音量,
  83 サスティン, 84 のばす + 長さ, 85 デチューン, 86 ユーザー音色 8 バイト, 87 くりかえし始め + 回数,
  88 くりかえし終わり, 89 切るフレーム数, 8A リズム音量 3 バイト, FE ループ位置, FF 終わり
"""
import re
import sys
from fractions import Fraction
from pathlib import Path

NOTE = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}
DRUM = {"b": 0x10, "s": 0x08, "t": 0x04, "c": 0x02, "h": 0x01}
PAGE_BODY = 8192 - 16


def die(msg):
    sys.exit(f"mml: {msg}")


class Track:
    """1 本の行を読んでバイト列にする。時間は分数で数え、フレームへの丸めの誤差をためない"""

    def __init__(self, text, where, tones, rhythm):
        self.s = re.sub(r"\s+", "", text)
        self.where, self.tones, self.rhythm = where, tones, rhythm
        self.i = 0
        self.out = bytearray()
        self.unit, self.octave, self.deflen = Fraction(6), 4, 4
        self.now = Fraction(0)          # 曲の頭からのフレーム（丸める前）
        self.frames = 0                 # 出力済みのフレーム
        self.loop_at = None
        self.depth = 0
        self.last_note = None

    def number(self, signed=False, frac=False):
        pat = r"-?\d+" if signed else (r"\d+(\.\d+)?" if frac else r"\d+")
        m = re.match(pat, self.s[self.i:])
        if not m:
            return None
        self.i += len(m.group())
        return Fraction(m.group()) if frac else int(m.group())

    def length(self):
        """長さをフレーム数（分数）で返す"""
        n = self.number() or self.deflen
        fr = self.unit * 16 / n
        add = fr
        while self.i < len(self.s) and self.s[self.i] == ".":
            add /= 2
            fr += add
            self.i += 1
        return fr

    def take(self, fr):
        """分数のフレームを進め、整数のフレーム数を返す"""
        self.now += fr
        n = round(self.now) - self.frames
        self.frames += n
        return n

    def emit_timed(self, code, n):
        """長さ n フレームの音・休みを出す。255 を超えたら「のばす」でつなぐ"""
        if n < 1:
            die(f"{self.where}: 短すぎる音（1 フレーム未満）")
        first = True
        while n > 0:
            k = min(n, 255)
            self.out += bytes([code if first else (0x80 if code == 0x80 else 0x84), k])
            first = False
            n -= k

    def note(self, c):
        n = NOTE[c]
        while self.i < len(self.s) and self.s[self.i] in "+#-":
            n += -1 if self.s[self.i] == "-" else 1
            self.i += 1
        num = self.octave * 12 + n
        if not 0 <= num < 96:
            die(f"{self.where}: 音域の外")
        fr = self.length()
        while self.i < len(self.s) and self.s[self.i] == "&":      # タイ: 同じ音か、長さだけ
            self.i += 1
            if self.i < len(self.s) and self.s[self.i].lower() == c:
                self.i += 1
                while self.i < len(self.s) and self.s[self.i] in "+#-":
                    self.i += 1
            fr += self.length()
        self.emit_timed(num, self.take(fr))

    def drums(self, c):
        bits = DRUM[c]
        while self.i < len(self.s) and self.s[self.i].lower() in DRUM and not self.s[self.i] == "L":
            bits |= DRUM[self.s[self.i].lower()]
            self.i += 1
        self.emit_timed(bits, self.take(self.length()))

    def command(self, raw):
        c = raw.lower()
        if raw == "L":
            if self.depth:
                die(f"{self.where}: くりかえしの中に L は置けない")
            self.out.append(0xFE)
            self.loop_at = self.frames
        elif c == "r":
            self.emit_timed(0x80, self.take(self.length()))
        elif raw == "T" or c == "t" and not self.rhythm:
            self.unit = self.number(frac=True)
        elif c == "l":
            self.deflen = self.number()
        elif c == "[":
            if self.depth == 2:
                die(f"{self.where}: くりかえしは 2 重まで")
            self.depth += 1
            self.stack.append((len(self.out), self.now, self.frames))
            self.out += bytes([0x87, 0])
        elif c == "]":
            if not self.depth:
                die(f"{self.where}: ] が余っている")
            n = self.number()
            if not n or not 2 <= n <= 255:
                die(f"{self.where}: くりかえしの回数は 2〜255")
            pos, now0, fr0 = self.stack.pop()
            self.depth -= 1
            self.out[pos + 1] = n
            self.out.append(0x88)
            one = self.now - now0
            if one != (self.frames - fr0):          # 1 周が整数フレームでないと、周ごとに長さが変わる
                die(f"{self.where}: くりかえしの 1 周が整数フレームにならない（{float(one)}）")
            self.now += one * (n - 1)
            self.frames += (self.frames - fr0) * (n - 1)
        elif self.rhythm:
            self.rhythm_command(c)
        else:
            self.melody_command(c)

    def melody_command(self, c):
        if c in NOTE:
            self.note(c)
        elif c == "o":
            self.octave = self.number()
        elif c == ">":
            self.octave += 1
        elif c == "<":
            self.octave -= 1
        elif c == "@":
            if self.s[self.i:self.i + 1].lower() == "u":
                self.i += 1
                k = self.number()
                if k not in self.tones:
                    die(f"{self.where}: ユーザー音色 U{k} が定義されていない")
                self.out += bytes([0x86]) + self.tones[k]
            else:
                self.out += bytes([0x81, self.number() & 15])
        elif c == "v":
            self.out += bytes([0x82, self.number() & 15])
        elif c == "q":
            self.out += bytes([0x89, self.number()])
        elif c == "s":
            self.out += bytes([0x83, 1 if self.number() else 0])
        elif c == "k":
            self.out += bytes([0x85, self.number(signed=True) & 255])
        else:
            die(f"{self.where}: 知らない文字 '{c}'")

    def rhythm_command(self, c):
        if c in DRUM:
            self.drums(c)
        elif c == "v":
            m = re.match(r"(\d+),(\d+),(\d+),(\d+),(\d+)", self.s[self.i:])
            if not m:
                die(f"{self.where}: リズムの音量は v バスドラム,スネア,タム,シンバル,ハイハット")
            self.i += len(m.group())
            bd, sd, tom, cy, hh = (int(g) & 15 for g in m.groups())
            self.out += bytes([0x8A, bd, (hh << 4) | sd, (tom << 4) | cy])
        else:
            die(f"{self.where}: リズムの行で知らない文字 '{c}'")

    def compile(self):
        self.stack = []
        while self.i < len(self.s):
            raw = self.s[self.i]
            self.i += 1
            self.command(raw)
        if self.depth:
            die(f"{self.where}: [ が閉じていない")
        self.out.append(0xFF)
        return bytes(self.out)

    def round_frames(self):
        """1 周のフレーム数（ループ位置から終わりまで。ループが無ければ全体）"""
        return self.frames - (self.loop_at or 0)


def compile_song(path, sfx):
    chans, tones, rhythm = {}, {}, ""
    for ln, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        m = re.match(r"U(\d):(.*)", line)
        if m:
            b = bytes(int(x, 16) for x in m.group(2).split())
            if len(b) != 8:
                die(f"{path}:{ln}: ユーザー音色は 16 進 8 バイト")
            tones[int(m.group(1))] = b
            continue
        m = re.match(r"([A-IR]):(.*)", line)
        if not m:
            die(f"{path}:{ln}: 行は A: 〜 I: / R: / U1: で始める")
        if m.group(1) == "R":
            rhythm += m.group(2)
        else:
            chans[m.group(1)] = chans.get(m.group(1), "") + m.group(2)
    names = sorted(chans)
    if names != [chr(65 + k) for k in range(len(names))]:
        die(f"{path}: 行は A から順に詰めて使う（{names}）")
    limit = 2 if sfx else (6 if rhythm else 9)
    if not names or len(names) > limit:
        die(f"{path}: 音の行は 1〜{limit} 本（{len(names)} 本ある）")
    if sfx and (rhythm or tones):
        die(f"{path}: 効果音はリズムとユーザー音色を使えない")
    tracks = [Track(chans[n], f"{path} {n}:", tones, False) for n in names]
    if rhythm:
        tracks.append(Track(rhythm, f"{path} R:", tones, True))
    bodies = [t.compile() for t in tracks]
    lens = [t.round_frames() for t in tracks]
    looped = [t.loop_at is not None for t in tracks]
    if any(looped) and not all(looped):
        die(f"{path}: L（ループ）は全部の行に書くか、どれにも書かない")
    if all(looped) and len(set(lens)) > 1:      # 1 周の長さがずれるとループのたびに和音が崩れる
        die(f"{path}: 行ごとの 1 周の長さが違う（フレーム数 {lens}）")
    if sfx and any(looped):
        die(f"{path}: 効果音はループしない")
    head = 2 + 2 * len(bodies)
    out = bytearray([1 if rhythm else 0, len(names)])
    pos = head
    for b in bodies:
        out += bytes([pos & 255, pos >> 8])
        pos += len(b)
    for b in bodies:
        out += b
    return bytes(out), max(t.frames for t in tracks)


def song_name(path):
    stem = Path(path).stem
    if stem.startswith("sfx_"):
        return "SFX_" + stem[4:].upper(), True
    return "BGM_" + re.sub(r"^\d+_?", "", stem).upper(), False


def main(out, max_pages, files):
    """ヘッダ（曲の番号）と、曲データのページ（build/bgmN.bin）を出す。
    bgm0.bin の先頭に目次: [曲数 u8][{ページ u8, 位置 u16} × 曲数]。曲はページをまたがない"""
    lines = ["/* bgm_data.h — tools/mml.py の生成物（data/bgm/ の .mml）。手で編集しない */",
             "#ifndef DATA_BGM_H", "#define DATA_BGM_H"]
    songs = []
    files = sorted(files, key=lambda f: (song_name(f)[1], Path(f).name))      # 曲を先に、効果音を後ろにまとめる
    for k, f in enumerate(files, 1):
        name, sfx = song_name(f)
        body, frames = compile_song(f, sfx)
        songs.append((name, body, frames))
        lines.append(f"#define {name} {k}")
    pages = [bytearray([len(songs)]) + bytearray(3 * len(songs))]
    for k, (name, body, _fr) in enumerate(songs):
        if len(pages[-1]) + len(body) > PAGE_BODY:
            pages.append(bytearray())
        pos = len(pages[-1])
        pages[0][1 + k * 3:4 + k * 3] = bytes([len(pages) - 1, pos & 255, pos >> 8])
        pages[-1] += body
    if len(pages) > max_pages:
        die(f"曲データが {len(pages)} ページで、割り当ての {max_pages} ページに入らない")
    lines.append(f"#define BGM_COUNT {len(files)}")
    lines.append(f"#define SFX_FIRST {1 + sum(1 for f in files if not song_name(f)[1])}")   # これより後ろの番号は効果音
    lines.append("#define BGM_NAMES " + ", ".join(f'"{n}"' for n, _b, _f in songs))   # 診断画面の試聴用
    lines += ["#endif", ""]
    text = "\n".join(lines)
    p = Path(out)
    if not p.exists() or p.read_text(encoding="utf-8") != text:
        p.write_text(text, encoding="utf-8")
    Path("build").mkdir(exist_ok=True)
    for old in Path("build").glob("bgm[0-9]*.bin"):
        old.unlink()
    for n, pg in enumerate(pages):
        Path(f"build/bgm{n}.bin").write_bytes(bytes(pg))
    total = sum(len(pg) for pg in pages)
    print(f"mml: {len(files)} 曲, {total} B = {len(pages)} / {max_pages} ページ")
    for name, body, fr in songs:
        print(f"  {name:<16s} {len(body):5d} B  {fr / 60:6.1f}s")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    main(sys.argv[1], int(sys.argv[2]), sorted(sys.argv[3:]))
