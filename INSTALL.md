# Installation (Nintendo Switch)

## What you need

- A Switch running homebrew (Atmosphère), with the Dekopon-DekUI `.nro`.
- A decrypted Majora's Mask 3D **USA v1.1** game-card dump in `.cci` or `.3ds` format, from a card with v1.1 preinstalled.
- A PC with Python 3.9 or newer for the one-time setup step. Horizon cannot run the desktop setup helper, so the game resources are built on the PC.

Project Restoration and the required HUD layouts are included in this repository. Optional custom texture packs are separate.

## 1. Prepare the SD card on a PC

From a checkout of this repository (or the `tools` and `resources` folders of a release):

```sh
python3 tools/mm3d/prepare_switch_release.py --rom /path/to/mm3d.cci --output /path/to/sd-card
```

`--output` can be the SD card itself or any folder whose contents you then copy to the SD card root. The script:

- checks that the game is the supported USA v1.1 dump;
- builds the Restoration/HD HUD mod in `switch/dekopon-dekui/load/mods/0004000000125500/`;
- extracts the original layouts DekUI needs to `switch/dekopon-dekui/setup/original/`;
- installs default DekUI settings in `switch/dekopon-dekui/config/mm3d-local/` (existing settings are kept);
- copies the game to `switch/dekopon-dekui/roms/mm3d.cci` (skip with `--skip-rom` if it is already there).

Re-run the script after updating Dekopon-DekUI so the game resources match the new release. It replaces only the mod and setup files; saves and settings are untouched.

## 2. Install the app

Copy `dekopon-dekui.nro` to `sdmc:/switch/` (or any folder the Homebrew Menu scans) and launch it. Dekopon-DekUI keeps its data in `sdmc:/switch/dekopon-dekui/`, separate from a regular Dekopon install, so the two can be used side by side.

Launch the game from the library. Dekopon-DekUI starts in the single-screen (top screen only) layout, and Majora's Mask 3D always boots that way. You can switch layouts from the quick menu for the current session; the layout is not saved between launches.

## Controls

- **L + R + Minus**: open or close the DekUI settings (General, Graphics, HUD, Difficulty, Restoration, QOL, Audio, Controls, About). Navigate with the D-pad or left stick, **A** to select, **B** to go back, **L/R** to switch tabs, **+** to close. In handheld mode you can also use the touchscreen.
- **+ and -**: Dekopon's quick menu (save states, layouts, remapping, cheats). **Configure controller** in the DekUI Controls tab opens this menu.
- **ZR + SELECT** (Minus), or a left-stick click if enabled, hides or shows the minimap during gameplay.

Game touchscreen input is disabled while DekUI's single-screen presentation is active.

## Translations

To import a fan translation, copy its translated `romfs` folder to `sdmc:/switch/dekopon-dekui/dekui/translation/romfs`, then choose **Import translation folder** in the DekUI QOL tab and restart the game.

## Updates and saves

Back up `sdmc:/switch/dekopon-dekui/` before updating. The in-app updater is disabled in this build so it can never replace Dekopon-DekUI with a regular Dekopon release; download new releases manually.
