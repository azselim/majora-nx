# Installation (Nintendo Switch)

## What you need

- A Switch running homebrew (Atmosphère), with the Majora NX `.nro`.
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
- builds the Restoration/HD HUD mod in `switch/majora-nx/load/mods/0004000000125500/`;
- extracts the original layouts DekUI needs to `switch/majora-nx/setup/original/`;
- installs default DekUI settings in `switch/majora-nx/config/mm3d-local/` (existing settings are kept);
- copies the game to `switch/majora-nx/roms/mm3d.cci` (skip with `--skip-rom` if it is already there).

Re-run the script after updating Majora NX so the game resources match the new release. It replaces only the mod and setup files; saves and settings are untouched.

## 2. Install the app

Copy `majora-nx.nro` to `sdmc:/switch/` (or any folder the Homebrew Menu scans) and launch it. Majora NX keeps its data in `sdmc:/switch/majora-nx/`, separate from a regular Dekopon install, so the two can be used side by side.

Majora NX boots straight into `roms/mm3d.cci` when it finds it, and quitting the game returns to the game list. Turn this off with **Settings > General > Boot Game On Launch**. **Screen Layout** defaults to **Top screen only**. It is a normal saved setting: change it in **Settings > Layout** or the quick menu's **Display** page, and override it per game like any other setting.

## Controls

- **+ and -**: Dekopon's quick menu. While Majora's Mask 3D runs it has two extra pages:
  - **Majora's Mask**: graphics, difficulty, restoration, quality of life, controls, audio, translation import and shader cache reset.
  - **HUD Layout**: HUD scale, opacity and padding, plus scale and position for each HUD element and button.

  Hold a direction to repeat it. Resets ask for a second press of **A**. Changes apply right away and are saved to DekUI's `presentation.json`.
- **ZR + SELECT** (Minus), or a left-stick click if enabled, hides or shows the minimap during gameplay.

Game touchscreen input is disabled while DekUI's single-screen presentation is active.

## Performance

Async and hybrid shaders are on by default to avoid long freezes the first time new areas and enemies appear. If you use sys-clk, the README's **Performance** section has recommended clocks and explains how to give Majora NX its own profile through a forwarder.

## Translations

To import a fan translation, copy its translated `romfs` folder to `sdmc:/switch/majora-nx/dekui/translation/romfs`, then choose **Import translation** on the quick menu's **Majora's Mask** page, turn on **Use imported translation** and restart the game.

## Updates and saves

Back up `sdmc:/switch/majora-nx/` before updating. The in-app updater is disabled in this build so it can never replace Majora NX with a regular Dekopon release; download new releases manually.
