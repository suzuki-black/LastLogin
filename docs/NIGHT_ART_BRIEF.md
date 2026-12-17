# 夜の扉の絵の指示書（SCREEN 11 用）

MSX turboR のゲーム「LAST LOGIN」で、毎晩の始め（「第 1 夜」と日付を出す画面）に使う 1 枚絵の指示書。
絵を描く人（AI を使う人・AI そのもの）に渡す。最後の節に、そのまま貼れる英語のプロンプトがある。

タイトル画面の絵（[TITLE_ART_BRIEF.md](TITLE_ART_BRIEF.md) で頼んだ絵）と対になる。
**タイトルの絵を参考の画像として一緒に渡すと、色と描き方がそろいやすい。**

この文書にゲームのネタバレは無い。

---

## 0. ひとことで

**タイトルの絵と同じ部屋から、窓の外を見た絵。1998 年の冬の深夜、静かな住宅街。
電柱と電線が夜空を横切り、遠くの窓にぽつぽつ明かりが残る。人はいない。**

「今夜も、あの部屋につなぐ」前の、静かで少しさみしい間（ま）。ホラーではない。

---

## 1. ゲームについて（絵の前提）

- 1998 年の日本が舞台。プレイヤーは、深夜にダイヤルアップでつながる小さなチャットの常連になる。
- ゲームは 12 夜に分かれていて、毎晩の始めにこの絵が出る（12 回見る絵）。
- **プレイヤーは現場を見ない。誰の顔も最後まで出さない。** 絵にも人を描かない。
- 当時、インターネットは**電話回線**でつないだ。深夜 23 時から朝 8 時は電話代が定額になるので、みんな夜ふかしでつないでいた。
  電柱と電線（電話線）は、その象徴として描く。

---

## 2. 納めてほしいもの

| 項目 | 指定 |
|---|---|
| 縦横比 | **横 3：縦 2**（横長）。例: 1536×1024 |
| 形式 | PNG |
| 文字 | **絵の中に文字を一切入れない**。看板・標識・表札・ロゴ・署名・透かしも入れない |
| 枚数 | 候補を 3〜4 枚 |
| 余白 | 大事なものは、左右の端から 5% 以上内側に置く |

**最終的に横 256 ドット×縦 124 ラインまで縮める**（元の 1/6 ほど）。細かい描き込みは消える。
**大きな形・はっきりした輪郭・明暗の差**で見せてほしい。横幅の 4% より小さいものは、ほぼ見えなくなる。

---

## 3. 画面の割り付け

使うのは**絵の上の 60%** だけ。下の 40% は切り落とすか、黒へぼかす。
ゲームは絵の下に、夜の番号・日付・操作の説明を字で出す。

```
┌───────────────────────────────────────────┐
│ 夜空（暗い紺）。電線が横切る                 │
│                                           │
│   電柱・家並み・遠くの窓の明かり            │ ← 上の 60%：ここに全部収める
│                                           │
│ 窓の枠・カーテンの端（手前、暗く）           │
├───────────────────────────────────────────┤
│                                           │
│ 窓の下の壁や窓台（ほぼ黒。物を置かない）     │ ← 下の 40%：使わない（黒へぼかす）
│                                           │
└───────────────────────────────────────────┘
```

- 絵の下の端は、ゲームが黒へぼかす。下の 40% には、大事なものも明るいものも置かない。
- 窓の外の景色が主役。手前の窓枠やカーテンは、暗い縁取り程度でよい。

---

## 4. 描くもの

### 必ず描くもの

1. **部屋の内側から見た窓**。アルミサッシの窓枠と、片側に寄せたカーテンの端。手前なので暗い。
2. **窓の外の夜の住宅街**（日本の地方都市の郊外）。
   - 2 階建ての家並み、低いアパート。屋根の形は日本の家。
   - **ほとんどの窓は暗く、2〜4 個の窓にだけ、黄色っぽい明かりが残っている**（みんな寝ている時間）。
3. **電柱と電線**。窓のすぐ外か少し先に電柱が 1 本立ち、電線が何本も夜空を横切る。電線は、ほかの家へも伸びる。
4. **街灯**が 1 本、道の一部をぼんやり照らす。
5. **冬の夜空**。深い紺色で、雲は少し。星は少しだけ（あってもなくてもよい）。

### あってよいもの（入れすぎない）

- 窓ガラスに、部屋の中のモニタの青白い光がかすかに映り込む（タイトルの絵とのつながり）
- 遠くの山の稜線、または遠くの街の明かりがうっすら
- 細い月

---

## 5. 描かないもの

- **人・人の一部**（窓の中の人影・シルエット・手・顔・目）。明かりの付いた窓の中も、人の形は描かない。
- **文字・数字・記号**。看板・標識・表札・電柱の番号札・自動販売機（字が出るので、自動販売機は描かない）。
- **場所を思わせる施設や乗り物**（どこの町か分からない、ありふれた住宅街にしたいので）:
  踏切・線路・電車・駅、学校、病院、お店・商店街・コンビニ、パトカー・救急車・回転灯、時計・カレンダー
