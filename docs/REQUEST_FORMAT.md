# 依頼・報告・突きつけの書式（仕様 §7, §8.2）

ここに書く表と文書は `tools/build_scn.py` がシナリオと一緒に読む。条件・効果の書き方はシナリオ（`data/scn/*.scn`）と同じ。

## 1. 依頼の種類（`data/request_types.csv`）

```
id,label,ask,avail
SEE_APT,様子を見に行ってもらう,{相手}さん、シオンさんの様子を見に行ってもらえませんか？,F_SHION_GONE
```
- `label`: 「何を？」の箱に出す文（全角 20 字まで）。
- `ask`: 頼むときの自分の発言（チャットならログに出る。メールなら本文）。`{相手}` は頼む相手のハンドル。1 行（全角 22 字くらい）まで。
- `avail`: その依頼が「何を？」の箱に並ぶ条件（空なら常に）。**その時点で意味のある依頼だけが並ぶ**ようにする（仕様 §7.2）。

## 2. 依頼の結果（`data/requests.csv`）

```
req,npc,via,cond,delay,kind,report,effects
SEE_APT,YUKI,*,trust>=6,+1n,DONE,R_YUKI_APT_OK,set F_APT_SEEN
SEE_APT,YUKI,*,*,0,REFUSE,R_YUKI_APT_NO,panic(YUKI,+1)
SEE_APT,KEN,chat,*,+1n,DONE,R_KEN_APT,set F_APT_SEEN; set F_HARU_ALERT
CHASE,KEN,*,*,+1n,MISSING,R_KEN_GONE,gone(KEN)
```
- **上から最初に合った行**が結果（仕様 §7.2）。`npc` と `via` は `*` で何でも。
- `via`: `chat`（チャットで頼んだ。部屋の全員に見える＝犯人にも）/ `mail`（メールで頼んだ。相手にしか見えないが、返事は次の夜）/ `*`。
- `cond`: 条件。`trust>=6` の `trust` は**頼んだ相手の**信頼度（`trust(YUKI)>=6` と書いてもよい）。`*` は常に。`gone(KEN)` も使える。
- `delay`: 報告が届くまで。`0`（次のリロード）/ `+30m`（30 分後）/ `+1n`（次の夜の始め）。**メールで頼んだときは、短くても次の夜の始め**になる。
- `kind`: `DONE`（やって正しく報告）/ `PARTIAL`（やったが見落とす・誇張する）/ `FAKE`（やっていないのに「やった」と言う）/ `REFUSE`（断る）/ `BLUNDER`（やって事態を悪くする）/ `MISSING`（単独行動して消える）。**画面には出ない**（lint と walk が使う）。FAKE と DONE の報告は見た目で区別できないように書き、区別の材料をシナリオに置く。
- `report`: 届く報告のメール（下の 3）。`-` なら報告なし。
- `effects`: 報告が届いたときの効果。シナリオの効果に加えて `gone(人物)`（消える。その時刻から発言も入室もしなくなる）、`panic(人物,+n)`（動揺）。
- **表に無い組み合わせ**は、人物ごとの断りのメール `R_REFUSE_<人物>_1〜3` のどれか（依頼の種類で決まる。乱数は使わない）が、すぐ（次のリロードで）届く。全部の組み合わせを書こうとしない。
- 同じ相手に同じ依頼は 1 回だけ（2 回目は「何を？」の箱に出ない）。

## 3. 報告のメール（`data/doc/report.doc`）

ふつうのメール（docs/DOC_FORMAT.md）と同じ形で、`date` の代わりに `report` と書く。届く日時は実行のときに決まる。

```
@mail R_YUKI_APT_OK
from YUKI
report
subject 行ってきました
本文
clue C_APT_MAILBOX
@end
```
- 人物ごとの断り: `R_REFUSE_SHION_1`〜`_3`、`R_REFUSE_HARU_1`〜… を全員ぶん（MARON も）。
- 突きつけが外れたとき: `R_SHRUG_<人物>`（「何のこと？」と流す）を全員ぶん。

## 4. 突きつけ（`data/contra.csv`）

メモ帳から 2 件を選んで相手に見せる（チャットで＝みんなの前で / メールで＝その人にだけ）。

```
clue_a,clue_b,npc,via,report,effects
C_FAKE1_STYLE,C_MARON_HOST_SAME,MARON,*,R_MARON_CONFESS,clue C_MARON_SISTER; clue C_SHION_IS_MALE; trust(MARON,+2)
C_KEIBU_110,C_KEIBU_PAGE,KEIBU,chat,R_KEIBU_CAUGHT,clue C_KEIBU_FAKE; trust(KEIBU,-2)
```
- メモの行に付いている手がかり（その行の `clue`）の組で引く。順番は問わない。
- 合わなければ、相手の信頼度が 1 下がり、`R_SHRUG_<人物>` が届く。
- `via` と `effects` は依頼と同じ。チャットで突きつけると、犯人も見ている（`set F_HARU_ALERT` などで表す）。

## 5. シナリオに足した書き方

```
enter SHION by MARON      # シオンとして入室したのは、実はまろん（入室の行のホストはまろんのもの）
chat SHION/MARON 本文     # 話者はシオン、書いたのはまろん（lint は MARON の文体の決まりで見ない。偽者は崩れるのが正しい）
host on                   # ここから入室の行にリモートホストが出る（ムギが設定を変えた）
{字:①}                    # 本文の中の機種依存文字（Windows の丸数字）。漢字ROM に無いので専用の字形で出す
```
条件に `gone(KEN)` を使える。消えた人物の発言・入室・退室は、実行器が自動で出さない（シナリオで一つずつ条件を書かなくてよい）。
