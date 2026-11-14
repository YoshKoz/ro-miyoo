# Input injection, and the sticky-input report (ENG-008)

Why this file exists: an interactive session reported that a button stayed active during automated play
(`AI_REVIEW.md`, "Input and menus"). This note records how injected input actually reaches the game, how it
differs from a human pressing the same button, and what a lost key release does to the engine. The short answer:
the engine cannot detect a lost release, and the reproducer below shows exactly that.

## How a button reaches the game

| Step | Device (hand play) | Device (injection) | Host harness |
|---|---|---|---|
| Source | `soc:gpio_keys` -> `/dev/input/event0` | `keytap` / `rod` write `struct input_event` (`EV_KEY` + `SYN_REPORT`) to `/dev/input/event0` | wrapped `SDL_PollEvent` / `SDL_GetKeyboardState` in `engine/test_host_loop.c`, `test_host_edges.c`, `test_input_hold.c` |
| SDL | SDL's Miyoo backend reads the same evdev node | same node, same kernel path | the wrapper replaces SDL |
| Engine | `SDL_PollEvent` edges for menu/attack/interact; `SDL_GetKeyboardState` for movement | identical | identical |

The device has exactly one input node, so injection is indistinguishable from hardware at the kernel and SDL
level. There is no synthetic-event shortcut, no `SDL_PushEvent` and no patched world.

## How injection differs from a human

1. **The injector is another process.** `keytap` writes a press, sleeps for the requested hold, writes the release.
   `SIGTERM`/`SIGINT`/`SIGHUP` release the key it owns; `SIGKILL`, an OOM kill, a harness deadline or a killed
   process group do not. The key then stays down from SDL's point of view for as long as the game runs.
2. **Timing is exact, not human.** Holds are literal milliseconds (`keytap 80 106:400`), so a case can hold a
   direction across a warp, a map load or a menu, which a thumb rarely does.
3. **Long-press pairs are missing.** `rod`/`keytap` emit single keys; the Miyoo's own key combinations (and the
   Onion `keymon` behaviour around them) are not reproduced.
4. **Focus.** SDL only delivers events while its window holds focus. Injected presses sent while `MainUI` owns the
   display are dropped; a press delivered and then interrupted by a focus change can leave the level state set
   until SDL resets it.
5. **Same node as `keymon`.** Onion's `keymon` and `MainUI` read the same input device, so injected keys can also
   drive Onion itself (that is how the shop cases reached the Tool Dealer, and how a stale `MENU` press can open
   something unintended).

## What the engine does with a lost release

Movement is level state, not edges (`engine/main.c`):

```c
const Uint8 *ks = SDL_GetKeyboardState(NULL);
in.up    = ks[SDL_SCANCODE_UP]    || ks[SDL_SCANCODE_W];
in.right = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D];
```

Nothing else tracks a stop condition: there is no hold timeout, no `SDL_WINDOWEVENT_FOCUS_LOST` handler and no
reset after a warp. So a press whose release never arrives is indistinguishable from a button held by a person:
the player walks until the game exits, and every map change carries the movement along. Action keys (`attack`,
`interact`, `skill`, `pause`) are one-tick edges cleared inside the tick loop, so they cannot stick the same way.

## Reproducer (host, `soc:gpio_keys` semantics)

`engine/test_input_hold.c` drives the real `main`/SDL/UI/core loop with only input and time wrapped:

```sh
python3 tools/gen_host_fixtures.py <case>/assets
bash build.sh host                      # once, for build/ro_host objects
# hostcheck builds and runs the probe:
bash tools/hostcheck.sh
```

What it records, from the run in `playtest-results/2026-11-14-eng-008-hold/`:

| Observation | Value |
|---|---|
| Press RIGHT in town, walk into the warp cell | map `town` -> `field`, arrival `(192, 336)` |
| Hold for 20 ticks **without** a release (dead injector) | `(312, 336)` — 120 px of continued walking in the new map |
| Then release | `(312, 336)` — zero further movement |

`check_input_hold.py` accepts that run only when the reproducer reproduces and the control stays still, so the
mechanism cannot silently disappear from the suite.

## What is still open

- **Device-side kill test: NOT RUN.** Proving "kill `keytap` mid-hold and watch the player keep walking" needs an
  appointed device executor (`AGENTS.md`, device work). The host reproducer covers the engine side; the device step
  would confirm the injector-kill path end to end.
- **No engine guard yet.** A lost release has no recovery by design. Candidate mitigations, each a separate
  decision: clear movement keys on `SDL_WINDOWEVENT_FOCUS_LOST`; have the harness refuse to reuse a session after a
  killed injector; or replace level state with edge state plus an explicit hold timeout (changes feel; needs a
  hand-play comparison first).
- **`rod`/`keytap` release paths** are defensive already (they emit the release on the signals they can catch and
  re-release after a failed write). The uncovered hole is a signal they cannot catch, which no helper can fix —
  only the caller can, by never killing an injector that holds a key.
