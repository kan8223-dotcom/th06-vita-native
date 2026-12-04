# Touhou 6 Vita port fixed because it was vibecoded and I needed to fix it myself

[🇺🇸 English](README.md) | [🇧🇷 Português (Brasil)](README_PT_BR.md)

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

# Touhou 6 (EoSD) native PS Vita port (th06-vita-native)

An unofficial port of Touhou Koumakyou ~ the Embodiment of Scarlet Devil to the PS Vita.
It runs the same game logic as the PSP port ([th06-psp-native](https://github.com/kan8223-dotcom/th06-psp-native)) and draws with the Vita GPU (GXM) directly.

**No original game data is included.** You need your own copy of the Windows game (version 1.02h).

## Features

- No extra runtime: GXM is used directly (no OpenGL ES layer); the shaders are precompiled and packaged.
- Copy the game folder and play: no renaming or conversion.
- Noto Sans JP (SIL OFL 1.1) is bundled; MS Gothic is optional.
- Optional MIDI: with Windows' gm.dls the MIDI mode plays with the Microsoft GS Wavetable Synth instruments (96 voices).
- 640x480 stretched to 960x544; the Window screen mode in the options shows 4:3.

## Install

1. Install `th06-vita-native.vpk` with VitaShell (HENkaku / Ensō).
2. Copy the contents of your game folder to `ux0:data/th06/`:
   the six `紅魔郷??.DAT` files (CM, ED, IN, MD, ST, TL) and the `bgm/` folder (required),
   and `東方紅魔郷.exe` (optional: on first start its icon is written to the LiveArea icon).
3. Start the game. Missing files are listed on screen (START exits).

Optional: copy `C:\Windows\Fonts\msgothic.ttc` to `ux0:data/th06/` for the original font.
Optional: copy `C:\Windows\System32\drivers\gm.dls` to `ux0:data/th06/` and choose MIDI in the options.
The first start after that builds `midi-th06.tdsb` (the instruments the songs use) with a progress screen.
Without gm.dls, the MIDI setting plays the WAV soundtrack.
These files and anything made from them are for personal use only; do not redistribute them.

## Controls (same as the PSP port)

D-pad / left stick: move. Cross: shot / OK. Circle: bomb / cancel. Square / L / R: focus. Triangle: skip dialogue. START: pause / menu.

## Performance

PS Vita at CPU 333 MHz / GPU 222 MHz (set by the game), Normal, Reimu, stages 1-6 and the ending in one run, MIDI music (2026-10-18).
Frames over 20 ms / frames in the stage (stage loading included):
1: 17 / 8,990, 2: 3 / 12,473, 3: 11 / 17,382, 4: 5 / 18,733, 5: 8 / 18,567, 6: 17 / 21,772.

## Build

Requires [VitaSDK](https://vitasdk.org/) with its standard packages (SDL2, SDL2_image, SDL2_ttf, libvita2d, FreeType, libpng, libwebp, bzip2, zlib).

```sh
export VITASDK=/path/to/vitasdk
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
cmake --build build
```

## Credits and licenses

- The port: GNU GPL v3.0 ([LICENSE](LICENSE)), following [GensokyoClub/th06](https://github.com/GensokyoClub/th06) (portable branch).
  Lineage: GensokyoClub/th06 → kan8223-dotcom/th06_ps3 → kan8223-dotcom/th06-psp-native → this port.
- `third_party/touhou-modern-vita` and `third_party/touhou_dls_common`: MIT.
- Noto Sans JP: SIL Open Font License 1.1 ([licenses/NotoSansJP/](licenses/NotoSansJP/)).
- Saekaze (formerly Swiizyu) — native Switch ports ([saekaze/touhou-switch](https://github.com/saekaze/touhou-switch)); the spark that started this series of ports.
- Statically linked libraries: [THIRD_PARTY.md](THIRD_PARTY.md). Credits: [CREDITS.md](CREDITS.md).

This software uses the FreeType Project font engine.

Touhou Koumakyou is © Team Shanghai Alice. This port is unofficial and not affiliated with Team Shanghai Alice.
