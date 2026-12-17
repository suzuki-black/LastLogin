# タイトルの絵に灰皿とたばこを足す指示書

MSX turboR のゲーム「LAST LOGIN」のタイトルの絵（`data/art/src/title_sc12_v1.png`）に、
**家で使うガラスの灰皿と、そこに置いた火のついたたばこ**を描き足してもらうための指示書。
絵を描く人（AI を使う人・AI そのもの）に渡す。最後の節に、そのまま貼れる英語のプロンプトがある。

この文書にゲームのネタバレは無い。

---

## 0. ひとことで

**今のタイトルの絵はそのままに、電話機の手前の机の上に、ガラスの灰皿を 1 つ置く。
灰皿の縁に火のついたたばこが 1 本のっていて、細い煙がまっすぐ上へ立ちのぼる。**

1998 年（平成 10 年）ごろの家では、たばこは当たり前の物だった。深夜にパソコンへ向かう部屋の、生活の気配として足す。

---

## 1. 頼み方: 描き直しではなく「描き足し」

**今の絵を元の画像として渡し、描き足し（編集・インペイント）で頼む。** 一から描き直してもらわない。

- 理由: ゲームは、モデムの灯 8 個の位置を今の絵から測って、その上に点滅する点を重ねている。
  モニタ・キーボード・モデム・電話機の位置が少しでも動くと、灯がずれる。
- 編集の機能が使えるときは、**下の図の「足す場所」だけを選んで**描かせる。ほかの部分は変えさせない。
- 一から描き直すしかないときは、9 節の「描き直しのときのプロンプト」を使う。そのときは、こちらで灯の位置を測り直す。

---

## 2. 置く場所

**電話機の手前、モデムの右。机の上。**（作者からおまかせされたので、ここに決めた。2026-12-18）

```
 元の絵（1536×1024）
 ┌──────────────────────────────────────────────────────────┐
 │ 窓  ┌────────┐                                           │
 │     │ モニタ │                           ┌──────┐        │
 │     │        │                           │電話機│        │
 │ ┌┐  └────────┘        ┌─────────┐       └──────┘        │
 │ └┘カップ             │モデム ●●●│      ★ 灰皿         │ ← y 470〜560 くらい
 │    ┌──キーボード──┐  └─────────┘                        │
 │    └──────────────┘                                     │
 │ ─────────────── ここより下はゲームで見えない（黒へぼかす） ─────────────── │ ← y 約 565
 │                                                          │
 └──────────────────────────────────────────────────────────┘
```

- **灰皿の中心は、元の絵の座標で、横 1300〜1360・縦 515〜545 あたり。**
  電話機のコードの手前、電話機の台の左下。
- **縦 565 より下はゲームでは黒へぼかすので、灰皿は縦 560 より上に収める。** 灰皿の下の端が、机の手前に寄りすぎないこと。
- **モデム（横 960〜1220、縦 460〜520 あたり）には、灰皿も煙もかぶせない。** 灯が隠れる。
- 煙は電話機の前を、上へまっすぐか、少し左（モニタの方）へ流れる。窓・モニタの画面にはかからない程度でよい。

---

## 3. 描くもの

### 灰皿

- **厚手の透明なガラスの灰皿**（当時の家に一つはあった、重い角形か丸形のもの）。縁にたばこを置く溝が 3〜4 つ。
- 大きさは、手のひらに収まるくらい。**絵の横幅の 6〜8%（元の絵で 90〜120 ドット）**。これより小さいと、ゲームでは消える。
- モニタの青白い光が、ガラスの縁にうっすら映る。
- 中に、吸い殻が 2〜3 本と、灰が少し。

### たばこ

- **火のついたたばこが 1 本、灰皿の溝にのっている**（誰も持っていない。置いたまま）。
- フィルターは茶色（コルク柄）か白。**銘柄の字・マーク・帯は描かない。**
- 先に、少し灰が伸びている。**火の先は小さな橙〜赤の点**で、暗い部屋の中でぽつんと光る。
- **煙は細い 1 本の筋**で、上へ立ちのぼりながら少し揺れて、薄く消えていく。明るすぎない灰色。

---

## 4. 描かないもの

- **人・手・指**（たばこを持つ手も描かない）。人の影も描かない。
- **たばこの箱・マッチ箱・ライター**（字やマークが出やすいので、描かない）。
- 字・数字・ロゴ・銘柄（たばこの紙にも描かない）。
- 煙が部屋いっぱいに広がる・もくもくの煙。煙は細い筋 1 本だけ。
- 火事・焦げ跡・こぼれた灰。
- **今の絵のほかの部分の変更**（モニタの画面・キーボード・モデムとその灯・電話機・カップ・窓・明るさ）。

---

## 5. 色と光

