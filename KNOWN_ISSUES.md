# Known issues

- Camera behavior may have issues, including unexpected zoom or positioning.
- Sheikah Stones tutorials have not been updated for a single screen

## Switch

- 60fps interpolation presents two frames per game frame on the Tegra X1. If the game drops below full speed, lower the internal resolution or use the original 30fps frame rate in DekUI's Graphics tab.
- LSFG frame generation is not available; DekUI's own interpolation replaces it.
- The async GPU thread is always off, because DekUI's hooks read renderer state on the emulation thread.
- Desktop-only DekUI features are not available: the presentation editor, opening the texture folder, fullscreen and keyboard shortcuts, and the Azahar cheats dialog. Use Dekopon's quick menu (+ and -) for cheats.
