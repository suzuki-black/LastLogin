# LAST LOGIN

MSX turboR 専用の「ネットワーク安楽椅子探偵ミステリー」（制作中）。
A network armchair-detective mystery for the MSX turboR (work in progress, Japanese only).

1998 年の無料レンタルチャット「Virtual Town」の一室で、常連の一人が姿を消す。
プレイヤーは画面の前から一歩も動かず、チャットのログ・メール・掲示板・個人ホームページ、
そして回線の向こうから届く音だけを手がかりに、何が起きたのかを推理する。

## いまの状態

Phase 0（基盤と音）。タイトル → ダイヤラ（ダイヤル音とモデムのネゴシエーション音を PCM で鳴らす）と、
タイトルで ESC の診断画面（バンク・文字・入力・セーブと時計・OPLL と PCM の試聴）まで。

## 遊ぶのに要るもの

- MSX turboR（FS-A1ST / FS-A1GT）。それ以外の機種では「turboR 専用です」と出して止まる
- ASCII8 メガROM（1MB）を載せられるフラッシュカートリッジ
- セーブ用の 2DD フロッピー（無くても遊べる。セーブはルートの `LLSAVE.DAT`）

## 作り方

SDCC 4.x・Python 3（標準ライブラリだけ）・GNU make・gcc（単体テスト）・openMSX（自動テスト）。

```bash
make
```

`bin/LastLogin.rom`（ASCII8）と `bin/save.dsk` ができる。

```bash
make test
```

```bash
make check
```

`make check` は openMSX をヘッドレスで動かして、起動・診断画面・音・保存と読み直し・接続音を自動で確かめる
（作者の `settings.xml` のコピーで起動するので、openMSX の設定は書き換えない）。

## 構成

- `IMPLEMENTATION_SPEC.md` — 実装指示書
- `docs/DECISIONS.md` — 仮決めと仕様からの変更
- `docs/MEMORY_MAP.md` — ROM のページ割り当て（`tools/link_rom.py` が読む）
- `src/sys/` ハード依存 / `src/core/` ハード非依存（PC で単体テスト）/ `src/ui/` 画面
- `data/bgm/*.mml` OPLL の曲（書き下ろし）/ `data/pcm/*.py` PCM の合成レシピ / `data/text/ui.txt` 画面の文言

音はすべて自作（BGM は書き下ろし、PCM はレシピから合成）。作中のサービス名・ソフト名・人物名も自作。

## ライセンス

MIT © 2026 suzuki-black
