# QA-017 host gate: three separate proofs, device start NOT RUN

Host implementation of the startup gate from
[`docs/toolchain-startup-recovery.md`](../../../docs/toolchain-startup-recovery.md).
**No device was contacted.** The single authorised target attempt is therefore
still unused.

## What was built

| File | Role |
|---|---|
| `tools/device/sdlprobe.c` | Smallest runtime proof: SDL version, available video drivers, the driver actually opened, one texture upload + present. Each step has its own exit code (`2` init, `3` window, `4` renderer, `5` texture, `6` frame). |
| `tools/startup_gate.py` | Pure gate: `IDENTITY_OK`, `RUNTIME_COMPATIBLE`, `STARTUP_OK`; `DEVICE_READY` only when all three hold. |
| `tools/test_startup_gate.py` | 24 host regressions: one good mock that must pass, the rest negatives. |
| `tools/devtest.py startup` | The bounded run: probe, then five seconds of game with its own save, hard deadline, `ps` before/after. |
| `tools/device/startup_run.sh` | Wrapper for exactly that one start; records probe exit, game exit, candidate hash before and after. |
| `engine/main.c` | One new line, printed once: `first frame: present=1 driver=<name> t=<ms>`. A driver list is not a working video path; this names the opened driver at the first present. |

## Gate result: HOST PASS, DEVICE NOT RUN

| Check | Result |
|---|---|
| `python3 tools/test_startup_gate.py` | **PASS** 24 tests (also under `-O`) |
| `python3 tools/test_device_harness.py` | **PASS** 51 tests (also `-O`) |
| `bash build.sh test` | **PASS** 181 core checks |
| `bash build.sh ui` | **NOT RUN (77)**: 25/27 pass, the two real-content checks are reported NOT RUN instead of failed |
| `shellcheck` over all tracked `*.sh` | clean |
| `python3 tools/board.py check` | 17 cards valid |
| Device: probe, startup, cleanup | **NOT RUN** — device unreachable (`.41`, ARP `INCOMPLETE`) |

The refusals the assignment names are all covered by a test:

- identity correct but the pinned backend absent → refused at `RUNTIME_COMPATIBLE`;
- borrowed SDL (2.0.18) → refused;
- probe without its marker → refused;
- `SDL_Init`, window, texture or present failure → refused at `STARTUP_OK`;
- game without a first-frame line → refused;
- fallback driver (`dummy`) in the probe or in the presented frame → refused;
- non-zero exit, deadline, stale log, missing cleanup, candidate changed mid-run → refused;
- a log containing only `READY` → refused at both gates;
- a good mock start → `DEVICE_READY` true, so refusing everything is not a passing strategy.

## What is *not* proven

- The device path of `startup_run.sh` has never run on hardware. It is
  shellcheck-clean and mirrors the proven `run_camera.sh` flow, but that is code
  review, not evidence.
- No target logs, no `ps`-before/after from the device, no first real frame on
  the Miyoo backend.
- Audio and visual quality remain unclaimed, as before.

## Next step (owner)

1. Bring the Miyoo back on the LAN and name the single executor for the one
   attempt (generic labels are explicitly not enough for this phase).
2. `bash tools/devtest.sh startup --package <pkg> --app <fresh candidate dir> --executor-session <name>`
   — one start, five seconds, hard deadline; stop afterwards whatever the result.
3. Publish the raw probe/game logs, exit codes and `ps` pair, then review.
   No shops, matrix or soak follow automatically.
