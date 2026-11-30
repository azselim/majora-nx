# Known issues

- Camera behavior may have issues, including unexpected zoom or positioning.
- Sheikah Stones tutorials have not been updated for a single screen

## Switch

- The quick menu's **Majora's Mask** and **HUD Layout** pages may not appear, which leaves DekUI's settings unreachable on the console ([#1](https://github.com/azselim/majora-nx/issues/1)). Builds from 0.1.0 show a **DekUI unavailable** row on the Majora's Mask page explaining why.
- The first time a new area, enemy or animation appears, its shaders have to be compiled. Async and hybrid shaders (on by default) keep the game running while that happens, at the cost of brief visual glitches. They only happen once, because compiled shaders are kept on the SD card.
- Some busy scenes, like fights and areas with many characters, still slow down. Overclocking with sys-clk (see the README) may help, though it did not make a clear difference in early testing.
- The game runs at its original 30fps by default. 60fps CPU interpolation turns off hardware shaders, which drops the game to about 8fps on the Switch; GPU interpolation keeps them on but still renders two frames per game frame. Switching **Frame rate** (quick menu > Majora's Mask) back to Original turns hardware shaders back on.
- LSFG frame generation is not available; DekUI's own interpolation replaces it.
- The async GPU thread is always off, because DekUI's hooks read renderer state on the emulation thread.
- Desktop-only DekUI features are not available: the presentation editor, opening the texture folder, fullscreen and keyboard shortcuts, and the Azahar cheats dialog. Use Dekopon's quick menu (+ and -) for cheats.
