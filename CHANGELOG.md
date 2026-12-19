# Changelog

形式は [Keep a Changelog](https://keepachangelog.com/ja/1.1.0/)、バージョンは [SemVer](https://semver.org/lang/ja/) に従う。

## [Unreleased]

### Changed
- タイトル画面を、上に自然画（SCREEN 11）の 1 枚絵、下に字の欄を置く形にした。モデムの灯が点滅する。
- 毎晩の始めの画面（第 n 夜と日付）にも、窓の外の夜の街の 1 枚絵を出すようにした。

## [0.0.1] - 2026-12-14

最初の公開版。第 1 夜から結末まで通して遊べる。いろいろな遊び方での確認は、まだ足りていない。

### Added
- 全 12 夜と 8 つの結末。最終夜に推理を提出し、誰に託すかを選ぶ。
- ダイヤルアップ、チャット（リロード・発言・頼む・退室・自動）、ヘッダ付きのメール、掲示板、個人ホームページと
  ゲストブック、部屋の過去ログ。
- メモ帳（発言単位で写す）と、写したメモを組にして本人に突きつける操作。
- 部屋の人への依頼（頼む相手と、みんなの前か・メールか・ささやきかで結果が変わる）。
- MSX-MUSIC（OPLL）の書き下ろし 18 曲。モデムの接続音・打鍵・クリック・証拠の録音を turboR の PCM で鳴らす。
  タイトルの「音の説明」で、録音の中身を 1 行で出す。
- 2DD フロッピーへのセーブ（夜の終わりに切断すると、次の夜の始めを保存する）。ディスクが無くても遊べる。
- 隠しコンフィグ（サウンドテストと、最良の結末への道を指すナビゲーションモード）。結末を見るとタイトルに「音のテスト」。
- 英語版（`make GAME_LANG=en`）。全部の文を訳し、訳注を [docs/en/NOTES.md](docs/en/NOTES.md) に置いた。
- `make release`: 日本語版と英語版の ROM・空のセーブディスク・ライセンスを zip にまとめる。版は `VERSION` が唯一の定義。

### Known issues
- 実機ではまだ確かめていない（openMSX の FS-A1ST の機種、RAM 256KB と 512KB で確かめた）。

[Unreleased]: https://github.com/suzuki-black/LastLogin/compare/v0.0.1...HEAD
[0.0.1]: https://github.com/suzuki-black/LastLogin/releases/tag/v0.0.1
