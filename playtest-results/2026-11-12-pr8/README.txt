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

ROMiyoo-log-soak-10min.txt  600 s --demo --new --run-ms 600000, launched through Onion
                        (cmd_to_run.sh, no MainUI). avg 59.3 fps, 57.6-59.7 per 10 s, worst frame 35 ms.
                        VmRSS stayed at 14132 kB and VmHWM at 16872 kB for the whole run: no leak.
                        The demo fights one monster at a time, so it is lighter than hand-played combat (34 fps low).

Device input check over ssh (keys injected into /dev/input/event0):
  A, X, B, START, MENU, SELECT all reach the game (messages, pause, save + quit).
  D-pad moved +240 / +222 / -264 / -174 px for right / down / left / up.
  gpio-keys-polled re-reports the physical state, so an injected key is released after ~40 ms.
  The D-pad test therefore re-presses every 10 ms. A real held button is not affected.
  MENU only pauses when the game is launched through Onion. It does not open the GameSwitcher.
