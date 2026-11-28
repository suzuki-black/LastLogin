# SPDX-License-Identifier: MIT
# 机の上の音: 打鍵 4 種（混ぜて使う）とマウスのクリック。雑音の短い破裂を共振させて作る。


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


SOUNDS = [
    ("KEY1", 1, key(41, 2400, 180)),
    ("KEY2", 1, key(43, 2900, 210)),
    ("KEY3", 1, key(45, 2100, 160)),
    ("KEY4", 1, key(47, 3300, 240)),
    ("CLICK", 1, click),
    ("DCLICK", 1, dclick),
]
