# SPDX-License-Identifier: MIT
# 証拠になる環境音（仕様 §4.4、SCENARIO.md §7）。メールに添付された録音として、何度でも再生できる。
# 声は入れない（仕様 §14）。聞かせたい音は 500 Hz〜1 kHz 台に置き、まわりの雑音はそれより十分小さくする（§7.3）。
# どれも約 5 秒。踏切は 5 秒で 10 回、チャイムは旋律の頭の 4 音を 2 回。旋律はどれも自作か、作曲者不詳の古いもの。

NOTE = {"G4": 392.0, "A4": 440.0, "B4": 493.9, "C5": 523.3, "D5": 587.3, "E5": 659.3, "F5": 698.5, "G5": 784.0}
SEC = 5.0


def phone(S, sr, x):
    """電話の向こうの音: 帯域を 300 Hz〜3 kHz に狭める"""
    return S.lowpass(S.highpass(x, sr, 300), sr, 3000)


def hiss(S, sr, sec, amp, seed):
    return S.lowpass(S.noise(sr, sec, amp, seed), sr, 1500)


def bell(S, sr, hz, sec, amp):
    """鐘・チャイムの 1 音: 基音と、少し外れた倍音が、ゆっくり減る"""
    tone = S.mix(S.sine(sr, hz, sec, amp), S.sine(sr, hz * 2.01, sec, amp * 0.25), S.sine(sr, hz * 3.0, sec, amp * 0.08))
    return S.decay(S.fade(tone, sr, 0.004, 0.05), sr, sec * 0.45)


def crossing(S, sr, sec, amp, step=0.25):
    """踏切の警報: 高い音（850 Hz）と低い音（700 Hz）を交互に、カン、コン、カン、コン"""
    out, k = [], 0
    while len(out) < int(sr * sec):
        hz = 850 if k % 2 == 0 else 700
        hit = S.decay(S.mix(S.sine(sr, hz, step, amp), S.sine(sr, hz * 2.7, step, amp * 0.15)), sr, 0.09)
        out += S.fade(hit, sr, 0.002, 0.01)
        k += 1
    return out[:int(sr * sec)]


def melody(S, sr, notes, beat, amp, start=0.0, length=SEC):
    """音の並びを start 秒から鳴らす（各音は beat 秒の間隔で、余韻が次へ重なる）"""
    out = S.silence(sr, length)
    for k, n in enumerate(notes):
        at = int(sr * (start + k * beat))
        for i, v in enumerate(bell(S, sr, NOTE[n], beat * 2.2, amp)):
            if at + i < len(out):
                out[at + i] += v
    return out


def balls(S, sr, sec, amp, seed):
    """玉の流れる音: 金属の当たる短い粒を、たくさん、ばらばらの間隔で"""
    import random
    r = random.Random(seed)
    out = S.silence(sr, sec)
    grain = [S.decay(S.bandpass(S.noise(sr, 0.03, 1.0, seed + k), sr, 1100 + 300 * k, 6.0), sr, 0.006) for k in range(4)]
    t = 0.0
    while t < sec - 0.05:
        g = grain[r.randrange(4)]
        at, a = int(sr * t), amp * (0.4 + 0.6 * r.random())
        for i, v in enumerate(g):
            if at + i < len(out):
                out[at + i] += a * v
        t += 0.006 + 0.02 * r.random()
    return out


def pachinko(S, sr):
    """第 5 夜: 警部の電話の背後（署にいるはずの時刻）。ジャラジャラという玉の音と、店の短い曲（自作）"""
    shop = melody(S, sr, ["C5", "E5", "G5", "E5", "F5", "D5", "B4", "G4"] * 2, 0.3, 0.12, 0.2)
    crowd = S.lowpass(S.am(S.noise(sr, SEC, 0.12, 71), sr, 3, 0.5), sr, 900)
    out = S.mix(balls(S, sr, SEC, 0.6, 72), shop, crowd, hiss(S, sr, SEC, 0.04, 73))
    return S.normalize(S.fade(phone(S, sr, out), sr, 0.05, 0.2), 0.85)


def answer(S, sr):
    """第 9 夜: 兄の留守番電話（11/28 17:02、無言）。発信音の後、踏切と、遠くで夕方 5 時のチャイム（自作の旋律）"""
    beep = S.cat(S.fade(S.sine(sr, 1000, 0.5, 0.5), sr, 0.005, 0.01), S.silence(sr, SEC - 0.5))
    rail = S.cat(S.silence(sr, 0.8), crossing(S, sr, SEC - 0.8, 0.5))
    chime = melody(S, sr, ["G4", "C5", "D5", "E5", "G4", "C5", "D5", "E5"], 0.5, 0.3, 0.9)
    out = S.mix(beep, rail, chime, hiss(S, sr, SEC, 0.05, 81))
    return S.normalize(S.fade(phone(S, sr, out), sr, 0.005, 0.2), 0.85)


def school(S, sr):
    """第 10 夜: KEN-1 の昼休みの録音（「大学の食堂から」）。ざわざわの後、最後に学校のチャイム
    （ウェストミンスターの鐘の旋律。作曲者不詳の古い旋律）"""
    chatter = S.lowpass(S.am(S.bandpass(S.noise(sr, SEC, 0.5, 91), sr, 600, 0.8), sr, 5, 0.7), sr, 1200)
    chime = melody(S, sr, ["E5", "C5", "D5", "G4", "G4", "D5", "E5", "C5"], 0.38, 0.45, 1.6)
    out = S.mix(S.gain(chatter, 0.35), chime, hiss(S, sr, SEC, 0.03, 92))
    return S.normalize(S.fade(out, sr, 0.1, 0.25), 0.85)


def station(S, sr):
    """第 11 夜: ゆきうさぎが小さなカセットで録った、汐見の駅の踏切（第 9 夜の留守電と同じ 2 つの音）"""
    tape = S.mix(hiss(S, sr, SEC, 0.04, 101), S.lowpass(S.noise(sr, SEC, 0.05, 102), sr, 200))   # 風とテープの音
    out = S.mix(S.cat(S.silence(sr, 0.3), crossing(S, sr, SEC - 0.3, 0.6)), tape)
    return S.normalize(S.fade(S.lowpass(out, sr, 3200), sr, 0.1, 0.3), 0.85)


SOUNDS = [
    ("ENV_PACHINKO", 2, pachinko),
    ("ENV_ANSWER", 2, answer),
    ("ENV_SCHOOL", 2, school),
    ("ENV_STATION", 2, station),
]
