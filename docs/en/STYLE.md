# 英語版の訳の決まり（English edition style guide）

`make GAME_LANG=en` で作る英語版の決まり。訳は `data/en/*.tsv`（「日本語<TAB>英語」）と `data/en/ui.txt`。
仕組みは `tools/i18n.py`。訳の無い文字列は日本語のまま出て、`build/untranslated_en.tsv` に場所と一緒に並ぶ。

## 方針

**「1990 年代後半の日本のソフトの英語版」**。舞台も空気も日本のまま、英語圏の人が読める形にする。

- 舞台は日本（神奈川県の架空の汐見市 Shiomi City）。地名・人のハンドル・顔文字は残す。
- 当時の日本のネットの言葉（テレホーダイ・ISDN・グレ電など）は、台詞の中で短く言い添える
  （例: `Telehodai -- the flat-rate night plan, 11pm to 8am`）。詳しい説明は訳注（`docs/en/NOTES.md`）に置く。
- 敬称の「さん」「ちゃん」「くん」は `-san` `-chan` `-kun` として残す（人と人の距離が手がかりになるため）。「警部さん」は `Inspector-san`、警部の「殿」は `Madam` / `Sir` で固い口調に。
  プレイヤーへの `{あなた}さん` は `{あなた}-san`。
- 英語は半角（ASCII）で書く。`{あなた}`（プレイヤーのハンドル）・`{字:①}`（専用の字形）・`{桁:N}`・`{時刻}` の印はそのまま残す。
- システムの表示（`sys` の行）は敬称を付けず、英語のソフトらしく書く（`{あなた} has entered the room.`）。
- 1 行が長くなるのはかまわない（ビルドが折り返す）。ただし選択肢・件名・見出しは短く。

## 名前

| 日本語 | 英語 | 備考 |
|---|---|---|
| シオン | Shion | |
| ハル | Haru | |
| KEN-1 | KEN-1 | |
| ゆきうさぎ | Yukiusagi | 「雪うさぎ」。訳注で説明 |
| 警部 | Inspector | 「警部」は警察の階級。自称警官というハンドルの意味が伝わるように訳す |
| ナツメ | Natsume | |
| ムギ | Mugi | |
| まろん | Maron | |
| 汐見市 | Shiomi City | 汐見駅 Shiomi Station、汐見市民病院 Shiomi City Hospital |
| 3丁目・夜ふかし喫茶 | 3-chome Night Owl Cafe | 「丁目」は日本の住所の単位として残す |
| Virtual Town | Virtual Town | |

## 文体の手がかりを英語でも残す（**最重要**）

偽者を見破る手がかりは文体の違い。日本語の書き分け（SCENARIO.md §2 の文体の決まり）を、英語の書き分けに置き換える。
**日本語で違う書き方は、英語でも違う書き方にする。** 同じ人の書き方は、全部の夜でそろえる。

| 人物 | 日本語の印 | 英語の印 |
|---|---|---|
| シオン | あたし、`(^^;`、半角の `(笑)`、「～」多用、「こんばんわ」 | くだけた小文字中心。語尾に `~`（`heyyy~`）。笑いは半角の `(lol)`。顔文字は `(^^;` だけ。挨拶は `evenin~` |
| 偽シオン 1（妹） | 私、`(^_^;)`、「～」を使わない、です・ます、「兄」と言いかける | 大文字で始め句点を打つ、きちんとした文。`~` を使わない。顔文字は `(^_^;)`。`my bro-- I mean` と言いかける |
| 偽シオン 2（ハル） | あたし（意識して）、`(^^;` を真似る、つい全角の「（笑）」、句点 | `~` や `(^^;` を真似るが、文が整いすぎて句点を打つ。笑いがつい `(laughs)` になる（ハルの癖） |
| ハル | 僕、全角の「（笑）」、丁寧語、句点、気づかい | 丁寧で整った文。句点を打つ。笑いは `(laughs)`。相手を気づかう |
| KEN-1 | オレ、「！！」、「〜っす」 | 勢いのある若者の口調。`!!` を多用（1 つの `!` は使わない）。年上には一応 `-san` を付ける |
| ゆきうさぎ | わたし、`(*^_^*)` `(;_;)`、「…」 | 遠慮がちで、`...` が多い。顔文字は `(*^_^*)` `(;_;)` |
| 警部（Inspector） | 本官、「（爆）」、「〜であります」 | 自分を `this officer` と呼ぶ、固い報告口調（`I hereby report...`）。笑いは `(ROTFL)` |
| ナツメ | 俺、顔文字なし、短い、体言止め | 短い断片。顔文字を使わない。大文字も控えめ |
| ムギ | わたし、`(^o^)`、「〜ね」、部屋の決まり | 面倒見のよい店主の口調。顔文字は `(^o^)` |
| まろん | わたし、`(>_<)`、早口、質問攻め | 質問を重ねる。慌てると文が崩れる。顔文字は `(>_<)` |

- 顔文字（`(^^;` など）は記号そのものが手がかりなので、日本語の原文と同じ字で書く。
- 化けた字（Mac の丸数字が Windows で「・」などになったもの）は、原文と同じ字のまま残す。

## 当時の言葉

