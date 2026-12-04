# Touhou 6 Vita port fixed because it was vibecoded and I needed to fix it myself

## Why this repo exists:

basically, Claude (the AI agent used to make the original vita port) made the icon that is used in the Vita's Live Area a 2-bit 128x128 image, the resolution is correct, but the bitrate in the Live Area icon NEEDS to be an 8-bit depth image

And because of this small issue, when you try to install the VPK within your Vita, it simply can't install the package and shows an error (Error 0x8010113D) that is related to .png images in the package, and simply changing the image to an 128x128 8-bit png, it fucking worked, that's why I don't like vibecoding.

## Changes made in this fork

- **The icon is a goofy image of Reimu** instead of the ass AI slop icon that made the whole fucking VPK do not work
- **[TITLE] and [STITLE] changed** **from "Touhou 6 Vita Native"** (that's honestly a very bad name for a homebrew) **just to "Touhou 6 EOSD"**, that is way cleaner and feels more official

Even tough I made those changes, everything else is unchanged compared to the original.

## Testing the fork 
*(which the person who "did" the OG port probably didn't)*

- Tested installation on a OLED PS Vita using VitaShell 2.02.
- The original VPK failed to install with error `0x8010113D`.
- Replacing `sce_sys/icon0.png` with a 128×128, 8-bit PNG allowed the modified VPK to install successfully.

**Note:** The exact root cause has not been independently verified beyond this test.

---
## original version description:

# 東方紅魔郷 PS Vita ネイティブ移植（th06-vita-native）

PS Vita で東方紅魔郷を遊ぶための非公式の移植です。
PSP 版（[th06-psp-native](https://github.com/kan8223-dotcom/th06-psp-native)）と同じゲームロジックを、Vita の GPU（GXM）で直接描いています。

**原作のデータは入っていません。** 遊ぶには、ご自身で持っている原作（Windows 版 東方紅魔郷 1.02h）のファイルが必要です。

English: [README_EN.md](README_EN.md)

## 特徴

- **追加のランタイム不要。** OpenGL ES などの互換層を使わず、GXM を直接使っています。シェーダーはあらかじめコンパイルして VPK に入れてあるので、本体側に追加で入れるものはありません。
- **置くだけで起動。** 原作のフォルダの中身を決まった場所にコピーするだけです。名前の変更や変換はいりません。
- **フォント同梱。** Noto Sans JP（SIL OFL 1.1）を入れてあるので、フォントを用意しなくても遊べます。原作と同じ MS ゴシックにしたい場合だけ、任意で置けます。
- **MIDI（任意）。** Windows の gm.dls を置くと、原作の MIDI モードを Microsoft GS Wavetable Synth（MSGS）の音色で鳴らせます。MSGS の同時発音数（32＋8）では主旋律が切れる場面があるため、96 声で鳴らしています。
- **画面いっぱい。** 640×480 の画面を 960×544 に引き伸ばして表示します。オプションの画面モードを Window にすると 4:3 で表示します。

## 必要なもの

- CFW（HENkaku / Ensō など）の入った PS Vita と VitaShell
- 原作: 東方紅魔郷 1.02h（Windows 版）

## 導入

1. `th06-vita-native.vpk` を VitaShell でインストールします。
2. 原作のフォルダの中身を、`ux0:data/th06/` にそのままコピーします。

   | 必要なもの | |
   |---|---|
   | `紅魔郷CM.DAT` `紅魔郷ED.DAT` `紅魔郷IN.DAT` `紅魔郷MD.DAT` `紅魔郷ST.DAT` `紅魔郷TL.DAT` | 必須 |
   | `bgm/` フォルダ（`th06_01.wav` ほか） | 必須 |
   | `東方紅魔郷.exe` | 任意（アイコン用） |

3. 起動します。足りないファイルがあれば、その名前を画面に表示します（START で終了）。

`東方紅魔郷.exe` を置いておくと、初回起動時にその exe からアイコン（32×32 を 4 倍、ぼかしなし）を取り出して、LiveArea のアイコンに書き込みます。exe はこのためだけに読みます。無くても遊べます（同梱の汎用アイコンのままになります）。

設定・スコア・リプレイは `ux0:data/th06/` に保存されます。

### 任意: MS ゴシック

Windows の `C:\Windows\Fonts\msgothic.ttc` を `ux0:data/th06/` にコピーすると、次の起動から原作と同じ字になります。無いとき、または読めないときは同梱の Noto Sans JP を使います。

### 任意: MIDI（MSGS の音色）

1. Windows の `C:\Windows\System32\drivers\gm.dls` を `ux0:data/th06/` にコピーします。
2. ゲームのオプションで BGM を「MIDI」にします。

gm.dls を置いた後の最初の起動で、紅魔郷の曲で使う音色だけを gm.dls から取り出して `ux0:data/th06/midi-th06.tdsb` を作ります（画面に進み具合を表示します）。2 回目からはこれを読みます。gm.dls が無いときに MIDI を選ぶと、WAV で鳴ります。

`msgothic.ttc`・`gm.dls` と、そこから作られたファイル（`midi-th06.tdsb`）は個人用です。再配布しないでください。

## 操作（PSP 版と同じ）

| ボタン | 動作 |
|---|---|
| 方向キー / 左スティック | 移動 |
| × | ショット / 決定 |
| ○ | ボム / キャンセル |
| □ / L / R | 低速移動 |
| △ | 会話を飛ばす |
| START | ポーズ / メニュー |

## 実機での速さ

PS Vita（CPU 333 MHz / GPU 222 MHz。ゲームが起動時にこのクロックを設定します）で、Normal・霊夢・1〜6 面とエンディングまでを通しで走らせた結果です（BGM は MIDI）。
数字は「1 フレームが 20 ms を超えた回数 / その面のフレーム数」です。面の読み込みのフレームも含みます。

| 面 | 20 ms 超 / フレーム数 |
|---|---|
| 1 | 17 / 8,990 |
| 2 | 3 / 12,473 |
| 3 | 11 / 17,382 |
| 4 | 5 / 18,733 |
| 5 | 8 / 18,567 |
| 6 | 17 / 21,772 |

（2026-10-18 測定）

## 既存の Vita 移植との違い

紅魔郷には [Wavy667/th06-vita](https://github.com/Wavy667/th06-vita) があります。どちらも GensokyoClub の portable 版デコンパイルを元にしています。

| | この移植 | Wavy667/th06-vita |
|---|---|---|
| 描画 | GXM を直接（シェーダーは同梱済み） | vitaGL（OpenGL 互換層）と SDL2（Northfear 版） |
| フォント | Noto Sans JP を同梱（MS ゴシックは任意） | msgothic.ttc（または互換フォント）の用意が必要 |
| BGM | WAV、または gm.dls による MIDI | （README に記載なし） |
| 元にしたもの | PSP 版 th06-psp-native と同じ系統 | GensokyoClub/th06 portable |

## ビルド

[VitaSDK](https://vitasdk.org/)（SDL2・SDL2_image・SDL2_ttf・libvita2d・FreeType・libpng・libwebp・bzip2・zlib を含む標準のパッケージ一式）が必要です。

```sh
export VITASDK=/path/to/vitasdk
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
cmake --build build
```

`build/th06-vita-native.vpk` ができます。シェーダーは `third_party/touhou-modern-vita/shaders/` にソース（.cg）とコンパイル済み（.gxp）の両方があります（[SHADERS.md](third_party/touhou-modern-vita/SHADERS.md)）。

## クレジットとライセンス

- 本体: **GNU GPL v3.0**（[LICENSE](LICENSE)）。元にした [GensokyoClub/th06](https://github.com/GensokyoClub/th06)（portable branch）に準じます。
- 経路: GensokyoClub/th06 → [kan8223-dotcom/th06_ps3](https://github.com/kan8223-dotcom/th06_ps3) → [kan8223-dotcom/th06-psp-native](https://github.com/kan8223-dotcom/th06-psp-native) → この Vita 版。
- `third_party/touhou-modern-vita`（GXM 描画）と `third_party/touhou_dls_common`（gm.dls の MIDI 合成器）: MIT。touhou_dls_common は Microsoft のコードを含みません。利用者の gm.dls を読んで鳴らします。
- 同梱フォント Noto Sans JP: SIL Open Font License 1.1（[licenses/NotoSansJP/](licenses/NotoSansJP/)）。
- 冴風（Saekaze、旧 Swiizyu）さん — Switch ネイティブ移植（[saekaze/touhou-switch](https://github.com/saekaze/touhou-switch)）。この一連の移植のきっかけになりました。
- 静的リンクしているライブラリとそのライセンス: [THIRD_PARTY.md](THIRD_PARTY.md)。詳しいクレジット: [CREDITS.md](CREDITS.md)。

This software uses the FreeType Project font engine.

## 免責

- 東方紅魔郷の著作権は上海アリス幻樂団にあります。この移植は非公式のもので、上海アリス幻樂団とは関係ありません。
- 原作のデータ・exe・音楽、MS ゴシック、gm.dls はこのリポジトリにも VPK にも含まれていません。
- 無保証です（GPL v3.0 第 15・16 条）。上記の原作者・上流のプロジェクトへ、この移植についての問い合わせはしないでください。
