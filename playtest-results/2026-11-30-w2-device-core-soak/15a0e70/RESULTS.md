# W2 device core map-load soak — partial

> Historical result on the recorded 14-map package; it has no current
> `assetSetId`. Do not compare it as evidence for another asset version.
> Current rules: [asset workflow](../../../docs/asset-workflow.md).

## Result

**PASS (core-only soak on the installed 14-map package).** The current-main
ARM test binary loaded and freed eight map entries per cycle for 100 cycles:
800 map loads total. Resident memory after warm-up was 980 KiB, final resident
memory was 980 KiB, growth was 0 KiB, and peak `VmHWM` was 1,732 KiB. The test
completed with exit code 0.

This test compiled the engine's core loader only. It did not start the game,
SDL, renderer, atlas or decor cache, and it did not measure per-map load time.
It is not evidence that the full game stays below 48 MiB or reaches 60 FPS.

## Candidate and method

- Source revision: `15a0e70` (`origin/main` when tested).
- Target: Miyoo Mini Plus, Linux `armv7l`.
- Compiler: `arm-linux-gnueabihf-gcc` 8.2.1, static ARMv7/Cortex-A7 build.
- Test binary SHA-256: `ac027c6b23f1028fda1722e3a48351a393fa165977fe276979c454e33c33ee2a`.
- Test maps, in order: `prontera`, `prt_fild08`, `prontera`, `prt_in`,
  `prontera`, `izlude`, `prontera`, `prt_castle`.
- Run: `nice -n 19 timeout -t 90 <binary> /mnt/SDCARD/App/ROMiyoo/assets none 100 2048`.
- The installed package contains 14 `.rmap` files. The test binary was placed
  briefly in `/tmp` and removed by its exit trap. No installed game files or
  saves were changed.

The successful ARM link required `engine/npcvm.c`, because `engine/core.c`
references the NPC VM. The `build.sh soak` ARM command omitted that source and
failed to link. This PR adds the missing file to the command.

## Remaining W2 work

- `prt_maze01.rmap` is not present in the installed package or local staged
  assets. The reported 55 MB host peak on that map therefore remains untested
  on the Miyoo.
- No full-game renderer, atlas/decor cache, 16-camera-step, map-transition,
  frame-rate or per-map-load-time measurements were made in this run.
- The full-world 526-map device acceptance remains open.

`bash build.sh test` passed on the same source tree. The ARM core soak was also
run directly on the Miyoo and passed as described above. No full device-game
test was run.

## Additional converted maze soak — partial

**PASS (core-only soak using converted `prt_maze01` data).** On 2026-11-30,
the ARM core-only soak built from current `main` at `ee6ead2` loaded and freed
the converted maze 800 times on the Miyoo Mini Plus. Warm and final RSS were
996 KiB, RSS growth was 0 KiB, peak HWM was 996 KiB, and the process exited 0.
The run completed in about one second at the shell's one-second resolution.

- The source was a local Warpgate GRF; conversion used `tools/ro_assets.sh`,
  the local extractor, and rAthena source at
  `1ca3e7700939ea40120cb51a777f8681ba5e84ae`.
- Converted `prt_maze01.rmap` SHA-256:
  `f0935c544df1ab440bcef1c4ba428f44e881589c0f8a5b4b2cef73bea8d50169`.
- Test binary SHA-256:
  `4b5ea3694905c3e1c1f9b77f27b7f86929e90a29cc9469bda4880d4834f7729b`.
- The soak's eight map-name slots all contained copies of this same maze file.
  This exercises repeated loading of the maze, not transitions among eight
  distinct maps. The converted maze is 200x200 cells and its info lists 147
  monsters.
- Both the binary and copied assets were placed in a unique `/tmp` directory
  and removed after the run. The installed game and saves were untouched; the
  pre-existing Tweaks app remained running.

This remains a core-loader measurement. It does not include SDL, the renderer,
atlas/decor cache, camera movement, full-game memory, or FPS. The maze soak
does not close #160 or satisfy the full-world device acceptance.
