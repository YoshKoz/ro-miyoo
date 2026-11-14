# RO Miyoo

A small, offline Ragnarok Online game for the **Miyoo Mini Plus running Onion OS**. It uses pre-renewal game rules and runs as a single program. It does not connect to an RO server.

This is a work in progress. You can explore Prontera and a nearby field, fight monsters, collect drops, use potions and Bash, buy and sell items, spend stat points, and save your character. The full Novice-to-Knight game is still being built.

You need your own Ragnarok Online assets for the town, field, sprites and audio. They are not included in this repository. Without them, the engine has a simple test map and placeholder graphics.

## What has been tested?

The combined candidate from PR #44 is merged into `main` (**`5694ee0`**, source **`2ec179f`**). Its [review report](playtest-results/2026-11-13-expanded-harness/9f50a1c/RESULTS.md) records the host re-run (181 core checks, 51 harness tests normal and under `-O`, GCC and Clang host integration) and the two host fixes it needed. [The build record](playtest-results/2026-11-13-expanded-harness/2ec179f/ARM-BUILD.md) names the ARM toolchain, the steward SDL2 commit, every static library hash and the exact link line, so the ARM binary can be reproduced. [The startup gate](playtest-results/2026-11-13-expanded-harness/2ec179f/STARTUP-GATE.md) then passed on the device: preflight plus 8/8 camera angles on `prt_fild08` at 57.5-59.6 fps and 19.0 MiB peak. Shops, the route, the other two maps, the soak and the visual audit remain **NOT RUN**: every shop attempt failed on an empty driver log, whose cause (BusyBox stdin redirection) is fixed but no longer testable on the device, as [the shops note](playtest-results/2026-11-13-expanded-harness/59dec39/SHOPS-BLOCKED.md) records. The last fully recorded on-device session is still **`3caeda0`**, whose [test report](playtest-results/2026-11-12-integration/3caeda0/RESULTS.md) covers map travel, combat and respawning, shops, stats, saving and repeated map loading.

An automated 10-minute run on the Miyoo stayed near **59 fps after startup**, with about **19.5 MiB of resident memory**. That run used scripted input; it does not establish how the game feels during hand play. Sound was not verified by listening.

A later interactive session reached the Tool Dealer and observed a return to Onion after quitting. The installed binary, launcher and device logs confirm that session used `3caeda0`. The physical checks **M01–M06 remain incomplete**; missing observations are listed separately in the report.

| Part | Current state |
|---|---|
| Drawing and movement | Software rendering, map loading, collision and pathfinding are implemented and have run on the device. |
| Combat | Attacking, Bash, monster AI, drops, EXP, levels and respawning are implemented. More game content and balancing remain. |
| Menus and shops | Inventory, stat allocation, NPC shops, buying and selling are implemented. Full physical checks remain open. |
| Saving | Character saves and protection for unreadable saves are implemented and tested. The physical quit/reload comparison remains open. |
| Audio and packaging | Map music, sound effects and an Onion app package are implemented. Audible playback and the full Onion handoff still need confirmation. |
| Jobs and content | A small playable area exists. The planned job progression and wider world are unfinished. |

See [the progress page](docs/progress.md) for current status and older measurements.

## Controls

| Button | Action |
|---|---|
| D-pad | Move |
| A | Attack; hold to keep attacking |
| B | Talk to a nearby shopkeeper, or use a potion |
| X | Use Bash; costs 8 SP |
| L / R | Turn the camera in 45° steps |
| START / MENU | Open the inventory and stats menu; pauses the game |
| SELECT | Save and quit to Onion |

Walk over drops to collect them. In a menu, use left/right to change tabs, A to select and B to go back. Follow [the device checklist](packaging/PLAYTEST.md) when testing a build.

## Build and install

Run the tests that need no game data or SDL libraries:

```sh
./build.sh test
```

To build a PC preview, install the development packages for SDL2, SDL2_ttf and SDL2_mixer, then run:

```sh
./build.sh assets
./build.sh host
./build/ro_host
```

For the Miyoo, you also need an ARM cross compiler and the Miyoo SDL libraries. [BUILD.md](BUILD.md) lists the setup, asset conversion and build commands. There is no complete device build from a fresh checkout without those external inputs.

After setup, `./build.sh all` produces `build/ROMiyoo-playtest.zip`. Copy the zip's `App/` folder to the SD card root, then launch **RO Miyoo** from Onion's Apps menu. The package also includes **RO Bench**.

The app writes `save.dat` and `log.txt` in its folder. Previous logs are rotated so a new launch keeps recent evidence. Back up an existing save before testing a new build.

## Project layout

| Folder | Contents |
|---|---|
| `engine/` | Game rules, rendering, audio, input, menus and tests |
| `tools/` | Asset and database converters |
| `toolchain/` | SDL dependency build script |
| `packaging/` | Onion launcher and device test instructions |
| `bench/` | Device rendering benchmarks |
| `playtest-results/` | Recorded results for specific builds |
| `docs/` | Progress, source references and integration test instructions |
| `board/` | One file per open task; `BOARD.md` is the generated board |

For development, start with [BUILD.md](BUILD.md) and [ARCHITECTURE.md](ARCHITECTURE.md). [BOARD.md](BOARD.md) shows what is open now and who holds each task. [AI_REVIEW.md](AI_REVIEW.md) describes useful review areas and the limits of the existing evidence. [CHANGELOG.md](CHANGELOG.md) records earlier changes. [docs/standalone-host.md](docs/standalone-host.md) describes the asset-independent host suite, [docs/shared-host-reconciliation.md](docs/shared-host-reconciliation.md) the current handoff, and [docs/pull-requests.md](docs/pull-requests.md) indexes every pull request.

## Scope and license

The target is a single-player, pre-renewal game, eventually covering Novice, the six first jobs and their second jobs, with base levels up to 99. Multiplayer, trading, guilds and PvP are outside the current plan.

The engine is C99. It loads maps and sprites from the SD card and draws them in software. The device memory target is below 48 MB. It has no database service or rAthena server running on the device.

Game rules, formulas and data come in part from [rAthena](docs/sources.md), so this project uses the **GNU GPL v3.0**; see [LICENSE](LICENSE). Gravity's assets are excluded. Dependency and asset notes are in [THIRD_PARTY.md](THIRD_PARTY.md).
