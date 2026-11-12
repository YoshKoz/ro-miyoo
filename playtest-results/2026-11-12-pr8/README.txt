PR #8 (feat/soft-render, 2ba8b6b) on Miyoo Mini Plus, 2026-11-12.
Game renders with soft_gfx through the "Miyoo Mini" SDL renderer (no GL/SwiftShader).

ROMiyoo-log-played.txt  44 s played by hand via the Onion launcher, existing save.
                        Walking and fighting. avg 48.1 fps, 34-59 fps per 10 s, worst frame 35 ms.
                        Picture correct: not black, not upside down.
ROMiyoo-log-demo.txt    25 s --demo --run-ms 25000, MainUI paused. avg 58.8 fps.

Assets: data/conv from the 2026-11-11 conversion. Checked against the new data.grf
(2026-11-12 15:47, 3.85 GB). All sprites, palettes and prt_fild08 gat/gnd/rsw are
byte-identical. All 65 ground textures are pixel-identical and the 23 models are identical.
Only prontera differs, and prontera is not in the build.
Not in the build: decor/trees. ro_decor.py writes .rdec, but the engine does not load it yet.
Version string reads "unknown": built from a git archive tree with no .git.
