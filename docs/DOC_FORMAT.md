# 文書の書式（メール・掲示板・ホームページ。`data/doc/*.doc`、UTF-8）

`tools/build_scn.py` がシナリオ（`data/scn/*.scn`）と一緒に読む。`#` から行末はコメント（本文の # は ＃ と書く）。
1 つの文書は `@mail` / `@post` / `@page` で始まり、`@end` で終わる。見出しの行（`from` など）の後、最初の本文の行から先は本文。

## 共通

- 本文は 1 行ずつ書く。長い行はビルドが 62 桁で折り返す。空行は段落の区切り（1 行あける）。
- `{あなた}` はプレイヤーのハンドル。化けた字（Mac の丸数字が Windows で化けたもの）は「・」と書く。
- 本文の行の後に `clue C_x` の行を置くと、その直前の行を画面に出したとき手がかり C_x を得る。
- `if 条件` の行（見出し）: 条件を満たすときだけ見える（シナリオの条件と同じ書き方）。
- 日時は `date 2:23:41`（第 2 夜の 23:41）か `date 1998-11-22 14:05`（実際の日時。夜の外なら、その後の最初の夜の始めから見える）。
  24 時を過ぎた夜の時刻は `2:24:30` のように書く（第 2 夜の 0:30）。**作中の日時はこの 2 つの書き方だけで、曜日などはビルドが暦から出す。**

## メール

```
@mail M_HARU_N2                # 文書の名前（M_ で始める）
from HARU                      # 差出人（npc.csv の id。運営などの人物以外は from_name を使う）
from_name Virtual Town 運営事務局 <support@vt-center.ne.jp.example>   # 人物以外の差出人
date 2:23:41
subject 先日はどうも
header Received: from ppp-112.shinjuku.kumonet.or.jp.example            # ヘッダ表示で見える行（何行でも）
本文の 1 行目
本文の 2 行目
@end
```

差出人のアドレス（人物）は `data/npc.csv` の `mail` 列、ホストは `host` 列からビルドが補う。

## 掲示板の書き込み

```
@post ROOM P_ROOM_01           # 掲示板の名前（ROOM = 部屋の掲示板、GUEST_<人物> = その人のゲストブック）と書き込みの名前
who SHION                      # 書いた人物（名前の色とホスト）。人物でなければ書かない
name シオン                    # 表示する名前（なりすましがあるので自由。省略すると who のハンドル）
date 1998-10-03 23:12
host dial23.shiomi.shiominet.ne.jp.example   # 省略すると who の host
本文
@end
```

一覧は新しい書き込みが上。番号（No.）はビルドが掲示板ごとに日時の順に振る。

## ホームページ

```
@page SHION TOP from=2         # サイト（人物の id）とページの名前。from = この内容が見える最初の夜
title シオンのお部屋            # ページの題（アドレス欄の横）
url http://www.shiominet.ne.jp.example/~shion/      # アドレス欄
bg 15                          # 地の色（config.h の COL_*）。書かなければ白（当時のブラウザの既定）
bgm SHION                      # 開いたら鳴らす曲（data/bgm の名前。無ければ書かない）
counter 1234 +12               # アクセスカウンタの初めの値と、1 夜ごとに増える数
updated 1998-11-15             # 最終更新日（このページの、この版の）
status ようこそ～               # ステータスバー（画面の下端）に流す文（当時の JavaScript のよくある飾り）
center 13 ようこそ！ シオンのお部屋へ   # 揃え（left / center / right）と色と本文
left 0 本文の行
image SHION                    # 画像（data/art の名前。left / center / right を付けられる。既定は center）
marquee 14 ＊ ようこそ ＊      # 右から左へ流れる文字（色と本文。1 ページに 1 本。64 桁まで）
link DIARY 日記へ               # 同じサイトのページへのリンク（ページの名前と、出す文字）
link GUEST ゲストブックへ        # GUEST はそのサイトの人物のゲストブック（掲示板の画面へ）
link SITE:HARU ハルさんのページ  # 別のサイトへの相互リンク
@end
```

同じページを夜ごとに変える（日記の更新、カウンタの増え方）ときは、同じ `@page SHION TOP` を `from=` を変えて
もう 1 つ書く。見えるのは `from` が今夜以下のうち最後のもの。

## シナリオの中で情報源を開ける命令（`data/scn/*.scn`）

```
open mail          # メールを読めるようにする
open bbs           # 掲示板
open web SHION     # その人物のホームページ（ブックマークに入る）
open log           # 過去ログ
open memo          # メモ帳
open people        # 人物メモ
```

## 画像（`data/art/*.py`）

`ARTS = [("名前", 関数)]` を定義する。関数は Pillow の `(Image, ImageDraw, ImageFont, 地の色)` を受け取り、
絵（RGB）か、2 枚の絵の列（交互に出して、動く GIF の代わりにする）を返す。幅は 8 ドット、高さは 16 ドットの倍数。
色は画面の 16 色の一番近い色になる（`tools/build_art.py`）。透明にしたいところは「地の色」で塗る
（ページの地の色ごとに別の絵として ROM に入る）。確かめる用の PNG は `build/art_preview/` に出る。
人物の顔は描かない（仕様 §14）。ネットの素材は使わない。

## 作中のドメイン・メールアドレスのルール（DECISIONS #42）

作中の URL・メールアドレス・リモートホストは、**末尾を必ず `.example` にする**（RFC 2606 / 6761 で予約された架空用。
実在の組織と重ならず、将来だれかが取得することもない）。当時らしさは、その前の部分で出す:
`www.shiominet.ne.jp.example/~shion_t/`、`dial23.shiomi.shiominet.ne.jp.example`、`haru-k@kumonet.or.jp.example`。
`.jp` や `.com` などで終わる名前は、それらしく作った架空の名前でも使わない（実在する・将来取得される恐れがあるため）。
どうしても別の形が要るときは、書く前に作者に相談する。
