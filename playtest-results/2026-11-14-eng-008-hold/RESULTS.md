# ENG-008: held input across a map change, and a release that never arrives

Task: turn the reported sticky input from the interactive session into a reproducer or a recorded non-defect
(card `ENG-008`).

**Result: reproducible on the host as a lost key release, not as an engine bug in its own right.**
The engine reads movement from `SDL_GetKeyboardState` (level state) and has no recovery path when a release never
arrives, so an injector that dies between press and release leaves the player walking - across map changes too.
The device half of the experiment (kill `keytap` mid-hold on the Miyoo) is **NOT RUN**: it needs an appointed
device executor.

| | |
|---|---|
| Scope | host only; no device run, no gameplay acceptance |
| Probe | `engine/test_input_hold.c` (real `main`/SDL/UI/core; only input and time wrapped) |
| Gate | `tools/check_input_hold.py`, run from `tools/hostcheck.sh` |
| Compiler / SDL | GCC 16.2.1, SDL2 2.32.74 (Arch, WSL), ASan/UBSan on |
| Fixture | `tools/gen_host_fixtures.py` (original, asset-free): `town` -> warp (16,7) -> `field` (4,7) |
| Trace | [input-hold-trace.jsonl](input-hold-trace.jsonl) |
| Result JSON | [input-hold-result.json](input-hold-result.json) |
| Raw run log | [run.log](run.log) |

## 1. What was observed

```
warped                  frame 29  map=field  x=192.0 y=336.0
held-without-release    frame 49  map=field  x=312.0 y=336.0     <- 120 px, nothing was released
released                frame 69  map=field  x=312.0 y=336.0     <- 0 px after the real release
```

- The press is an ordinary `KEYDOWN`/level state: RIGHT is held in `town`, the player walks into the warp cell,
  the map loads `field`, and the walk continues in the new map **without any further input**.
- The control then releases the key: movement stops within the same tick range, so the engine is not accumulating
  a stale direction of its own - it is faithfully following SDL's level state.
- 20 ticks produced 120 px, which matches the walk speed the fixtures expose (48 px per 8 ticks); the reproducer
  is deterministic, not timing-sensitive.

## 2. Why the engine cannot tell

`engine/main.c`:

```c
const Uint8 *ks = SDL_GetKeyboardState(NULL);
in.up    = ks[SDL_SCANCODE_UP]    || ks[SDL_SCANCODE_W];
in.right = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D];
```

No hold timeout, no `SDL_WINDOWEVENT_FOCUS_LOST` handler, no reset on a warp. A press whose release never arrives
therefore looks exactly like a button a person is still holding. `attack`/`interact`/`skill`/`pause` are one-tick
edges cleared inside the tick loop, which is why only movement can stick.

## 3. How the injection path differs from a thumb

`tools/device/keytap.c` and `tools/device/rod.c` write `struct input_event` records (`EV_KEY` + `SYN_REPORT`)
straight to `/dev/input/event0`, which on this device is the only input node (`soc:gpio_keys`; `ls -l /dev/input`
and `/proc/bus/input/devices` confirm it, including the legacy `mice` node). Same node, same kernel path, same SDL
events as hardware. The differences that matter:

1. The injector is a separate process. `SIGTERM`/`SIGINT`/`SIGHUP` release the owned key; `SIGKILL`, an OOM kill,
   a case deadline or a killed process group do not.
2. Holds are literal milliseconds, so a case can hold a direction across a warp, a map load or a menu.
3. `keymon`/`MainUI` read the same node, so injected keys also reach Onion: a stale `MENU`/`START` press can open
   an Onion overlay instead of the game menu.
4. SDL delivers events only while its window holds focus; a press dropped for focus reasons leaves the opposite
   symptom (a release without a press), not stickiness.

Full write-up: [`docs/input-injection.md`](../../docs/archive/input-injection.md).

## 4. Verdict

| Question | Answer |
|---|---|
| Is there an engine defect with a reproducer? | The reproducer exists (above), and the defect it shows is "no recovery from a lost release". Whether that counts as a bug is a policy question, not a code question: level-state movement is a deliberate design (`SDL_GetKeyboardState`). |
| Does the harness already cover it? | Yes for the engine half: `tools/hostcheck.sh` now runs the probe and refuses a run where the reproducer stops reproducing or the control drifts. |
| Does this explain the interactive session? | Consistent with it, not proven: that session's injector was killed or interrupted while a direction was held. The device-side kill test is NOT RUN. |

Proposed follow-ups (each its own decision, not part of this card):

- clear held movement keys on `SDL_WINDOWEVENT_FOCUS_LOST`, so a lost release cannot outlive a focus change;
- make the harness refuse to reuse a session after a killed injector (`rod`/`keytap` already release on the
  signals they can catch, and `rod` re-releases after a failed write; only the caller can avoid the rest);
- if edge-state movement is ever considered, compare control feel by hand on the device first.
