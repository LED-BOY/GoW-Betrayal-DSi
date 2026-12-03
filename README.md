# God of War: Betrayal for Nintendo DSi

A native Nintendo DSi build of the handheld C++ port. It requires the **Sony Ericsson K800i v1.4.20** JAR and a homebrew launcher that can run in **DSi mode**.

## Install

1. Download `betrayal-dsi.nds` and `extract_betrayal.py` from the [releases page](https://github.com/LED-BOY/GoW-Betrayal-DSi/releases).
2. Run the extractor with Python 3.8 or later. On Windows, replace `E:/` with the drive letter of your SD card.

   ```powershell
   python extract_betrayal.py "K800i-1.4.20.jar" "E:/"
   ```

3. Copy `betrayal-dsi.nds` to the SD card. The extractor writes the 31 required banks under `/gow-betrayal/data/`.
4. Open **Betrayal** from your launcher in **DSi mode**. In TWiLight Menu++, highlight the ROM and press **Y** to check its per-game launch settings.

The game's action labels appear at the top of the lower screen. Tap the left or right label to use that action. The top screen scales the area above the action bar to fill its height. In the options or pause menu, **Scale** cycles through Fit, Large, Extra large, and Full width. Extra large is the default for a fresh setup. Existing scale settings are loaded from the SD card.

Saves go in `/gow-betrayal/saves/`.

## Controls

| Button | Action |
| --- | --- |
| D-pad | Move or navigate menus |
| A | Jump or select |
| B | Attack or answer OK prompts |
| Y | Roll or go back |
| X or R | Change weapon |
| L or SELECT | Upgrade or magic menu |
| START | Pause or skip |

## Build from source

Install the devkitPro Nintendo DS development tools, including devkitARM, libnds, Calico, and ndstool. Run these commands from this repository in a devkitPro shell.

```sh
git clone https://github.com/LokiDSx/GoW-Betrayal-PSVita.git upstream
git -C upstream checkout --detach 4c7f68304fbad1fdc1f73ee4114a2975df3aeb79
git -C upstream apply ../dsi/upstream-dsi.patch
git clone --branch v2.0.0-beta2 --depth 1 https://github.com/mostazaniikkkk/Nano-Java.git Nano-Java-2.0.0-beta2
cp -R dsi upstream/dsi
make -C upstream/dsi
```

The build produces `upstream/dsi/betrayal-dsi.nds`. This repository provides the DSi platform code and the patch to apply to the upstream engine. The upstream [notices](https://github.com/LokiDSx/GoW-Betrayal-PSVita/blob/4c7f68304fbad1fdc1f73ee4114a2975df3aeb79/NOTICE.md) describe the shared core's provenance and license scope.

## Optional audio preparation

The ROM plays MIDI through the ARM7 synthesizer by default. For PCM playback, use the audio preparation script with FluidSynth and the [TimGM6mb SoundFont](https://packages.debian.org/stable/timgm6mb-soundfont) after setting up the source tree above. Replace `/path/to/SD` with your SD card root.

```sh
python upstream/dsi/bake_audio.py K800i-1.4.20.jar TimGM6mb.sf2 /path/to/SD/gow-betrayal
```

The JAR, resource banks, and rendered audio are generated or supplied locally.

## Credits

The native build uses [LokiDSx's Vita port](https://github.com/LokiDSx/GoW-Betrayal-PSVita), [Akrgood's PSP port](https://github.com/Akrgood/gow-betrayal-psp), [samioan's C++ game core](https://github.com/samioan/gow-betrayal-remastered), and the [Nano Java ARM7 synthesizer](https://github.com/mostazaniikkkk/Nano-Java).
