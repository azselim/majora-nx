# Known issues

- Camera behavior may have issues, including unexpected zoom or positioning.
- Sheikah Stones tutorials have not been updated for a single screen

## Switch

- The game runs at its original 30fps by default. 60fps CPU interpolation turns off hardware shaders, which drops the game to about 8fps on the Switch; GPU interpolation keeps them on but still renders two frames per game frame. If you tried a 60fps mode, switch back to Original and turn **Hardware shaders** back on in DekUI's Graphics tab.
- LSFG frame generation is not available; DekUI's own interpolation replaces it.
- The async GPU thread is always off, because DekUI's hooks read renderer state on the emulation thread.
- Desktop-only DekUI features are not available: the presentation editor, opening the texture folder, fullscreen and keyboard shortcuts, and the Azahar cheats dialog. Use Dekopon's quick menu (+ and -) for cheats.
