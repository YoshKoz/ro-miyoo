# Combined candidate review, host re-run and first device attempt

Source: `9f50a1ca2e5b90020698f6cca490ae096827db4f`
(`integration/expanded-candidate-final`, PR #44 branch + `origin/main` + PR42 `5eb6d6b`).

This dossier is **host evidence plus one labelled device attempt**. It is not an
acceptance of PR #44, not a merge decision and not proof of real-map appearance.

## What this branch adds on top of #44

`b1aae45` (PR #44) was missing three commits that landed on PR42 after
`64af26a`, including `b46583d fix(tools,engine): Prontera had no decor at all`.
It was also based before `main` picked up the `actions/checkout` 4→7 bump.

- `d79c846` merges `origin/main` (`2f055f7`) — no conflict, checkout stays at v7.
- `007fb0f` merges PR42 head `5eb6d6b` — no conflict; decor fix, content checks,
  TODO and the lint repairs are now in the candidate.
- `9f50a1c` host fixes found while re-running (see below).

## Host re-run (this machine, GCC 16.2.1 / Clang 23.1.5, SDL2 2.32.74)

| Check | Command | Result |
|---|---|---|
| Core + gameplay | `bash build.sh test` | PASS, exit 0, 181 `ok` lines, ASan/UBSan on |
| Guarded harness (normal) | `python3 tools/test_device_harness.py` | PASS, 50 tests |
| Guarded harness (`-O`) | `python3 -O tools/test_device_harness.py` | PASS |
| Runner expectations | `python3 tools/test_devtest_expectations.py` | PASS, 3 tests |
| Board | `python3 tools/test_board.py` | PASS |
| Real SDL/main/UI/core, GCC | `CC=gcc bash tools/hostcheck.sh` | PASS, exit 0, all negative cases |
| Real SDL/main/UI/core, Clang | `CC=clang bash tools/hostcheck.sh` | PASS, exit 0 |
| Converted content | `bash build.sh content` | **NOT RUN**, exit 77, no converted data on this host |
| UI loop, synthetic assets | `bash build.sh assets && bash build.sh ui` | 25/27; the two failures are the asset-only checks (shop NPC, 20 real-map travel cycles) |

Two defects were found and fixed in `9f50a1c`:

1. `tools/hostcheck.sh` only knew Debian font paths, so a host with Liberation
   Sans installed elsewhere reported `BLOCKED`. It now checks the Debian, Fedora
   and Arch paths and falls back to `fc-match`. This host (Arch) went from
   BLOCKED to PASS with no other change.
2. `bash build.sh ui` started the loop without staged assets and reported a
   failing check. Missing assets are not a failed candidate: it now exits 77
   (NOT RUN), matching the `content` target.

## ARM build and package identity

The documented steward toolchain layout (`SDLC/install/lib/libSDL2*.a`,
`SDLC/steward/mini`, `SDLC/steward/prebuilt/640x480`) is not present on this
host. `/opt/mini` has GCC 8.2.1 and a sysroot with **SDL2 2.0.16**, which lacks
`SDL_GetTicks64` that `engine/main.c` uses, and it has no static SDL2_ttf/mixer.

Attempted ARM build (recorded so nobody repeats it blindly):

- Linking the system SDL2 2.0.16 fails: `undefined reference to SDL_GetTicks64`.
- Linking the SDL2 2.0.18 runtime found in another SD card app succeeds and the
  game links, but it has **no Miyoo video driver**, so it cannot start
  (see below). This is not a usable device build.
- Rebuilding the real port from `steward-fu/sdl2` at `0631abc8` (the commit named
  in `BUILD.md`) was started; its dependency stage (json-c CMake configure)
  failed and the attempt was stopped when the session was finalised.

Package contents used for the attempt (never committed):

| File | SHA-256 |
|---|---|
| `ro_miyoo` (source 9f50a1c, system SDL2 2.0.18) | `49246915b896b9b88ef27a96481abd58bc1b16258d79a2c5b377b9345a670722` |
| `rod` | `41c2b1e7e57ca9e8bd1c15b9d0b56e7374eeafe4995f8b92a97cfbedc482a9c3` |
| `keytap` | `c0953a3fad2d1c492e730ace3c0407df692c01baa48129b7f4402cbcbbb15c54` |
| asset manifest (installed assets, unchanged) | `e030e326550ef196ae9ce9367489e42f4f141e733f76c9d530976338f5cac7f7` |

## Device attempt (single appointed LAN executor: YoshKoz-appointed-local-pi)

Device: Miyoo Mini Plus on the LAN, `miyoo` ssh alias. The candidate was staged
in a separate app directory (`/mnt/SDCARD/App/ROMiyoo-cand`); the existing
installation and its `save.dat` were not touched. Only the candidate directory
was written, then removed.

| Phase | Result | Detail |
|---|---|---|
| `preflight` | **PASS** | binary/tool/helper identity, installed-vs-local asset manifest, fixtures (red potion found, route derived) |
| `shops` S01–S07 | **FAIL** | every case: `SDL_Init: No available video device`, exit 1, `cleanup: OK` per case |

First failing step, S01 (all cases identical):

```
ro-miyoo 007fb0f-dirty start: map=assets/maps/prt_in.rmap assets=.../assets
loaded save .../S01/save.dat
map prt_in 300x200, 0 monsters, 27 warps, bgm 08.mp3
No available video device
SDL_Init: No available video device
exit code: 1
```

Cause: the only linkable ARM SDL2 runtime on this host is a build without the
Miyoo video backend. The repaired harness behaved correctly — it refused to call
a last log line a pass, penalised no case falsely green, released the lock and
resumed `MainUI` (`cleanup: OK` in every case). This is a **toolchain blocker,
not a shop-logic result**: S01–S07 remain **NOT RUN**.

## Still open

- Build the ARM game and helpers against the pinned steward SDL2 (`0631abc8`)
  and redo preflight/shops; then the expanded round (24 map/yaw cases, S01–S07,
  purchase/return/reload route, 30-minute static soak).
- `bash build.sh content` and real-asset `bash build.sh ui` on a host holding
  the converted content.
- `QA-003` map-object audit (source → conversion → package → runtime/frame) with
  private frames kept local; counters do not prove benches, trees or buildings.
- No frames, client assets, fonts or saves were copied into this repository.
