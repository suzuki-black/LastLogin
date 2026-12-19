# MEMORY_MAP — ASCII8 ページ割り当て表

`tools/link_rom.py` がこの表を読んで `bin/LastLogin.rom` を組み立て、
`src/data/rompages.h`（`#define PAGE_<名前> n`、範囲の行は `PAGE_<名前>0` と `PAGES_<名前>`）を生成する。
**表を書き換えたら make し直す。**

- 1 ページ = 8KB。128 ページ（1MB）。予算は仕様 §2.1（カーネル・ホット 2 / コード 16（うち予備 5）/ シナリオ 6 /
  テキスト 40 / PCM 40 / BGM 3 / 絵 12 / タイトルの絵 4 / 夜の扉の絵 4 / 空き 1）。`make` の最後に用途ごとの使用ページを出す。
- ページ 0 以外の先頭 16 バイトは**ページ見出し**: `[ページ番号, 'L', 'L', 'P', 種別, FFh×11]`。
  中身はオフセット 16（窓の先頭 + 10h）から置く。診断画面のバンク試験はこの見出しを読む。
- 種別: 0=空き 1=コード 2=データA 3=データB
- ソース `kernel` は SDCC のリンク結果のうち 0x4000-0x5FFF（バンクに載せないソース全部）。
- ソース `hot: <ファイル…>` は RAM で実行するコード（領域 `_HOT`、RAM の CC00h にリンク）。
  起動時に `main` が最初に CC00h〜D9DFh（最大 3,552 B）へ写す（前作 DECISIONS #72）。D9E0h〜D9FFh は文字の色の表。
  静的 RAM（C000h〜）は CC00h を越えてはいけない。スタックは DA00h〜HIMEM（DE67h）。
- ソース `code: <ファイル…>` はコードバンク（領域 `_BANKn`、0xn6010 にリンク）。
  別バンクの関数は `FAR(...)` で定義し、カーネルの中継を通して呼ぶ（`src/far.h`、前作 DECISIONS #14）。
  直接呼ぶとリンクは通るが実行時に別物へ飛ぶので、`tools/check_banks.py` がビルド時に止める。
- 範囲の行のソースに `{n}` があれば、範囲の n 番目のページに `build/…{n}…` を置く（まだ無いページは空き）。
- `-` は空き（FFh 埋め）。データのページは中身をそのまま置く（+10h から）。
- 窓の使い分け: 6000h = コード / 8000h = データA（BGM の割り込みが一時的に借りる）/
  A000h = データB（文字列。PCM の再生も一時的に借りる）。

| page | 窓 | 名前 | ソース | 説明 |
|---|---|---|---|---|
| 0 | 4000h 固定 | KERNEL | kernel | 起動・sys/・画面の共通部品・中継・文書の判定（core/doc.c）と条件の評価（core/scn_cond.c）。どちらもいくつものバンクから呼ぶため（DECISIONS #45） |
| 1 | RAM CC00h へ | HOTCODE | hot: src/sys/pcm_asm.s src/sys/text.c src/sys/vdp_asm.s src/sys/kanji_asm.s | RAM で実行するコード。窓を切り替えながら流す PCM、文字と VDP（R800 はカートリッジ ROM のコードが RAM より遅い） |
| 2 | 6000h コード | UI_DEBUG | code: src/ui/diag.c src/ui/diag_text.c src/ui/diag_sound.c | 診断画面（タイトルで ESC） |
| 3 | 6000h コード | UI_START | code: src/ui/title.c src/ui/dialer.c src/ui/juke.c | タイトル・ダイヤラ・音のテスト（クリア後） |
| 4 | 6000h コード | CORE_SAVE | code: src/core/save.c src/core/fat12.c src/ui/savedisk.c src/sys/rtc.c | セーブ（LLSAVE.DAT）・本体の時計 |
| 5 | 6000h コード | CORE_SCN | code: src/core/scn_vm.c src/core/request.c src/core/ending.c | シナリオの実行器、依頼と突きつけの解決、結末の判定 |
| 6 | 6000h コード | UI_CHAT | code: src/ui/chat.c src/ui/chat_draw.c | チャット画面 |
| 7 | 6000h コード | UI_DESK | code: src/ui/popup.c src/ui/desktop.c src/ui/nightcard.c src/ui/name.c | 選択の箱・切断と保存・デスクトップ・夜の扉・ハンドル入力 |
| 8 | 6000h コード | UI_VIEW | code: src/ui/view.c | 行を読む画面（過去ログの再生はバンク 12 から FAR で） |
| 9 | 6000h コード | UI_INFO | code: src/ui/lists.c src/ui/people.c src/ui/memo.c src/ui/verdict.c | 受信箱・掲示板・ブックマーク・過去ログの一覧、人物メモ、メモ帳、推理の提出（メモ帳の行を同じバンクで描く） |
| 10 | 6000h コード | UI_ANIM | code: src/ui/anim.c src/ui/ring.c src/ui/nav.c | ページの飾りの動き（流れる文字・画像）、範囲を滑らかに送る輪 |
| 11 | 6000h コード | BGM | code: src/sys/bgmdrv.c | OPLL の BGM と効果音のドライバ（割り込みの入口が窓 6000h をこのバンクに切り替えて呼ぶ） |
| 12 | 6000h コード | UI_END | code: src/ui/ending.c src/core/replay.c | 結末・最終ログインの一覧・スタッフロール、過去ログの再生（バンク 8 があふれたので移した。DECISIONS #72） |
| 13-17 | 6000h コード | - | - | コード（予備） |
| 18-21 | A000h データB | NIGHTPIC | build/night{n}.bin | 夜の扉の絵（SCREEN 11 の 256x124。data/night/pic.bin。作りはタイトルの絵と同じ。DECISIONS #77） |
| 22-27 | 8000h データA | SCN | build/scn{n}.bin | シナリオのバイトコードと表（Phase 1） |
| 28-67 | A000h データB | TEXT | build/text{n}.dat | 文字列の目次と本体（続いていること。text.c は TEXT0 + n を開く）。目次が 2,724 本を超える集まり（シナリオの文字列）は、目次を続くページに分ける（DECISIONS #54） |
| 68-107 | A000h データB | PCM | build/pcm{n}.bin | PCM の素材（tools/gen_pcm.py。続けて詰め、ページをまたぐ） |
| 108-110 | 8000h データA | BGMDATA | build/bgm{n}.bin | OPLL の曲データ（割り込みから窓 A に載せて読む。tools/mml.py） |
| 111-122 | A000h データB | ART | build/art{n}.bin | ホームページの画像（tools/build_art.py。地の色ごと。ART0 の先頭に目次） |
| 123-126 | A000h データB | TITLEPIC | build/title{n}.bin | タイトルの絵（SCREEN 11 の 256x124。data/title/pic.bin を tools/build_title.py が分ける。1 ページ 31 ライン。DECISIONS #76） |
| 127 | - | - | - | 空き |