- 2000 年代以降の物（LED の街灯の白すぎる光、スマホ、ソーラーパネルなど）
- ホラーの演出（血・幽霊・赤い光・不気味な影・カラス）
- 雨・雪・雷（天気は描かない。晴れた冬の夜）
- 部屋の中の物（モニタ・机・人）。この絵は窓の外を見せる絵。

---

## 6. 色と光

- 全体は**暗い紺〜黒**。タイトルの絵と同じ色調。
- 明るいのは、**家の窓の黄色い明かり（小さな点）と街灯**だけ。
- 電線と電柱は、夜空よりわずかに暗いシルエットで見せる。
- 写実と、平たいイラストの中間くらい。**ドット絵にはしない**（こちらで縮めて減色する）。

---

## 7. 技術の制約と、描き方への影響

タイトルの絵と同じ方式（SCREEN 11。自然画のモード）で出す。

- **横に並んだ 4 ドットが、色（色合い）を 1 つ共有する。明るさだけは 1 ドットずつ変えられる。**
  - 違う色どうしが細かく接すると、境目に色がにじむ。
  - 明るさの差は細かくても残る。
- だから:
  - **電線は、色ではなく明るさの差で見せる**（夜空より暗い線、または街灯に照らされて少し明るい線）。
  - **窓の明かりは、暗い地の上の明るい点**にする。暗い地の上なら、にじみが目立たない。
  - 色の違うものを細かく並べない。

---

## 8. 受け取ったときに確かめること（作者用）

- [ ] 人・人影・シルエットが無い（明かりの付いた窓の中も見る）
- [ ] 字・数字・看板・標識・自動販売機・ロゴが無い（電柱の札、署名や透かしも見る）
- [ ] 踏切・線路・学校・病院・お店・パトカーなどが無い
- [ ] 景色が上の 60% に収まり、下の 40% が暗い
- [ ] 明るいのは窓の明かりと街灯だけ
- [ ] 横 256 に縮めて見て、電柱・電線・家並み・明かりが分かる（`sips -Z 256 絵.png --out 小.png`）

---

## 9. AI に渡すプロンプト（英語）

AI の画像生成は、細かい指示の多くを守らない。**大事な順に短く書いてある。**
タイトルの絵を参考の画像として添えて、「same style as the reference image」と一言足すとよい。
外れたら、下の「よくある外れ方」の文を足して、描き直してもらう。

### プロンプト

```
View from inside a dark Japanese room, looking out through an aluminum-framed window at a quiet suburban residential street on a winter night in 1998. A wooden utility pole stands just outside, with many telephone wires crossing the deep navy night sky and running to the houses. Two-story Japanese houses and a low apartment building; almost all windows are dark, only two to four windows glow with warm yellow light. One street lamp softly lights part of the road. The edge of a curtain and the window frame are dark silhouettes in the foreground. A faint pale-blue reflection of a computer monitor glows on the glass. Calm, lonely, late-night atmosphere. No people.
Composition: landscape 3:2. Everything important is in the upper 60% of the image. The lower 40% is a dark, plain wall below the window, almost black, with nothing on it.
Style: semi-realistic digital painting, soft lighting, smooth gradients, large clear shapes, limited palette (deep navy, black, dark gray, small warm yellow lights). Not pixel art. Same style as the reference image.
```

### 避けてほしいもの（ネガティブプロンプト）

```
people, person, silhouette, figure in window, face, eyes, hands, text, letters, numbers, signs, signboard, street sign, nameplate, vending machine, logo, watermark, signature, railway, train, railroad crossing, station, school, hospital, shop, convenience store, police car, ambulance, red light, clock, calendar, rain, snow, lightning, horror, ghost, crow, neon, modern LED lights, smartphone, pixel art, bright sky, daytime
```

### よくある外れ方と、足す文

| 外れ方 | 足す文 |
|---|---|
| 窓の中や道に人が出る | `The street is completely empty. No people anywhere, not even shadows in the windows.` |
| 看板や字が出る | `No signs, no text, no vending machines. Only houses, the utility pole, wires and one street lamp.` |
| 電線が少ない・電柱が無い | `A prominent wooden utility pole with a dense tangle of telephone wires across the sky, typical of Japanese streets.` |
| 明るすぎる・窓が全部光る | `Very late at night. Almost every window is dark; only two to four small windows are lit.` |
| 部屋の中（机やモニタ）が描かれる | `Show only the window frame and curtain edge in the foreground; the room itself is not visible.` |
| 下半分にも景色が続く | `The bottom 40% of the image is a plain dark wall under the window, almost black.` |
| 欧米の街並みになる | `A typical Japanese residential neighborhood: tiled roofs, narrow road, concrete block walls.` |
