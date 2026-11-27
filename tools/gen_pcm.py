#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""PCM の素材を合成して、ROM のページ（build/pcmN.bin）と表（src/data/pcm_data.h）にする（仕様 §4.3）。

    gen_pcm.py <out.h> <data/pcm のディレクトリ> <最大ページ数>

素材は data/pcm/*.py の合成レシピ（標準ライブラリだけ）。レシピは
    SOUNDS = [("DIAL", 2, 関数), ...]      # (id, 速さ, 標本を返す関数)
を定義する。速さは 1 = 約 15.7kHz（短い音）、2 = 約 7.85kHz（長い音）。関数は S（下の合成の部品）と
標本化周波数 sr を受け取り、-1.0〜1.0 の標本の並びを返す。
data/pcm/src/<id>.wav（モノラル。作者が自分で録った音）があれば、レシピより優先して変換する。
出力は符号なし 8bit（80h が中心）。素材は続けて詰め、ページの切れ目をまたぐ。
確認用に build/pcm/<id>.wav も出す。ネットから拾った素材は入れない（憲法 8）。
"""
import math
import random
import sys
import wave
from pathlib import Path

BASE_HZ = 3579545 / 228          # turboR の PCM のカウンタ（約 15.7kHz）
PAGE_BODY = 8192 - 16
MAX_LEN = 65535                  # 再生ルーチンの長さは 16bit


class S:
    """合成の部品。どれも標本の並び（list）を返すか、並びを受けて並びを返す"""

    @staticmethod
    def silence(sr, sec):
        return [0.0] * int(sr * sec)

    @staticmethod
    def sine(sr, hz, sec, amp=1.0, phase=0.0):
        w = 2 * math.pi * hz / sr
        return [amp * math.sin(phase + w * i) for i in range(int(sr * sec))]

    @staticmethod
    def sweep(sr, hz0, hz1, sec, amp=1.0):
        n = int(sr * sec)
        out, ph = [], 0.0
        for i in range(n):
            hz = hz0 + (hz1 - hz0) * i / max(1, n - 1)
            ph += 2 * math.pi * hz / sr
            out.append(amp * math.sin(ph))
        return out

    @staticmethod
    def noise(sr, sec, amp=1.0, seed=1):
        r = random.Random(seed)          # 種を決めて、ビルドのたびに同じ音にする
        return [amp * (r.random() * 2 - 1) for _ in range(int(sr * sec))]

    @staticmethod
    def mix(*parts):
        n = max(len(p) for p in parts)
        return [sum(p[i] for p in parts if i < len(p)) for i in range(n)]

    @staticmethod
    def cat(*parts):
        out = []
        for p in parts:
            out += p
        return out

    @staticmethod
    def gain(x, g):
        return [v * g for v in x]

    @staticmethod
    def fade(x, sr, attack=0.005, release=0.005):
        n, a, r = len(x), int(sr * attack), int(sr * release)
        out = list(x)
        for i in range(min(a, n)):
            out[i] *= i / a
        for i in range(min(r, n)):
            out[n - 1 - i] *= i / r
        return out

    @staticmethod
    def decay(x, sr, tau):
        return [v * math.exp(-i / (sr * tau)) for i, v in enumerate(x)]

    @staticmethod
    def lowpass(x, sr, hz):
        a = 1 - math.exp(-2 * math.pi * hz / sr)
        out, y = [], 0.0
        for v in x:
            y += a * (v - y)
            out.append(y)
        return out

    @staticmethod
    def highpass(x, sr, hz):
        lp = S.lowpass(x, sr, hz)
        return [v - l for v, l in zip(x, lp)]

    @staticmethod
    def bandpass(x, sr, hz, q=4.0):
        """2 次の共振フィルタ（RBJ の式）"""
        w = 2 * math.pi * hz / sr
        alpha = math.sin(w) / (2 * q)
        b0, b2 = alpha, -alpha
        a0, a1, a2 = 1 + alpha, -2 * math.cos(w), 1 - alpha
        out, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
        for v in x:
            y = (b0 * v + b2 * x2 - a1 * y1 - a2 * y2) / a0
            x2, x1, y2, y1 = x1, v, y1, y
            out.append(y)
        return out

    @staticmethod
    def am(x, sr, hz, depth=1.0):
        w = 2 * math.pi * hz / sr
        return [v * (1 - depth * 0.5 * (1 + math.sin(w * i))) for i, v in enumerate(x)]

    @staticmethod
    def normalize(x, peak=0.9):
        m = max((abs(v) for v in x), default=0.0)
        return list(x) if m == 0 else [v * peak / m for v in x]


def die(msg):
    sys.exit(f"gen_pcm: {msg}")


def read_wav(path, sr):
    """作者が録った WAV（モノラル, 8/16bit）を sr に合わせて -1〜1 の並びにする（直線補間）"""
    with wave.open(str(path), "rb") as w:
        if w.getnchannels() != 1 or w.getsampwidth() not in (1, 2):
            die(f"{path}: モノラルの 8bit か 16bit にする")
        raw, width, rate = w.readframes(w.getnframes()), w.getsampwidth(), w.getframerate()
    if width == 1:
        src = [(b - 128) / 128 for b in raw]
    else:
        src = [int.from_bytes(raw[i:i + 2], "little", signed=True) / 32768 for i in range(0, len(raw), 2)]
    out = []
    for i in range(int(len(src) * sr / rate)):
        t = i * rate / sr
        k = int(t)
        a = src[k]
        b = src[min(k + 1, len(src) - 1)]
        out.append(a + (b - a) * (t - k))
    return out


def to_u8(x):
    return bytes(max(0, min(255, int(round(128 + 127 * v)))) for v in x)


def write_wav(path, data, sr):
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(1)
        w.setframerate(int(round(sr)))
        w.writeframes(data)


def load_recipes(folder):
    sounds = []
    for f in sorted(Path(folder).glob("*.py")):
        ns = {}
        exec(compile(f.read_text(encoding="utf-8"), str(f), "exec"), ns)
        for sid, rate, fn in ns.get("SOUNDS", []):
            if rate not in (1, 2):
                die(f"{f}: {sid} の速さは 1 か 2")
            sounds.append((sid, rate, fn, f))
    ids = [s[0] for s in sounds]
    dup = sorted({i for i in ids if ids.count(i) > 1})
    if dup:
        die(f"id が重複: {dup}")
    return sounds


def main(out_h, folder, max_pages):
    sounds = load_recipes(folder)
    wav_dir = Path("build/pcm")
    wav_dir.mkdir(parents=True, exist_ok=True)
    blob = bytearray()
    rows, report = [], []
    for sid, rate, fn, src in sounds:
        sr = BASE_HZ / rate
        own = Path(folder) / "src" / f"{sid}.wav"
        x = read_wav(own, sr) if own.exists() else fn(S, sr)
        data = to_u8(x)
        if not 0 < len(data) <= MAX_LEN:
            die(f"{sid}: {len(data)} 標本（1〜{MAX_LEN} にする）")
        if max(data) - min(data) < 16:
            die(f"{sid}: ほとんど無音")
        clip = sum(1 for b in data if b in (0, 255))
        if clip > len(data) // 100:
            die(f"{sid}: クリップが {clip} 標本ある")
        page, ofs = divmod(len(blob), PAGE_BODY)
        rows.append((sid, page, ofs, len(data), rate))
        report.append(f"  {sid:<10s} {len(data) / sr:5.2f}s {len(data):6d} B  {'自作の録音' if own.exists() else src.name}")
        blob += data
        write_wav(wav_dir / f"{sid}.wav", data, sr)
    pages = (len(blob) + PAGE_BODY - 1) // PAGE_BODY
    if pages > max_pages:
        die(f"PCM が {pages} ページで、割り当ての {max_pages} ページに入らない")
    for old in Path("build").glob("pcm[0-9]*.bin"):
        old.unlink()
    for p in range(pages):
        Path(f"build/pcm{p}.bin").write_bytes(blob[p * PAGE_BODY:(p + 1) * PAGE_BODY])
    lines = ["/* pcm_data.h — tools/gen_pcm.py の生成物（data/pcm/ のレシピ）。手で編集しない */",
             "#ifndef DATA_PCM_H", "#define DATA_PCM_H"]
    lines += [f"#define PCM_{sid} {k}" for k, (sid, *_r) in enumerate(rows, 1)]
    lines.append(f"#define PCM_COUNT {len(rows)}")
    lines.append(f"#define PCM_PAGES_USED {pages}")
    lines.append("#define PCM_NAMES " + ", ".join(f'"{r[0]}"' for r in rows))   # 診断画面の試聴用
    lines.append("/* { ページ, ページの中の位置, 標本数, 速さ } */")
    lines.append("#define PCM_TABLE \\")
    lines.append(" \\\n".join(f"    {{ {page}, {ofs}, {n}, {rate} }}," for _sid, page, ofs, n, rate in rows))
    lines += ["#endif", ""]
    text = "\n".join(lines)
    p = Path(out_h)
    if not p.exists() or p.read_text(encoding="utf-8") != text:
        p.write_text(text, encoding="utf-8")
    print(f"gen_pcm: {len(rows)} 素材, {len(blob)} B = {pages} / {max_pages} ページ")
    print("\n".join(report))


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2], int(sys.argv[3]))
