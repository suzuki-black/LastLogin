# LAST LOGIN

<p align="center">
  <img src="docs/media/title_en.png" width="384" alt="Title screen (English edition)">
  <img src="docs/media/title_ja.png" width="384" alt="タイトル画面（日本語版）">
</p>

> ⚠️ **Work in progress.** Published for feedback and experimentation.
> **開発中の作品です。** フィードバックと実験のために公開しています。

A network armchair-detective mystery for the **MSX turboR**. It is set on the Japanese internet of late 1998.
In a free rental chat room on "Virtual Town", one of the regulars stops logging in. You never leave the screen.
You read the chat logs, the mail, the bulletin board and people's home pages, listen to the sounds that come down
the phone line, and work out what happened.

The game is written in Japanese. An English edition is built from the same source with `make GAME_LANG=en`.

<table>
  <tr>
    <td><img src="docs/media/dialer_ja.png" width="384" alt="Dial-up (Japanese)"><br><sub><b>Dial-up</b> — every night starts with the modem</sub></td>
    <td><img src="docs/media/chat_en.png" width="384" alt="Chat (English)"><br><sub><b>Chat</b> — reload, read, and pick what to say</sub></td>
  </tr>
  <tr>
    <td><img src="docs/media/mail_en.png" width="384" alt="Mail (English)"><br><sub><b>Mail</b> — the headers are evidence too</sub></td>
    <td><img src="docs/media/web_ja.png" width="384" alt="Home page (Japanese)"><br><sub><b>Home pages</b> — guest books, diaries, links</sub></td>
  </tr>
  <tr>
    <td><img src="docs/media/log_ja.png" width="384" alt="Past log (Japanese)"><br><sub><b>Past logs</b> — copy an utterance into the memo pad</sub></td>
    <td><img src="docs/media/memo_en.png" width="384" alt="Memo pad (English)"><br><sub><b>Memo pad</b> — confront people with what you copied</sub></td>
  </tr>
</table>

<sub>Screenshots alternate between the English edition and the original Japanese. / 画面写真は英語版と日本語版を半分ずつ載せています。</sub>

