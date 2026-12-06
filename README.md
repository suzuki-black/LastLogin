# LAST LOGIN

MSX turboR 専用の「ネットワーク安楽椅子探偵ミステリー」（制作中）。
A network armchair-detective mystery for the MSX turboR (work in progress; Japanese, with an English edition built by `make GAME_LANG=en`).

1998 年の無料レンタルチャット「Virtual Town」の一室で、常連の一人が姿を消す。
プレイヤーは画面の前から一歩も動かず、チャットのログ・メール・掲示板・個人ホームページ、
そして回線の向こうから届く音だけを手がかりに、何が起きたのかを推理する。

## いまの状態

全 12 夜と 7 つの結末まで、最初から最後まで遊べる。仕上げ（Phase 5）の途中。

- 毎晩、ダイヤルアップで部屋に入り、リロードしながらチャットを読み、発言を選ぶ
- メール・掲示板・個人ホームページ・過去ログを読み、気になる行をメモ帳に写す
- 部屋の人に調べものを頼む（頼む相手と、みんなの前か・メールか・ささやきかで結果が変わる）
- 写したメモを組にして、本人に突きつける
- 最終夜に推理を提出し、誰に託すかを選ぶ
- 曲は 18 曲（OPLL、書き下ろし）。モデムの接続音・打鍵・クリック、証拠になる録音は PCM
- 結末を 1 つでも見ると、タイトルに「音のテスト」が出る

## 遊ぶのに要るもの

- MSX turboR（FS-A1ST / FS-A1GT）。それ以外の機種では「turboR 専用です」と出して止まる
- ASCII8 メガROM（1MB）を載せられるフラッシュカートリッジ
- セーブ用の 2DD フロッピー（無くても遊べる。セーブはルートの `LLSAVE.DAT`）。
  夜の終わりに切断すると、次の夜の始めを保存する

## 操作

キーボード（カーソルキー・SPACE・ESC・数字キー）か、ジョイスティック。
画面の下の行に、その画面で使えるキーが出る。

- カーソルキーで選び、SPACE で決める。ESC で戻る
- チャット: ←→ か 1〜4 でボタン（リロード・発言・頼む など）、↑↓ でログを読み返す
- 読む画面: 行を選んで SPACE で、リンクをたどる／メモ帳に写す／添付の録音を鳴らす。メールは 1 でヘッダ
- タイトルの「音の説明」を入にすると、録音を鳴らした後に、何が聞こえたかを 1 行で出す
- 隠しコンフィグ: タイトルで ↑↑↓↓←→←→ B A（B・A はキーボードの B キー・A キー）。サウンドテストと、ナビゲーションモード（最短クリアの次の行動を桃色のポインタで指す）

## 作り方

SDCC 4.x・Python 3（Pillow）・GNU make・gcc（単体テスト）・openMSX（自動テスト）。

```bash
make
```

`bin/LastLogin.rom`（ASCII8）と `bin/save.dsk` ができる。

```bash
make GAME_LANG=en
```

英語版の `bin/LastLogin_en.rom` ができる（全部の文を訳してある）。訳は `data/en/`、決まりは `docs/en/STYLE.md`、
英語版の訳注（当時の日本のネットの言葉の説明）は `docs/en/NOTES.md`。訳の無い文字列は日本語のまま出る。

```bash
make test
```

```bash
make lint
```

```bash
make walk
```

```bash
make check
```

- `make test` は、ハードに依らない部分（シナリオの実行器・セーブ・結末の判定など）を PC で確かめる
- `make lint` は、シナリオの文章（人物ごとの書き癖）と依頼の表を確かめる
- `make walk` は、全部の夜を乱択で何千回も遊んで、7 つの結末すべてに着く道があり、詰みが無いことを確かめる
  （ナビゲーションモードの道筋 `data/nav/route.csv` でも、真犯人逮捕＋シオンが助かる結末に着くことも）
- `make route` は、ナビゲーションモードの道筋（真犯人逮捕＋シオンが助かる、行動の少ない道）を探し直して `data/nav/route.csv` に書く
- `make check-nav` は、openMSX でナビの桃色のポインタだけを見てキーを押し、最後まで遊んで、その結末に着くことを確かめる（20 分ほど）
- `make check` は、openMSX をヘッドレスで動かして、起動・診断画面・音・保存と読み直し・夜を何晩か・
  最終夜の提出から結末とスタッフロールまでを自動で確かめる（設定ファイルのコピーで起動するので、
  openMSX の設定は書き換えない）

## 構成

- `IMPLEMENTATION_SPEC.md` — 実装指示書
- `docs/SCENARIO.md` — 筋書き・人物・手がかり（**ネタバレ**）
- `docs/DECISIONS.md` — 仮決めと仕様からの変更
- `docs/MEMORY_MAP.md` — ROM のページ割り当て（`tools/link_rom.py` が読む）
- `docs/DOC_FORMAT.md` / `REQUEST_FORMAT.md` / `ENDING_FORMAT.md` — 文書・依頼・結末の書き方
- `src/sys/` ハード依存 / `src/core/` ハード非依存（PC で単体テスト）/ `src/ui/` 画面
- `data/scn/*.scn` 夜ごとのシナリオ / `data/doc/*.doc` メール・掲示板・ホームページ / `data/ending.txt` 結末
- `data/bgm/*.mml` OPLL の曲 / `data/pcm/*.py` PCM の合成レシピ / `data/art/*.py` 絵のレシピ /
  `data/text/ui.txt` 画面の文言

音と絵はすべて自作（曲は書き下ろし、PCM と絵はレシピから合成）。録音した声は使っていない。
作中のサービス名・ソフト名・人物名・ドメインも自作で、ドメインは末尾をすべて `.example` にしている。

## ライセンス

MIT © 2026 suzuki-black
