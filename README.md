<p align="center">
  <img src="src/citra_switch/icon_majora_nx.jpg" alt="Majora NX icon" width="128">
</p>

<h1 align="center">Majora NX</h1>

**Majora NX** plays *The Legend of Zelda: Majora's Mask 3D* (USA v1.1) on the Nintendo Switch as an
enhanced single-screen game.

It is not a new emulator or a native port. It is a port of [DekUI](https://github.com/tgacquin/mm3d-dekui)
(tgacquin's single-screen presentation mod for Majora's Mask 3D) onto
[Dekopon](https://github.com/PalindromicBreadLoaf/dekopon) (PalindromicBreadLoaf's Nintendo Switch port
of the [Azahar](https://github.com/azahar-emu/azahar) 3DS emulator). On top of that it adds Switch-specific
optimizations and other edits. The game still runs under 3DS emulation. Its look and controls come from
DekUI, and the Switch side comes from Dekopon.

```
Azahar (3DS emulator, 2126.1.1)
  └── Dekopon (Switch port: Horizon frontend, NXVK Vulkan driver, quick menu, ...)
        └── Majora NX (DekUI's Majora's Mask 3D presentation + Switch edits)
```

Majora NX is an independent project. Please don't report its issues to Azahar, Dekopon or DekUI.

The current version is **0.1.0**, built on Dekopon 3.0.0-RC1. Download `majora-nx.nro` from
[Releases](https://github.com/azselim/majora-nx/releases).

**I have no real plans to maintain this,** so please fork the project and play with it as you'd like.

## What you get

From DekUI:

- A widescreen single-screen view, with the touchscreen HUD and menus rebuilt onto the top screen and
  usable with a controller
- Project Restoration and the HD HUD layouts, set up from a PC in one step
- Difficulty, restoration and quality-of-life options, HUD layout editing, fan translation import
- Optional 60 FPS camera and animation interpolation. It is too slow on the Switch for now; see
  [KNOWN_ISSUES.md](KNOWN_ISSUES.md)

From Dekopon: the library, save states, cheats, mods and texture packs, remapping, docked 1080p
output, USB storage, save management and the rest of
[Dekopon's features](https://github.com/PalindromicBreadLoaf/dekopon#project-status).

## What Majora NX changes

- **One menu.** DekUI's settings are pages in Dekopon's quick menu (**+ and -**) rather than a separate
  overlay. **Majora's Mask** covers graphics, difficulty, restoration, quality of life, controls, audio
  and maintenance. **HUD Layout** covers HUD scale, opacity, padding and per-element positions. They
  appear only while Majora's Mask 3D runs (currently broken on some setups, see
  [#1](https://github.com/azselim/majora-nx/issues/1)).
- **Switch defaults.** The game starts at its original 30 FPS with hardware shaders on, and in the
  **Top screen only** layout. The layout is a normal saved setting you can change globally or per game.
- **Shader stutter.** Async shader compilation and DekUI's hybrid shaders are on by default, so new
  areas and enemies no longer freeze the game for seconds while their shaders compile. Both are in
  **Settings > Graphics > Shaders** and the quick menu's **Graphics** page.
- **Boots straight into the game**, with the game list one quick-menu exit away.
- **Switch build fixes.** DekUI's code builds with devkitA64 and NXVK: no Qt (a small
  standard-library shim replaces it), no shell helpers, and no type clashes with libnx.
- **Menu input.** Held directions repeat in the quick menu, so long lists and HUD positions are quick to
  adjust.
- **PC setup tool.** `tools/mm3d/prepare_switch_release.py` builds the Restoration/HUD mod, the original
  layout extracts and default settings from your own dump, laid out for the SD card.
- **Profiling.** Builds configured with `-DENABLE_ZONE_PROFILER=ON` log per-thread zone timings and how
  much draw time goes to the top and bottom screens.

Other games still run, but without the DekUI enhancements.

## Getting started

Majora NX needs a one-time setup step on a PC and your own decrypted USA v1.1 dump. No game files are
included. Follow [INSTALL.md](INSTALL.md), then check [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

In short:

1. Run `tools/mm3d/prepare_switch_release.py --rom <your dump> --output <SD card>` on a PC.
2. Copy `majora-nx.nro` to `sdmc:/switch/`.
3. Launch **Majora NX** from the Homebrew Menu. It boots straight into the game, and quitting from the
   quick menu returns to the game list. Turn this off with **Settings > General > Boot Game On Launch**.

Majora NX keeps everything in `sdmc:/switch/majora-nx/`, so it can sit beside a regular Dekopon install.

## Performance

3DS emulation is demanding on the Switch, and some scenes still slow down. If you have
[sys-clk](https://github.com/retronx-team/sys-clk), raising the clocks is worth trying:

- **CPU 1785 MHz** in both handheld and docked. This is within Nintendo's own limits; the console
  already uses it for loading screens.
- **GPU 768 MHz** in handheld, especially at 2x internal resolution. This is the docked speed.

sys-clk applies profiles per title. Homebrew launched by holding R on a game runs under that game's
title, so its profile also changes that game. To give Majora NX its own profile, install a forwarder
for `majora-nx.nro` (for example with [Sphaira](https://github.com/ITotalJustice/sphaira)'s
**Install Forwarder**), launch Majora NX from the home screen, then use sys-clk's overlay
(**Edit app profile**) while it runs. Going past these clocks needs an overclocking loader and is riskier.

## Controls

- **+ and -**: quick menu, with the **Majora's Mask** and **HUD Layout** pages while the game runs
- **ZR + SELECT** (Minus), or a left-stick click with stick-click controls on: hide or show the minimap
- **R3** (by default): cycle screen layouts

## Cheats, mods and texture packs

These use the same layout as desktop Azahar, under `sdmc:/switch/majora-nx/`. `<TITLE_ID>` is
`0004000000125500` for Majora's Mask 3D.

- **Cheats**: `cheats/<TITLE_ID>.txt` (Gateway / Action Replay format), toggled from the quick menu.
- **Mods**: `load/mods/<TITLE_ID>/` with `romfs`, `exefs` and/or `exheader.bin`. The setup tool installs
  the Restoration/HUD mod here, so merge any other mod with it rather than replacing it.
- **Texture packs**: `load/textures/<TITLE_ID>/`, then turn on **Custom Textures** in the quick menu. Use
  1080p packs or smaller; 4K packs run out of memory quickly.

## Saves and updates

Save backups (title details > **Y** in the library) use Checkpoint's layout in `sdmc:/3ds/Checkpoint/`.
The in-app updater is disabled so it can never replace Majora NX with a regular Dekopon release.
Back up `sdmc:/switch/majora-nx/` and download new releases manually.

## Building

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with these packages: `switch-dev`,
`switch-freetype`, `switch-bzip2`, `switch-libpng`, `switch-zlib`, `switch-curl`,
`switch-libjpeg-turbo`, `switch-libexpat` (for NXVK), and optionally `switch-ntfs-3g` and
`switch-lwext4` (NTFS/EXT USB drives). You also need `cmake`, `git` and `git-lfs`.

```shell
git clone --recursive https://github.com/azselim/majora-nx.git
cd majora-nx

# NXVK, the Vulkan driver. See https://github.com/PalindromicBreadLoaf/nxvk.
# On macOS use GNU Make 4 (brew install make) and Docker in place of Podman.
git clone https://github.com/PalindromicBreadLoaf/nxvk.git externals/nxvk
(cd externals/nxvk && gmake CONTAINER=docker driver)

cmake -S . -B build/switch -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build/switch
```

The output is `build/switch/src/citra_switch/majora-nx.nro`. Configuring with
`-DENABLE_MM3D_PRESENTATION=OFF` builds plain Dekopon instead, including LSFG frame generation, which
Majora NX leaves out.

## Credits

- **[DekUI](https://github.com/tgacquin/mm3d-dekui)** by tgacquin and contributors: the single-screen
  presentation, HUD, settings and Majora's Mask 3D enhancements
- **[Dekopon](https://github.com/PalindromicBreadLoaf/dekopon)** by PalindromicBreadLoaf: the Switch
  port, frontend and [NXVK](https://github.com/PalindromicBreadLoaf/nxvk).
  [Support Dekopon on Ko-fi](https://ko-fi.com/palindromicbreadloaf)
- **[Azahar](https://github.com/azahar-emu/azahar)** and the Citra contributors: the 3DS emulator
- **Project Restoration** and the Majora's Mask 3D research community
- **[azselim](https://github.com/azselim)**: Majora NX

Majora NX is licensed under the GPL v2 or later, like Azahar and Dekopon (see [license.txt](license.txt)).
It is a fan project, not affiliated with or endorsed by Nintendo. You need your own copy of the game.
