# SPDX-License-Identifier: MIT
# 電話回線の音: ダイヤル、話中、モデムのネゴシエーション、切断。全部ここで合成する（録音や他作品の音は使わない）。
# ネゴシエーションは「それらしく聞こえる」ことだけを狙った自作の並びで、実在の規格の信号列ではない。

DTMF_ROW = {"1": 697, "2": 697, "3": 697, "4": 770, "5": 770, "6": 770, "7": 852, "8": 852, "9": 852, "0": 941}
DTMF_COL = {"1": 1209, "2": 1336, "3": 1477, "4": 1209, "5": 1336, "6": 1477, "7": 1209, "8": 1336, "9": 1477, "0": 1336}
NUMBER = "0301231998"      # 作中のアクセスポイント。市内局番が 0 で始まる番号は実在しない（末尾は作中の年）


def line_noise(S, sr, sec, seed):
    return S.lowpass(S.noise(sr, sec, 0.03, seed), sr, 1800)


def dial(S, sr):
    tone = S.fade(S.sine(sr, 400, 0.42, 0.45), sr, 0.01, 0.01)        # 受話器を上げたときの発信音
    out = S.cat(tone, S.silence(sr, 0.08))
    for d in NUMBER:
        t = S.mix(S.sine(sr, DTMF_ROW[d], 0.085, 0.4), S.sine(sr, DTMF_COL[d], 0.085, 0.4))
        out = S.cat(out, S.fade(t, sr, 0.003, 0.003), S.silence(sr, 0.06))
    out = S.cat(out, S.silence(sr, 0.05))
    return S.mix(out, line_noise(S, sr, len(out) / sr, 11))


def busy(S, sr):
    beep = S.fade(S.sine(sr, 400, 0.5, 0.5), sr, 0.005, 0.005)
    out = S.cat(beep, S.silence(sr, 0.5), beep, S.silence(sr, 0.5))
    return S.mix(out, line_noise(S, sr, len(out) / sr, 12))


def warble(S, sr, hz_a, hz_b, sec, step, amp):
    """2 つの高さを step 秒ごとに行き来する（探り合いの音）"""
    out, k = [], 0
    while len(out) < int(sr * sec):
        out += S.sine(sr, hz_a if k % 2 == 0 else hz_b, step, amp)
        k += 1
    return out[:int(sr * sec)]


def handshake(S, sr):
    ring = S.fade(S.am(S.sine(sr, 420, 0.7, 0.4), sr, 16, 0.8), sr, 0.01, 0.02)   # 呼び出し
    answer = S.cat(*[S.sine(sr, 2100, 0.3, 0.5, phase=3.1416 * (k % 2)) for k in range(4)])   # 応答: 向きを替えながら
    answer = S.fade(answer, sr, 0.01, 0.01)
    probe1 = S.fade(warble(S, sr, 980, 1180, 0.55, 0.011, 0.45), sr, 0.005, 0.005)
    probe2 = S.fade(warble(S, sr, 1650, 1850, 0.55, 0.007, 0.45), sr, 0.005, 0.005)
    both = S.fade(S.mix(S.sine(sr, 1200, 0.5, 0.3), S.sine(sr, 2400, 0.5, 0.3)), sr, 0.01, 0.01)
    bong = S.cat(S.fade(S.sweep(sr, 600, 3000, 0.14, 0.5), sr), S.fade(S.sweep(sr, 3000, 600, 0.14, 0.5), sr),
                 S.fade(S.sweep(sr, 600, 3000, 0.14, 0.5), sr))
    train = S.fade(S.mix(S.gain(S.bandpass(S.noise(sr, 0.9, 1.0, 21), sr, 1800, 1.2), 0.8),
                         S.sine(sr, 1800, 0.9, 0.12)), sr, 0.01, 0.01)             # 回線を測る
    hiss = S.bandpass(S.noise(sr, 1.75, 1.0, 22), sr, 1900, 0.6)                    # データが流れ始める
    hiss = S.fade(S.gain(S.highpass(hiss, sr, 300), 0.8), sr, 0.02, 0.25)
    out = S.cat(ring, S.silence(sr, 0.25), answer, S.silence(sr, 0.08), probe1, S.silence(sr, 0.04), probe2,
                S.silence(sr, 0.05), both, bong, S.silence(sr, 0.03), train, hiss)
    return S.normalize(S.mix(out, line_noise(S, sr, len(out) / sr, 13)), 0.8)


def hangup(S, sr):
    click = S.decay(S.bandpass(S.noise(sr, 0.05, 1.0, 31), sr, 900, 1.5), sr, 0.008)
    tail = S.decay(S.lowpass(S.noise(sr, 0.24, 0.5, 32), sr, 700), sr, 0.05)
    return S.normalize(S.cat(click, tail), 0.75)


SOUNDS = [
    ("DIAL", 2, dial),
    ("HANDSHAKE", 2, handshake),
    ("BUSY", 2, busy),
    ("HANGUP", 1, hangup),
]