**Language:** [🇬🇧 English](#english) · [🇯🇵 日本語](#japanese)

---

<a name="english"></a>
## English

- [Story](#story)
- [Overview](#overview)
- [Features](#features)
- [Controls](#controls)
- [Requirements](#requirements)
- [Download](#download)
- [Building](#building)
- [Running](#running)
- [Project structure](#project-structure)
- [Documentation](#documentation)
- [Scope & honest positioning](#scope--honest-positioning)
- [Feedback](#feedback--contributing)
- [Credits](#credits)
- [License](#license)
- [Disclaimer](#disclaimer)

### Story

> November 1998. Every night after eleven, when the flat-rate phone time starts, the regulars of a small chat
> room gather at the **3-chome Night Owl Cafe** on Virtual Town.
>
> One of them, **Shion**, said "On Saturday I'm meeting someone", and then stopped logging in.
>
> Nobody in the room knows Shion's real name, face or address. All you have is what is on the screen.

### Overview
- **Platform:** MSX turboR (a 1 MB ASCII8 MegaROM). It stops with a message on any other machine.
- **Genre:** Single-player adventure / mystery. Everything happens on the screen of a 1998 home computer.
- **Structure:** 12 nights and 8 endings. On the last night you submit your deduction and choose whom to trust
  with it.
- **Language:** Japanese. The English edition (`make GAME_LANG=en`) translates every line; the translator's notes
  in [docs/en/NOTES.md](docs/en/NOTES.md) explain the late-1990s Japanese internet without spoilers.

### Features
- **The 1998 internet, played straight.** Each night you dial up and enter the room, and the chat moves only
  when you reload. Each reload costs a little time on the phone line.
- **Read everything.** Mail (with headers), the bulletin board, personal home pages and their guest books,
  and the room's past logs. Select any utterance and copy it into the memo pad.
- **Ask, and choose how to ask.** You can ask people in the room to look into things. Who you ask, and whether
  you ask in front of everyone, by mail or in a whisper, changes what comes back.
- **Confront.** Put copied memos together and show them to the person they concern.
- **Sound as evidence.** The modem handshake, typing and clicks are turboR PCM, and so are the recordings
  that turn out to matter. The title screen's "Sound Captions" option prints one line describing what each
  recording contains.
- **Music:** 18 original tracks for MSX-MUSIC (OPLL).
- **Hidden settings.** On the title screen, press ↑↑↓↓←→←→ followed by keyboard **B**, **A**. It has a sound
  test and a **navigation mode** that points a pink cursor at the next step on a short route to the best ending.
- Seeing any ending adds a **Sound Test** to the title screen.

### Controls
Keyboard (arrow keys, Space, Esc, number keys) or a joystick. The bottom line of each screen lists the keys
that work there.

| Input | What it does |
|-------|--------------|
| Arrow keys | Choose |
| Space | Decide; on a reading screen, follow a link, copy to the memo pad or play an attached recording |
| Esc | Back |
| ← → or 1–4 (chat) | Buttons: reload, say, ask … |
| ↑ ↓ (chat) | Scroll back through the log |
| 1 (mail) | Show the headers |

### Requirements
- **Target hardware: MSX turboR only** (FS-A1ST / FS-A1GT). It runs on an unexpanded 256 KB machine.
- The turboR system ROM is copyrighted and is **not** included.
- Development and automated testing are done in [openMSX](https://openmsx.org/), with a machine built from a
  dumped turboR BIOS, on both 256 KB and 512 KB machines.
- **It has not yet been played on real hardware.** The author's FS-A1ST is out of service for now.
- Saving uses a 2DD floppy disk (`LLSAVE.DAT` in the root). The game can be played without one. Leaving the
  room at the end of a night saves the start of the next night.

### Download
The ROMs are on the [Releases page](https://github.com/suzuki-black/LastLogin/releases/latest). The zip holds
`LastLogin [ASCII8].rom` (Japanese) and `LastLogin (English) [ASCII8].rom`, both 1 MB ASCII8 MegaROM images, and
an empty save disk, `LastLogin save.dsk`. They need an MSX turboR (or openMSX with a turboR machine).

### Building
Requires:
- [SDCC](https://sdcc.sourceforge.net/) 4.x;
- Python 3 with Pillow;
- GNU make, and gcc for the unit tests.

The test scripts also need openMSX.

```bash
make
```

This produces `bin/LastLogin.rom` (ASCII8) and an empty save disk, `bin/save.dsk`.

```bash
make GAME_LANG=en
```

This produces the English edition, `bin/LastLogin_en.rom`.

Checks:
- `make test` — runs the hardware-independent parts (the scenario VM, saving, ending rules) on the PC.
- `make lint` — checks the scenario text (each character's typing habits) and the request tables.
- `make walk` — plays every night at random thousands of times, checking that all 8 endings can be reached and
  that there are no dead ends.
- `make check` — runs openMSX headless: boot, the diagnostics screen, sound, save and reload, several nights,
  and the last night through the ending and the staff roll.
- `make check-nav` — plays the whole game in openMSX by following only the navigation mode's cursor
  (about 20 minutes).

### Running
Under openMSX, with a turboR machine (`Panasonic_FS-A1ST` or `Panasonic_FS-A1GT`, which need their system ROMs):

```bash
openmsx -machine Panasonic_FS-A1ST -carta bin/LastLogin.rom -romtype ASCII8 -diska bin/save.dsk
```

On a real turboR you need a way to load a 1 MB ASCII8 MegaROM image, such as a flash cartridge.

### Project structure
```
src/sys/       hardware: VDP, text, OPLL and PCM drivers, disk, input
src/core/      hardware-independent: scenario VM, save, ending rules, past-log replay (unit-tested on the PC)
src/ui/        screens: title, dialer, chat, mail, browser, memo pad, verdict, ending
data/scn/      the scenario, one file per night
data/doc/      mail, bulletin board and home pages
data/en/       the English translation
data/bgm/      music (MML for OPLL)
data/pcm/      recipes that synthesize the PCM sounds
data/art/      recipes that draw the graphics
tools/         build tools (scenario and document compilers, ROM linker, lint)
tests/         unit tests and the random walker
openmsx/       openMSX test scripts (make check, make check-nav)
docs/          scenario, decisions and format notes
```

### Documentation
> ⚠️ **Spoilers.** The source data (`data/`) and most of these documents reveal the truth of the story. Play the
> game first. The translator's notes are the one document written to be spoiler-free.

- **[Implementation spec / 実装指示書](IMPLEMENTATION_SPEC.md)** — the original design. **Spoilers.**
- **[Scenario](docs/SCENARIO.md)** — the truth, the characters and the clues. **Full spoilers.**
- **[Decisions](docs/DECISIONS.md)** — provisional choices and changes from the spec, with reasons. **Spoilers.**
- **[Development log / 開発記録](docs/開発記録.md)**.
- **[CHANGELOG](CHANGELOG.md)**.
- **[Memory map](docs/MEMORY_MAP.md)** — ROM page assignment (read by `tools/link_rom.py`).
- **Formats:** [documents](docs/DOC_FORMAT.md), [requests](docs/REQUEST_FORMAT.md), [endings](docs/ENDING_FORMAT.md) (**spoilers**).
- **English edition:** [translator's notes](docs/en/NOTES.md) (no spoilers), [style guide](docs/en/STYLE.md) (**spoilers**).

### Scope & honest positioning
- **The point is the atmosphere of 1998.** Waiting for the modem, reloading the chat, and reading other people's
  home pages late at night. The game is built around that, not around puzzle difficulty.
- **It is still in development** (final polishing). The whole game can be played from the first night to every
  ending.
- It has been tested only in openMSX so far.

### Feedback & Contributing
This is an experimental work released for feedback. Please use GitHub Issues to report bugs or share
impressions. Pull requests are welcome for clearly scoped fixes.

### Credits
- **Original Concept / Planning / Direction:** suzuki-black
- **Scenario:** suzuki-black × Claude Code (Anthropic Claude)
- **Program / Graphics / Music:** Claude Code (Anthropic Claude). All music is original and copied from no
  existing work.
- **Sound effects and recordings:** synthesized from recipes in `data/pcm/`. No recorded voices or sound
  libraries are used.

### License
**MIT** © 2026 suzuki-black. See [LICENSE](LICENSE).

### Disclaimer
LAST LOGIN is a work of fiction. The people, chat services, providers, software, the city of Shiomi and its
places are all invented. Every domain and mail address in the game ends in `.example`. Real product and service
names of the period (such as Mac, Windows, ISDN and Telehodai) appear only as background, and the game is not
affiliated with or endorsed by their owners. It is not affiliated with any existing game, company or
organisation.

---

<a name="japanese"></a>
## 日本語

- [あらすじ](#あらすじ)
- [概要](#概要)
- [特徴](#特徴)
- [操作](#操作)
- [動作環境](#動作環境)
- [ダウンロード](#ダウンロード)
- [ビルド](#ビルド)
- [実行](#実行)
- [ディレクトリ構成](#ディレクトリ構成)
- [ドキュメント](#ドキュメント)
- [位置づけ](#位置づけ正直な自己評価)
- [フィードバック](#フィードバック)
- [クレジット](#クレジット)
- [ライセンス](#ライセンス)
- [免責](#免責)

### あらすじ

> 1998 年 11 月。毎晩 11 時、テレホタイムが始まると、無料レンタルチャット「Virtual Town」の
> 小さな部屋「**3 丁目・夜ふかし喫茶**」に常連が集まってくる。
>
> その一人、**シオン**は「土曜日、ある人と会うの」と書いたあと、ログインしなくなった。
>
> 部屋の誰も、シオンの本名も顔も住所も知らない。手がかりは、画面の中にあるものだけ。

### 概要
- **対応機種:** MSX turboR 用ソフト（1MB の ASCII8 メガROM）。ほかの機種では「turboR 専用です」と出して止まります。
- **ジャンル:** 1 人用のアドベンチャー（推理）。すべてが 1998 年のパソコンの画面の中で進みます。
- **構成:** 全 12 夜、結末は 8 つ。最終夜に推理を提出し、それを誰に託すかを選びます。
- **言語:** 日本語。英語版（`make GAME_LANG=en`）は全部の文を訳してあります。当時の日本のネットの言葉は、
  訳注 [docs/en/NOTES.md](docs/en/NOTES.md)（ネタバレなし）で説明しています。

### 特徴
- **1998 年のネットをそのまま遊ぶ。** 毎晩ダイヤルアップで部屋に入り、リロードしないとチャットは進みません。
  リロードのたびに、電話の時間が少しずつ過ぎます。
- **何でも読める。** ヘッダ付きのメール、掲示板、個人ホームページとゲストブック、部屋の過去ログ。
  どの発言も選んでメモ帳に写せます。
- **頼む。頼み方も選ぶ。** 部屋の人に調べものを頼めます。頼む相手と、みんなの前か・メールか・ささやきかで、
  返ってくるものが変わります。
- **突きつける。** 写したメモを組にして、本人に突きつけます。
- **音も証拠。** モデムの接続音・打鍵・クリック、そして証拠になる録音は turboR の PCM です。タイトルの
  「音の説明」を入にすると、録音を鳴らした後に、何が聞こえたかを 1 行で出します。
- **曲:** MSX-MUSIC（OPLL）の書き下ろし 18 曲。
- **隠しコンフィグ。** タイトルで ↑↑↓↓←→←→ に続けてキーボードの **B**、**A** を押すと入れます。
  サウンドテストと、最良の結末への短い道の次の行動を桃色のポインタで指す**ナビゲーションモード**があります。
- 結末を 1 つでも見ると、タイトルに「音のテスト」が出ます。

### 操作
キーボード（カーソルキー・SPACE・ESC・数字キー）か、ジョイスティック。画面の下の行に、その画面で使えるキーが出ます。

| 入力 | 働き |
|------|------|
| カーソルキー | 選ぶ |
| SPACE | 決める。読む画面では、リンクをたどる／メモ帳に写す／添付の録音を鳴らす |
| ESC | 戻る |
| ←→ か 1〜4（チャット） | ボタン（リロード・発言・頼む など） |
| ↑↓（チャット） | ログを読み返す |
| 1（メール） | ヘッダを出す |

### 動作環境
- **MSX turboR 専用**（FS-A1ST / FS-A1GT）。増設していない RAM 256KB の機械で動きます。
- turboR 本体 ROM は著作物のため**同梱していません**。
- 開発と自動テストは [openMSX](https://openmsx.org/) で、**実機 BIOS を吸い出した機種定義**を使い、
  256KB と 512KB の両方の機械で行っています。
- **実機ではまだ遊べることを確かめていません。** 作者の FS-A1ST がいま故障しているためです。
- セーブは 2DD フロッピー（ルートの `LLSAVE.DAT`）。無くても遊べます。夜の終わりに切断すると、次の夜の始めを保存します。

### ダウンロード
ROM は [Releases のページ](https://github.com/suzuki-black/LastLogin/releases/latest)にあります。zip の中身は、
日本語版の `LastLogin [ASCII8].rom` と英語版の `LastLogin (English) [ASCII8].rom`（どちらも 1MB の ASCII8 メガROM イメージ）と、
空のセーブ用ディスク `LastLogin save.dsk` です。MSX turboR（または turboR の機種を使う openMSX）で動きます。

### ビルド
必要なもの:
- [SDCC](https://sdcc.sourceforge.net/) 4.x
- Python 3（Pillow）
- GNU make、単体テスト用の gcc

検証スクリプトには openMSX も使います。

```bash
make
```

`bin/LastLogin.rom`（ASCII8）と、空のセーブ用ディスク `bin/save.dsk` ができます。

```bash
make GAME_LANG=en
```

英語版の `bin/LastLogin_en.rom` ができます。

確かめるためのコマンド:
- `make test` — ハードに依らない部分（シナリオの実行器・セーブ・結末の判定など）を PC で確かめる。
- `make lint` — シナリオの文章（人物ごとの書き癖）と依頼の表を確かめる。
- `make walk` — 全部の夜を乱択で何千回も遊んで、8 つの結末すべてに着く道があり、詰みが無いことを確かめる。
- `make check` — openMSX をヘッドレスで動かして、起動・診断画面・音・保存と読み直し・夜を何晩か・
  最終夜の提出から結末とスタッフロールまでを自動で確かめる。
- `make check-nav` — openMSX でナビゲーションモードのポインタだけを見て最後まで遊ぶ（20 分ほど）。

### 実行
openMSX では turboR の機種（`Panasonic_FS-A1ST` や `Panasonic_FS-A1GT`。本体 ROM が必要）で動かします:

```bash
openmsx -machine Panasonic_FS-A1ST -carta bin/LastLogin.rom -romtype ASCII8 -diska bin/save.dsk
```

実機の turboR で動かすには、フラッシュカートリッジなど、1MB の ASCII8 メガROM イメージを読み込める手段が必要です。

### ディレクトリ構成
```
src/sys/       ハード依存: VDP、文字、OPLL と PCM のドライバ、ディスク、入力
src/core/      ハード非依存: シナリオの実行器、セーブ、結末の判定、過去ログの再生（PC で単体テスト）
src/ui/        画面: タイトル、ダイヤラ、チャット、メール、ブラウザ、メモ帳、推理、結末
data/scn/      夜ごとのシナリオ
data/doc/      メール・掲示板・ホームページ
data/en/       英語版の訳
data/bgm/      曲（OPLL の MML）
data/pcm/      PCM を合成するレシピ
data/art/      絵を描くレシピ
tools/         ビルドの道具（シナリオと文書のコンパイラ、ROM のリンカ、lint）
tests/         単体テストと乱択の試走
openmsx/       openMSX の検証スクリプト（make check・make check-nav）
docs/          筋書き・決めたこと・書き方の説明
```

### ドキュメント
> ⚠️ **ネタバレ注意。** ソースのデータ（`data/`）と、ここに挙げた文書のほとんどに、物語の真相が書いてあります。
> 先に遊んでください。ネタバレを書かないように作ってある文書は、訳注だけです。

- **[実装指示書](IMPLEMENTATION_SPEC.md)**: 最初の設計。**ネタバレあり。**
- **[筋書き](docs/SCENARIO.md)**: 真相・人物・手がかり。**ネタバレをすべて含みます。**
- **[決めたこと](docs/DECISIONS.md)**: 仮決めと仕様からの変更、その理由。**ネタバレあり。**
- **[開発記録](docs/開発記録.md)**。
- **[CHANGELOG](CHANGELOG.md)**。
- **[メモリマップ](docs/MEMORY_MAP.md)**: ROM のページ割り当て（`tools/link_rom.py` が読む）。
- **書き方:** [文書](docs/DOC_FORMAT.md)・[依頼](docs/REQUEST_FORMAT.md)・[結末](docs/ENDING_FORMAT.md)（**ネタバレあり**）。
- **英語版:** [訳注](docs/en/NOTES.md)（ネタバレなし）・[訳の決まり](docs/en/STYLE.md)（**ネタバレあり**）。

### 位置づけ（正直な自己評価）
- **主題は 1998 年の空気です。** モデムの接続を待ち、チャットをリロードし、夜中に他人のホームページを読む。
  謎の難しさより、その手触りを中心に組んでいます。
- **まだ開発中**（仕上げの段階）です。第 1 夜から全部の結末まで、通して遊べます。
- 確かめているのは、いまのところ openMSX だけです。

### フィードバック
本作はフィードバックのために公開している実験的な作品です。不具合報告や感想は GitHub Issues でお願いします。
範囲の明確な修正の Pull Request も歓迎します。

### クレジット
- **原案・企画・ディレクション:** suzuki-black
- **シナリオ:** suzuki-black × Claude Code（Anthropic Claude）
- **プログラム／絵／音楽:** Claude Code（Anthropic Claude）。曲はすべてオリジナルで、既存楽曲のコピーではありません。
- **効果音・録音:** `data/pcm/` のレシピから合成しています。録音した声や音素材は使っていません。

### ライセンス
**MIT** © 2026 suzuki-black。詳細は [LICENSE](LICENSE) を参照してください。

### 免責
本作はフィクションです。人物、チャットサービス、プロバイダ、ソフトウェア、汐見市とその場所は、すべて架空のものです。
作中のドメインとメールアドレスは、すべて末尾が `.example` です。当時の実在の製品・サービス名（Mac、Windows、
ISDN、テレホーダイなど）は時代の背景としてだけ登場し、その権利者とは関係がなく、推薦を受けたものでもありません。
実在のゲーム・企業・団体とも関係ありません。
