# RO Miyoo

A small, offline Ragnarok Online game for the **Miyoo Mini Plus running Onion OS**. It uses pre-renewal game rules and runs as one C99 program. It does not connect to an RO server.

You can explore Prontera and a nearby field, fight monsters, collect drops, use potions and Bash, buy and sell items, spend stat points, turn the camera and save your character. The full Novice-to-Knight game is still being built.

**You need your own Ragnarok Online assets** for the town, field, sprites and audio. They are not in this repository. Without them the engine falls back to a test map and placeholder graphics; the real content cannot be rebuilt from a fresh checkout.

## Status

The last verified candidate is **`5694ee0`** (source `2ec179f`, merged with PR #44). `main` has moved on since then; treat newer commits as unverified until a new report says otherwise.

| Area | State |
|---|---|
| Startup and camera on the device | **Verified.** Preflight plus 8/8 camera angles on `prt_fild08` at 57.5–59.6 fps, 19.0 MiB peak ([startup gate](playtest-results/2026-11-13-expanded-harness/2ec179f/STARTUP-GATE.md)). |
| Host checks | **Verified.** 181 core checks, 50 guarded-harness tests plus the real SDL host loop, GCC and Clang, normal and `-O` ([results](playtest-results/2026-11-13-expanded-harness/9f50a1c/RESULTS.md)). |
| ARM build | **Reproducible.** Toolchain, SDL commit, library hashes and link line are recorded ([build record](playtest-results/2026-11-13-expanded-harness/2ec179f/ARM-BUILD.md)). |
| Shops, route, other maps, soak, visual audit | **Not run** on the current candidate. Every shop attempt failed on an empty driver log; the cause is fixed but could no longer be tested on the device ([note](playtest-results/2026-11-13-expanded-harness/59dec39/SHOPS-BLOCKED.md)). |
| Last full device session | `3caeda0`: travel, combat, respawn, shops, stats, saving and repeated map loads ([report](playtest-results/2026-11-12-integration/3caeda0/RESULTS.md)). |
| Physical checks M01–M06 | **Incomplete.** No hand-played pass exists for the current build. |

The older 10-minute device run stayed near **59 fps** with about **19.5 MiB** resident memory, using scripted input. It does not show how the game feels in hand, and sound was not verified by listening.

[The progress page](docs/progress.md) has current status and older measurements. [BOARD.md](BOARD.md) lists open work and who holds each task. [docs/process.md](docs/process.md) explains how the board and the stage gates fit together.

## What it looks like

Captured from the device framebuffer (640x480) on a Miyoo Mini Plus, real converted maps and sprites:

| | |
|---|---|
| ![Gift Merchant stall in Prontera](docs/media/prontera-shop-stall.png) | ![Weapon dealers inside a Prontera shop](docs/media/prt_in-weapon-dealers.png) |
| Prontera: a market stall and the Gift Merchant, with the `B: talk` prompt in range | `prt_in`: Weapon Dealers, counters and barrels (the black wedge is the open wall-geometry gap) |
| ![A Prontera building front](docs/media/prontera-building.png) | |
| Prontera: a shop front drawn from its converted billboard | |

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

The menu has three tabs: **Items**, **Status** (A spends a status point) and **Look**, where A cycles the body or
hair colour through the staged palette variants (8 slots; a variant that is not on the card draws the base sprite).

## Starting a game: characters

Every launch opens a **character select** screen with three save slots. A slot that already has a character shows its
level, map and zeny: A loads it. An empty slot starts **character creation**, where the body and hair colour can be
changed (A or left/right cycles, with a live preview of the character) before A on **Begin** starts the game. B goes
back to the slot list. Slot 1 keeps the historical `save.dat`; slots 2 and 3 are `save.dat.s1` and `save.dat.s2`.

A slot's summary is read only after the cursor has rested on it for `RO_SELECT_PREVIEW_MS` (1.5 s), because reading a
save parses a whole map grid; while a slot has not been read it shows `...`. Flicking through the list therefore never
waits on a load, and pressing A on an unread slot reads just that one before deciding load-or-create.

Automation skips both screens so scripted runs behave exactly as before: `--slot N` goes straight to a slot (and a new
character there has the default colours), and `--run-ms`/`--headless` runs never show them. A `--shot` run shows the
select screen only when slot 1 is still empty, so a first-run screenshot is what a new player sees.

Walk over drops to collect them. In a menu, left/right changes tabs, A selects and B goes back. On the PC preview the arrow keys or WASD move, Space/J attacks, K interacts, L uses Bash, Enter/Escape opens the menu, Q saves and quits, and Tab/Backspace turn the camera.

Follow [the device checklist](packaging/PLAYTEST.md) when testing a build.

## Build and test

Host checks need GCC and the C math library only:

```sh
bash build.sh test                    # game rules, saves, parsers, software rasteriser, extended gameplay
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test   # the same under another compiler, warnings fatal
```

Checks that need SDL development packages (SDL2, SDL2_ttf, SDL2_mixer):

```sh
bash tools/hostcheck.sh     # real SDL/main/UI loop with original fixtures
                            # the UI run also compares block-mean golden frames against engine/test_ui_golden.h
bash build.sh ui            # character select/creation, menu and scripted-input checks
bash build.sh content       # converted content and travel; exit 77 means NOT RUN, not passed
bash build.sh shops         # S01-S07 and the access route through the real UI
```

PC preview:

```sh
bash build.sh assets
bash build.sh host
build/ro_host            # --trace events.jsonl for a machine-readable event log
```

`build.sh assets` needs your own `data.grf`, the external `extract-grf.mjs` and the pinned rAthena files; [BUILD.md](BUILD.md) has the exact commands.

Miyoo build: install an ARM cross compiler and the Miyoo SDL libraries, then run `bash build.sh all`. That stages assets, runs the host checks, builds the ARM game and benchmarks, and writes `build/ROMiyoo-playtest.zip`. Copy the zip's `App/` folder to the SD card root and launch **RO Miyoo** from Onion's Apps menu. The package also includes **RO Bench**.

The app writes `save.dat` and `log.txt` in its folder and rotates older logs. Back up an existing save before testing a new build.

## Evidence from a play session

The packaged game runs with `--trace trace.jsonl`: every player-visible event (loot, damage, level-up, shop
transaction, warp, camera turn, save) becomes one JSON line with its tick, map, position, level, HP/SP and zeny.
`packaging/launch.sh` keeps the previous session as `trace.<n>.jsonl`, next to `log.<n>.txt`, so a hand-play pass
on the device produces the evidence the open QA cards ask for without anyone taking notes. On a PC:

```sh
build/ro_host --trace events.jsonl     # or: ./build.sh host first
```

`--trace` is off by default and costs nothing when it is not given.

## Project layout

| Folder | Contents |
|---|---|
| `engine/` | Game rules, rendering, camera, audio, input, menus and tests |
| `tools/` | Asset and database converters, host harness, task board |
| `toolchain/` | SDL dependency build script |
| `packaging/` | Onion launcher and device test instructions |
| `bench/` | Device rendering benchmarks |
| `playtest-results/` | Recorded results for specific builds |
| `board/` | One card per task; `BOARD.md` is generated from it |
| `docs/` | Progress, source references, test plans and design notes |

## Where to start

- **Build or run it:** [BUILD.md](BUILD.md) and [ARCHITECTURE.md](ARCHITECTURE.md).
- **Review code or evidence:** [AI_REVIEW.md](AI_REVIEW.md).
- **Cut a release:** `tools/release.sh v<version> [--dry-run]` (host checks, SD-card zip, tag, GitHub release).
- **See what is open:** [BOARD.md](BOARD.md); claim a card before starting work.
- **Understand a past change:** [CHANGELOG.md](CHANGELOG.md) and [the pull request index](docs/pull-requests.md).

## Scope and license

The target is a single-player, pre-renewal game, eventually covering Novice, the six first jobs and their second jobs, with base levels up to 99. Multiplayer, trading, guilds and PvP are outside the current plan. Renewal and third/fourth jobs are out of scope.

The engine is C99. It loads maps and sprites from the SD card and draws them in software; the device memory target is below 48 MB. No database service or rAthena server runs on the device.

Game rules, formulas and data come in part from [rAthena](docs/sources.md), so the project uses the **GNU GPL v3.0**; see [LICENSE](LICENSE). Gravity's assets are excluded. Dependency and asset notes are in [THIRD_PARTY.md](THIRD_PARTY.md).
