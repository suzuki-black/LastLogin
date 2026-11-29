# SPDX-License-Identifier: MIT
# 机の上の音: 打鍵 4 種（混ぜて使う）とマウスのクリック、HDD のシーク、パソコンの起動音。雑音の短い破裂を共振させて作る。
# 起動音は自作の短い分散和音（実在の OS・機種の起動音に似せない。仕様 §0-7）。


def key(seed, hz, thump):
    def render(S, sr):
        tick = S.decay(S.bandpass(S.noise(sr, 0.08, 1.0, seed), sr, hz, 2.5), sr, 0.006)      # 当たる音
        body = S.decay(S.sine(sr, thump, 0.08, 0.6), sr, 0.014)                                # 底を打つ音
        up = S.cat(S.silence(sr, 0.045), S.decay(S.bandpass(S.noise(sr, 0.035, 0.5, seed + 1), sr, hz * 1.3, 3.0), sr, 0.004))
        return S.normalize(S.mix(tick, body, up), 0.8)
    return render


def click(S, sr):
    down = S.decay(S.bandpass(S.noise(sr, 0.02, 1.0, 51), sr, 3200, 3.0), sr, 0.003)
    up = S.decay(S.bandpass(S.noise(sr, 0.03, 0.7, 52), sr, 2600, 3.0), sr, 0.003)
    return S.normalize(S.cat(down, up), 0.7)


def dclick(S, sr):
    """ダブルクリック: クリックを 2 回、すばやく（約 0.12 秒の間）"""
    one = click(S, sr)
    return S.cat(one, S.silence(sr, 0.07), one)


def hdd(S, sr):
    """HDD のシーク: 腕が動くカリカリという粒を数回と、低いうなり。BGM を止めない長さ（0.3 秒以下）に収める"""
    out = S.mix(S.sine(sr, 120, 0.26, 0.08), S.lowpass(S.noise(sr, 0.26, 0.05, 61), sr, 400))
    for k, at in enumerate((0.0, 0.035, 0.06, 0.11, 0.13, 0.19)):
        g = S.decay(S.bandpass(S.noise(sr, 0.02, 1.0, 62 + k), sr, 1400 + 250 * (k % 3), 4.0), sr, 0.003)
        i0 = int(sr * at)
        for i, v in enumerate(g):
            if i0 + i < len(out):
                out[i0 + i] += 0.8 * v
    return S.normalize(S.fade(out, sr, 0.003, 0.03), 0.6)


def boot(S, sr):
    """パソコンの起動音: 下から 3 つ、ポ・ロ・ン と上がって、最後の和音が残る（自作）"""
    def note(hz, sec, amp):
        t = S.mix(S.sine(sr, hz, sec, amp), S.sine(sr, hz * 2, sec, amp * 0.3), S.sine(sr, hz * 3, sec, amp * 0.1))
        return S.decay(S.fade(t, sr, 0.004, 0.08), sr, sec * 0.35)
    out = S.silence(sr, 2.0)
    for at, hz, sec in ((0.0, 392.0, 1.9), (0.12, 587.3, 1.78), (0.24, 880.0, 1.66)):     # ソ・レ・ラ
        i0 = int(sr * at)
        for i, v in enumerate(note(hz, sec, 0.4)):
            if i0 + i < len(out):
                out[i0 + i] += v
    return S.normalize(out, 0.8)


SOUNDS = [
    ("KEY1", 1, key(41, 2400, 180)),
    ("KEY2", 1, key(43, 2900, 210)),
    ("KEY3", 1, key(45, 2100, 160)),
    ("KEY4", 1, key(47, 3300, 240)),
    ("CLICK", 1, click),
    ("DCLICK", 1, dclick),
    ("HDD", 1, hdd),
    ("BOOT", 2, boot),
]