| 日本語 | 英語の言い添えの例 |
|---|---|
| テレホーダイ | `Telehodai` (the NTT flat-rate plan for night calls, 11pm-8am) |
| テレホタイム | `Telehodai time` |
| ISDN | `ISDN` (the digital phone line -- faster than a modem) |
| グレ電（灰色の公衆電話） | `a gray payphone` (the ISDN payphones you could plug a laptop into) |
| キリ番 | `kiriban` (a round-number hit on a page counter) |
| 過去ログ | `chat logs` |
| 掲示板 | `message board` |
| ゲストブック | `guestbook` |

## 訳しながら決めたこと（第 1〜2 夜・文書の訳で。ほかの夜もこれにそろえる）

迷ったら、すでに訳した `data/en/*.tsv` を grep して、同じ言葉の訳にそろえる。

- 敬称: `-san` `-chan` `-kun`（`KEN-1-kun`、`Natsume-kun`）。「警部さん」は `Inspector-san`、地の文の「警部」は `the Inspector`。
  警部の「〜殿」は `Madam Yukiusagi` のように固く。警部からプレイヤーへのメールの宛名「{あなた}殿」は `Attention: {あなた}`。
- システムの表示（`sys` の行）は敬称なし: `{あなた} has entered the room.`、`Mugi is away from the keyboard.`
- KEN-1 は `!` や `?` を 1 つだけでは使わない（`!!` `??`）。
- `~` はシオンの印なので、ほかの人（ゆきうさぎ・ムギなど）には使わない（`...` にする）。ただしシオンの偽者は真似をする。
- シオンは小文字で書くが、`Mac` `Windows` は大文字のまま（手がかり）。
- ハルの `(laughs)` は句点の後に置く（`...yourself. (laughs)`）。ほかの人の顔文字の前には句点を打たない。
- ムギ（管理人）は `Mugi (Admin)` / `the admin`。ムギが自分の店では「マスター」→ `Master`。
- ささやき `whispers (one-on-one messages)`、オフ会 `off-kai (an offline meetup)`、交番 `koban (police box)`、
  110番 `110 (the police emergency number)` / `that's our 911`、OL `OL ("office lady")`、捜査一課 `Investigation Division 1 (Homicide)`。
- 本官の一日 `A Day in the Life of This Officer`、警部の部屋 `the Inspector's Room`。
- 汐見の防災無線のチャイム「汐見の歌」は `"Song of Shiomi"`、防災無線は `the town's emergency loudspeakers`。
- 音: 踏切は `kan-kan`、学校のチャイム「キンコンカンコン」は `ding-dong-dang-dong`（「学校のチャイム」と書かない。手がかりのため）。
- 添付のファイル名は英語に（`answer_1128_1702.wav`、`cafeteria_lunch.wav`、`shiomi_crossing.wav`）、見出しは `[Attached] ... (5 sec)`。
- 音の説明（caption）は 56 桁まで。
- 「大学」と「高校」の言い間違い（KEN-1 の年齢の手がかり）は、英語でも分かる言葉で（`homeroom`・`college... class` など）。
- 4 は「死」に通じる、のような日本の言葉遊びは、短く言い添える。

## 第 3〜12 夜・報告・結末の訳で決めたこと

- `~` はシオン（と偽者）だけ。第 1〜2 夜のムギ・ゆきうさぎの `~` も外した（ムギは `!`、ゆきうさぎは `...`）。
- チャットの「管理人」は `keeper`（`the keeper's log`）。人物の欄のムギは `Mugi (Admin)` のまま。
- 「運営」は `the Virtual Town staff`、「運営事務局」は `Virtual Town Operations Office`、偽の運営メールは `the fake staff mail`。
- 「伝言サービス」は `Virtual Town Message Service`（ソフトの文なので敬称なし）。
- 踏切はメールも報告も `kan-kan` にそろえた（`clang` は使わない）。
- 本名は名・姓の順（`Makoto Sugiura`）。
- **偽シオン 1（妹）**の決め手は大文字の `I`（本物は小文字の `i`）。「私」と「あたし」の違いをこれに置き換えた。
- **偽シオン 2（ハル）**はわざと全部小文字で `evenin~.` と書くが、短縮形を使わない硬い文（`i am fine.`）で句点を打ち、笑いがつい `(laughs)` になる。
- ハル・ムギは、シオンの性別が明かされるまで、シオンを `he` / `she` で呼ばない（ハルの「彼は……いえ、彼女は」は `He would never... I mean, she would never`）。
- KEN-1 の言い間違いは `fifth period... I mean, third lecture slot!!`。
- 警部は正体が明かされた後、`(ROTFL)` と `I hereby report` をやめる。告白の文では `this officer` をやめて `I` になる（「本官」から「わたし」へ）。
- 警部の「{あなた}殿」はチャットでは `My good {あなた}`（性別が分からないので Madam / Sir を避ける）。「ハル殿」は `Sir Haru`。警部の「（汗）」は `(sweat)`。
- 25 時などの日本の時刻の書き方は、ファイルで初めて出るとき `25:10 -- 1:10 in the morning` と一度だけ言い添える。
- テレカは `phone card`、度数は `units`。★ は ASCII に無いので `*`。