- 今の絵と同じ、暗い紺〜黒の色調。灰皿も暗く、ガラスの縁だけがモニタの光で少し光る。
- 明るい点は、**たばこの火の先（橙〜赤）**だけを足す。
- 煙は、暗い背景の上の薄い灰色。

---

## 6. 技術の制約と、描き方への影響

タイトルの絵は、MSX の自然画のモード（SCREEN 11）で出す。**最終的に横 256 ドット（元の 1/6）まで縮める。**

- 横に並んだ 4 ドットが、色（色合い）を 1 つ共有する。明るさだけは 1 ドットずつ変えられる。
- だから:
  - **煙は、色ではなく明るさの差で見せる**（暗い地の上の、少し明るい筋）。縮めると 1〜2 ドットの幅になるので、細すぎると消える。**元の絵で幅 4〜8 ドットくらいの、柔らかい筋**にしてほしい。
  - **たばこの火は、縮めると 1 ドットほどになる**。こちらで、モデムの灯と同じくパレットの色の点で上書きして、**ゆらゆら明滅させる**予定（絵の上では、小さな橙の点があれば十分）。
  - 灰皿は形と輪郭で見せる。ガラスの細かい反射は消える。

---

## 7. 受け取ったときに確かめること（作者用）

- [ ] 元の絵と重ねて、モニタ・キーボード・モデム（と灯）・電話機・カップ・窓がずれていない
- [ ] 灰皿が電話機の手前にあり、縦 560 より上に収まる
- [ ] モデムの前面に、灰皿も煙もかぶっていない
- [ ] 人・手・たばこの箱・ライター・字・銘柄が無い
- [ ] 火の先が小さな橙の点で、煙が細い筋 1 本
- [ ] 横 256 に縮めて見て、灰皿と煙が分かる（`sips -Z 256 絵.png --out 小.png`）

ずれが無ければ、こちらで `data/art/src/title_sc12_v2.png` として受け取り、灯の位置はそのまま使う。
たばこの火の点の位置は、こちらで測る。

---

## 8. AI に渡すプロンプト（英語。描き足し用）

元の絵を添えて、**灰皿を置く範囲だけを選んで**から使う。

```
Edit the attached image. Keep everything exactly as it is (monitor, keyboard, modem and its green lights, telephone, mug, window, lighting). Only add, on the desk in front of the telephone and to the right of the modem: a heavy clear glass ashtray of a typical 1990s Japanese home, with a few cigarette butts and a little ash inside. One lit cigarette rests in a notch on the ashtray's rim, unattended, with a small glowing orange tip and a single thin wisp of gray smoke rising straight up and fading. The glass rim faintly reflects the blue light of the monitor. Same dark navy lighting and painting style as the rest of the image. No people, no hands, no cigarette pack, no lighter, no text.
```

### 避けてほしいもの（ネガティブプロンプト）

```
people, hand, fingers, holding cigarette, person, silhouette, cigarette pack, matches, lighter, brand, logo, text, letters, thick smoke, smoke filling the room, fire, burn mark, spilled ash, changing the monitor, moving the keyboard, moving the modem, extra objects
```

---

## 9. 描き直しのときのプロンプト（英語。編集ができないとき）

元の絵を参考の画像として添える。**こちらで灯の位置を測り直す手間が出る。**

```
Recreate the attached reference image as closely as possible, with the same composition, objects, positions and lighting: a dark Japanese room late at night in 1998, a beige CRT monitor glowing blue-white showing a chat window, a beige keyboard, a modem with green lights, a beige telephone, a white mug, a window with a curtain on the left. Add only one thing: on the desk in front of the telephone, to the right of the modem, a heavy clear glass ashtray with a few cigarette butts, and one lit cigarette resting on its rim, unattended, with a small glowing orange tip and a single thin wisp of gray smoke rising straight up. No people, no hands, no cigarette pack, no lighter, no text.
Composition: landscape 3:2, same framing as the reference.
```

### よくある外れ方と、足す文

| 外れ方 | 足す文 |
|---|---|
| 手がたばこを持っている | `The cigarette is resting in the ashtray by itself. Nobody is holding it. No hands in the image.` |
| 煙が多すぎる | `Only one very thin, faint line of smoke. The air in the room is clear.` |
| たばこの箱やライターも描かれる | `Only the ashtray and one cigarette. No pack, no lighter, no matches.` |
| 灰皿が小さすぎる・暗すぎて見えない | `The ashtray is clearly visible, about the size of a palm, its glass rim catching the monitor light.` |
| 灰皿がモデムの前に来る | `Place the ashtray to the right of the modem, in front of the telephone. Do not cover the modem's front lights.` |
| ほかの物が変わる・増える | `Do not change, move or add anything else in the image.` |
