# RO Miyoo

[![host-tests](https://github.com/YoshKoz/ro-miyoo/actions/workflows/host-tests.yml/badge.svg?branch=main)](https://github.com/YoshKoz/ro-miyoo/actions/workflows/host-tests.yml)
[![lint](https://github.com/YoshKoz/ro-miyoo/actions/workflows/lint.yml/badge.svg?branch=main)](https://github.com/YoshKoz/ro-miyoo/actions/workflows/lint.yml)
[![standalone-host](https://github.com/YoshKoz/ro-miyoo/actions/workflows/standalone-host.yml/badge.svg?branch=main)](https://github.com/YoshKoz/ro-miyoo/actions/workflows/standalone-host.yml)
[![license: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)
[![platform: Miyoo Mini Plus](https://img.shields.io/badge/platform-Miyoo%20Mini%20Plus-orange.svg)](packaging/PLAYTEST.md)
[![language: C99](https://img.shields.io/badge/language-C99-00599C.svg)](ARCHITECTURE.md)
[![status: alpha](https://img.shields.io/badge/status-alpha-yellow.svg)](docs/progress.md)

**Build** [BUILD.md](BUILD.md) · **Board** [BOARD.md](BOARD.md) · **Changelog** [CHANGELOG.md](CHANGELOG.md) ·
**Process** [docs/process.md](docs/process.md) · **Playtest** [packaging/PLAYTEST.md](packaging/PLAYTEST.md)

A small, offline Ragnarok Online game for the **Miyoo Mini Plus running Onion OS**. It uses pre-renewal game rules
and runs as one C99 program. It does not connect to an RO server.

Explore the Prontera slice (14 maps), fight monsters, collect drops, use potions and Bash, buy and sell items, spend
stat points, turn the camera, pick one of three save slots and save your character. The full Novice-to-Knight game is
still being built.

**You need your own Ragnarok Online assets** for maps, sprites and audio. They are not in this repository. Without
them the engine falls back to a test map and placeholder graphics; real content cannot be rebuilt from a fresh
checkout.

## Features

| Area | What works |
|---|---|
| World | 14 maps in the default slice: `prontera`, `prt_fild01`–`prt_fild08`, `prt_in`, `izlude`, `izlude_in`, `prt_church`, `prt_castle`; isometric camera with 8 yaw steps |
| Rendering | Software 640x480 RGB565 rasteriser, no OpenGL; converted GND/RSW decor as billboards; decor in front of the player or an NPC dithers so both stay visible |
| Combat | Pre-renewal stats, hit/flee/crit, monster AI, respawn, Poring/Pupa/Lunatic/Drops |
| Progression | Base levels to 99, stat points, weapon ATK and armour DEF (save v5, v2–v4 still load) |
| Character | Three save slots, character select and creation with body/hair colour preview |
| Items | Inventory, potions, ground drops, item icons from the client's own interface |
| Shops | Buy and sell at the client's prices, S01–S07 covered by host checks |
| UI | Items/Status/Look menu, HUD, shop windows, client chrome and the subset Malgun Gothic font |
| Evidence | `--trace events.jsonl` logs loot, damage, level-up, shops, warps, camera turns and saves |
| Audio | Map BGM and the client's sound effects (SDL_mixer) |

## Status

The host baseline is green; the current `main` has **no full physical playtest** yet.

| Area | State |
|---|---|
| Host checks | **Verified.** `build.sh test` runs 219 checks on GCC and Clang (`-Werror`, 0 warnings); `build.sh content` 82/82, `build.sh ui` 32/32, `build.sh shops` S01–S07 plus the access route. |
| SDL host loop | **Verified.** `tools/hostcheck.sh`: 22 continuous checks, 48 UI edge scenarios, 4 negative cases and the evidence regressions. |
| Device, 2026-11-13 | **Verified.** 8/8 camera angles on `prt_fild08` at 57.5–59.6 fps, 19.0 MiB peak ([startup gate](playtest-results/2026-11-13-expanded-harness/2ec179f/STARTUP-GATE.md)). |
| Device, 2026-11-15 | **Blocked, not a game regression.** No candidate presents a first frame: `/config` is 100 % full and free RAM is ~27 MB instead of ~62 MB. Core dumps cannot be written ([report](playtest-results/2026-11-15-device-route/ca4e4718/RESULTS.md)). |
| Shops and camera on device | **Host-verified only** for the current work ([host dossier](playtest-results/2026-11-15-host-shop-yaw/RESULTS.md)). |
| 14-map asset conversion | **NOT RUN on this host**: needs `data.grf`, `extract-grf.mjs` and the pinned rAthena tree. The default map list is in `tools/ro_assets.sh`. |
| Physical checks M01–M06 | **Incomplete.** No hand-played pass exists for the current build ([checklist](packaging/PLAYTEST.md)). |

The older 10-minute device run stayed near **59 fps** with about **19.5 MiB** resident memory, using scripted input.
It does not show how the game feels in hand, and sound was not verified by listening.

[docs/progress.md](docs/progress.md) has the longer history. [BOARD.md](BOARD.md) lists open work and who holds each
task. [docs/process.md](docs/process.md) explains how the board and the stage gates fit together.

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

Walk over drops to collect them. In a menu, left/right changes tabs, A selects and B goes back. On the PC preview the
arrow keys or WASD move, Space/J attacks, K interacts, L uses Bash, Enter/Escape opens the menu, Q saves and quits, and
Tab/Backspace turn the camera.

Follow [the device checklist](packaging/PLAYTEST.md) when testing a build.

## Build and test

Host checks need GCC and the C math library only:

```sh
bash build.sh test                    # 219 checks: rules, saves, parsers, rasteriser, gameplay
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test   # the same under another compiler, warnings fatal
```

Checks that need SDL development packages (SDL2, SDL2_ttf, SDL2_mixer):

```sh
bash tools/hostcheck.sh     # real SDL/main/UI loop with original fixtures
                            # the UI run also compares block-mean golden frames against engine/test_ui_golden.h
bash build.sh ui            # character select/creation, menu and scripted-input checks (32/32)
bash build.sh content       # converted content and travel; exit 77 means NOT RUN, not passed
bash build.sh shops         # S01-S07 and the access route through the real UI
```

PC preview:

```sh
bash build.sh assets
bash build.sh host
build/ro_host            # --trace events.jsonl for a machine-readable event log
```

`build.sh assets` needs your own `data.grf`, the external `extract-grf.mjs` and the pinned rAthena files; [BUILD.md](BUILD.md)
has the exact commands.

Miyoo build: install an ARM cross compiler and the Miyoo SDL libraries, then run `bash build.sh all`. That stages
assets, runs the host checks, builds the ARM game and benchmarks, and writes `build/ROMiyoo-playtest.zip`. Copy the
zip's `App/` folder to the SD card root and launch **RO Miyoo** from Onion's Apps menu. The package also includes
**RO Bench**.

The app writes `save.dat` and `log.txt` in its folder and rotates older logs. Back up an existing save before testing a
new build.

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

## Contributing

Work lands through a branch and a pull request; `main` is protected by review and CI. Read
[docs/process.md](docs/process.md) for the board, card and stage-gate rules, claim a card before starting, and run
`bash build.sh test` (and `tools/hostcheck.sh` when SDL is installed) before opening the PR. [CONTRIBUTING.md](CONTRIBUTING.md)
has the short version. Report vulnerabilities through [SECURITY.md](SECURITY.md), not a public issue.

## Where to start

- **Build or run it:** [BUILD.md](BUILD.md) and [ARCHITECTURE.md](ARCHITECTURE.md).
- **Review code or evidence:** [AI_REVIEW.md](AI_REVIEW.md).
- **Cut a release:** `tools/release.sh v<version> [--dry-run]` (host checks, SD-card zip, tag, GitHub release).
- **See what is open:** [BOARD.md](BOARD.md); claim a card before starting work.
- **Understand a past change:** [CHANGELOG.md](CHANGELOG.md) and [the pull request index](docs/pull-requests.md).

## Scope and license

The target is a single-player, pre-renewal game, eventually covering Novice, the six first jobs and their second jobs,
with base levels up to 99. Multiplayer, trading, guilds and PvP are outside the current plan. Renewal and third/fourth
jobs are out of scope.

The engine is C99. It loads maps and sprites from the SD card and draws them in software; the device memory target is
below 48 MB. No database service or rAthena server runs on the device.

Game rules, formulas and data come in part from [rAthena](docs/sources.md), so the project uses the **GNU GPL v3.0**;
see [LICENSE](LICENSE). Gravity's assets are excluded. Dependency and asset notes are in [THIRD_PARTY.md](THIRD_PARTY.md).
