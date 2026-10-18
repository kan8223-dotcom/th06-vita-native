# Credits

## 原作

- 上海アリス幻樂団 / ZUN — 東方紅魔郷。原作データはこのプロジェクトに含まれません。

## エンジンと移植の系譜

- [GensokyoClub/th06](https://github.com/GensokyoClub/th06)（portable branch）— 東方紅魔郷 1.02h のデコンパイルと portable 化。本体の GPL v3.0 はこの上流に準じます。
- [kan8223-dotcom/th06_ps3](https://github.com/kan8223-dotcom/th06_ps3)（commit a58159b を起点）— プラットフォーム分離、音声、入力、ファイル処理。
- [kan8223-dotcom/th06-psp-native](https://github.com/kan8223-dotcom/th06-psp-native) — 操作配置、gm.dls の音色セットを作るコード（vita/MidiBuild.cpp）、同梱フォント。
- [Swiizyu/th06-switch](https://github.com/Swiizyu/th06-switch) — portable エンジンの別プラットフォーム実装の参照。

## このプロジェクトのための部品（MIT, Copyright (c) 2026 kan82）

- `third_party/touhou-modern-vita` — GXM の描画（GxmRenderer）と CPU コア割り当て（CoreRuntime）。
- `third_party/touhou_dls_common` — DLS の読み込み、音色サブセット、整数合成器、紅魔郷の MIDI シーケンサ。Microsoft のプログラムや音色データは含みません。gm.dls は利用者が用意します。

## ライブラリ・ツール

- [VitaSDK](https://vitasdk.org/) — ツールチェーン、newlib、pthread-embedded、各ライブラリのパッケージ。
- [libvita2d](https://github.com/xerpi/libvita2d)（Sergi Granell / xerpi）— GXM の初期化とテクスチャ管理、起動時の文字表示。
- SDL2 / SDL2_image / SDL2_ttf、FreeType、libpng、libwebp、zlib、bzip2 — 詳細とライセンスは [THIRD_PARTY.md](THIRD_PARTY.md)。
- [open-shacccg](https://github.com/frangarcj/open-shacccg)（MIT）— 同梱シェーダー（.gxp）のコンパイルに使用。実行ファイルにはリンクしていません。
- Noto Sans CJK JP（Adobe / Google、SIL OFL 1.1）— 同梱フォント。

## 謝辞

- 冴風（Saekaze、旧 Swiizyu）さん — 東方 Project の Switch ネイティブ移植（[saekaze/touhou-switch](https://github.com/saekaze/touhou-switch)）。この一連の移植のきっかけになりました。
- HENkaku / Ensō、VitaShell — Vita homebrew の基盤。
- 移植: kan82、OpenAI Codex、Anthropic Claude。

上記の原作者・上流・参照先は、この移植のサポート窓口ではありません。問い合わせはしないでください。
