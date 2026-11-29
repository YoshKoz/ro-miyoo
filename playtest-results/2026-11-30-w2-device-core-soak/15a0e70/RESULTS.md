# W2 device core map-load soak — partial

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
