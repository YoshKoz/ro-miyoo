<h1 align="center">RO Miyoo</h1>

<p align="center"><strong>Offline Ragnarok Online for the Miyoo Mini Plus</strong><br>Pre-renewal · Single player · Onion OS</p>

<p align="center">
  <a href="https://github.com/YoshKoz/ro-miyoo/actions/workflows/host-tests.yml"><img src="https://github.com/YoshKoz/ro-miyoo/actions/workflows/host-tests.yml/badge.svg?branch=main" alt="host-tests"></a>
  <a href="https://github.com/YoshKoz/ro-miyoo/actions/workflows/lint.yml"><img src="https://github.com/YoshKoz/ro-miyoo/actions/workflows/lint.yml/badge.svg?branch=main" alt="lint"></a>
  <a href="https://github.com/YoshKoz/ro-miyoo/actions/workflows/standalone-host.yml"><img src="https://github.com/YoshKoz/ro-miyoo/actions/workflows/standalone-host.yml/badge.svg?branch=main" alt="standalone-host"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-blue.svg" alt="license: GPL-3.0"></a>
  <a href="docs/progress.md"><img src="https://img.shields.io/badge/status-alpha-yellow.svg" alt="status: alpha"></a>
</p>

<p align="center">
  <a href="#what-it-looks-like">🖼️ <strong>Gallery</strong></a> ·
  <a href="#what-works-today">⚔️ <strong>Gameplay</strong></a> ·
  <a href="#run-on-a-pc">💻 <strong>PC build</strong></a> ·
  <a href="#controls-and-saves">🎮 <strong>Controls</strong></a> ·
  <a href="#build-and-install-on-miyoo">📦 <strong>Miyoo install</strong></a>
</p>

<p align="center"><a href="docs/media/prontera-building.png"><img src="docs/media/prontera-building.png" width="640" alt="A building in Prontera, captured on the Miyoo Mini Plus"></a></p>

RO Miyoo’s C99 engine draws a 640×480 RGB565 framebuffer in software. No RO server, database service,
network connection or OpenGL context is needed to play. The target is pre-renewal, pre-trans
content, base level 99, roughly 60 fps and under 48 MB of device memory. This is an alpha;
the complete game is still being built.

## What it looks like

Captured in the PC build. Click a thumbnail to open the original 640×480 frame.

| Prontera | Prontera Field 08 |
|:---:|:---:|
| <a href="docs/media/prontera-host.png"><img src="docs/media/prontera-host.png" width="210" alt="Prontera gameplay screenshot"></a> | <a href="docs/media/prt_fild08-host.png"><img src="docs/media/prt_fild08-host.png" width="210" alt="Prontera Field 08 gameplay screenshot"></a> |

## What works today

- **Playable content:** the checked-in conversion contains **14 maps**: `prontera`, `prt_fild01`..`prt_fild08`,
  `prt_in`, `izlude`, `izlude_in`, `prt_church` and `prt_castle`, so every city exit leads to a real map.
  20 monsters (the maps' own spawns), shopkeepers, portals, decor and walls, item icons and sound.
- **Exploration and combat:** eight camera angles, monster AI, drops, potions, Bash, buying and
  selling, base/job experience and stat points. Walk over drops to collect them.
- **Characters:** three save slots, character creation, body/hair palette choices and Items,
  Status and Look menus; the HUD names your class and flags Poison/Stun/Blind/Curse/sitting, the Status tab shows
  job level + progress, all seven equipment slots with refinement, compounded cards and the weapon endow, and the
  Items tab marks equipped gear with `[E]` (A takes it off). Kafra NPCs open a storage window; a job change asks
  first (`Become a Knight? A yes / B no`). Saves use **v8** and load v2–v7; v8 keeps all seven equipment slots, refinement,
  compounded cards, the weapon endow, ailment timers, sitting and Kafra storage.
  Keep backups: earlier game versions cannot read a v8 save.
- **Core progression:** Novice, the six first jobs, the 2-1 and 2-2 branches, and Super Novice have stat/advancement definitions.
  Job changes, seven equipment slots, carrying weight, weapon size modifiers, Magnum Break,
  Endure, Two-Hand Quicken and Kafra services exist in the core and host tests. Their player UI,
  NPC/content wiring and class artwork are still incomplete; see [remaining work](#remaining-work).
- **Evidence:** optional JSONL event traces record combat, loot, level-ups, shops, warps, camera
  turns and saves. Host suites cover game rules, save compatibility, drawing and the SDL/UI loop.

## Run on a PC

Use Linux or WSL with Bash, a C99 compiler and Python 3. Core tests need no SDL or game assets:

```sh
bash build.sh test
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test
```

For WSL builds, keep the checkout in the Linux filesystem (for example `~/src/ro-miyoo`)
rather than `/mnt/c/...` to avoid cross-filesystem build overhead. Windows can open it through
`\\wsl$\<distribution>\home\<user>\src\ro-miyoo`.

For the preview and SDL integration checks, install SDL2, SDL2_ttf, SDL2_mixer development
packages, pkg-config and Liberation Sans. On Debian/Ubuntu:

```sh
sudo apt-get install build-essential pkg-config python3 \
    libsdl2-dev libsdl2-ttf-dev libsdl2-mixer-dev fonts-liberation
# Use the system font without requiring uv/fonttools to subset the client font.
FONT=/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf bash build.sh assets
bash build.sh host
./build/ro_host
```

Set `FONT` to the actual TTF path on other distributions. Without that override, staging uses
`data/raw/fonts/malgun.ttf` through uv/fonttools when present, then falls back to Liberation Sans.
The app icon is optional and is generated when uv is available.

The repository holds no client data. Converting your own `data.grf` is a local step; see
[Your own game data](#your-own-game-data). `assets/` and `build/` are local output directories.

## Controls and saves

- **D-pad:** move. **A:** attack (hold to repeat). **B:** talk to a shopkeeper or use a potion.
- **X:** Bash, costing 8 SP at the baseline/Lv 1–5 and 15 SP at Lv 6–10.
- **L / R:** rotate the camera by 45°. **START / MENU:** open or close the menu and pause.
- **SELECT:** save and quit. In menus, left/right changes tabs, A selects and B goes back.

On a PC, arrows/WASD move, Space/J attacks, left Ctrl/K interacts, left Shift/L uses Bash,
Enter/Escape opens the menu, Tab/Backspace turns the camera, and right Ctrl/Q saves and quits.

Interactive launches open character selection. A loads an occupied slot or creates a character
in an empty one; choose body/hair colours and select **Begin**. Slot files are `save.dat`,
`save.dat.s1` and `save.dat.s2` in the working directory (the app folder on Onion).
Back up all three before replacing an installation. Automated `--slot N`, `--run-ms` and
`--headless` runs can bypass selection; see [BUILD.md](BUILD.md).

## Checks and device status

```sh
bash tools/hostcheck.sh   # generated fixtures through the real SDL/main/UI/render/core path
bash build.sh ui          # character selection, menus, scripted input and golden frames
bash build.sh content     # staged maps, sprites, databases, travel and placement assertions
bash build.sh shops       # S01–S07 plus the shop access route
python3 tools/board.py check
```

Run `assets` before the content/UI/shop checks. Exit **77 means NOT RUN** when required content
is missing. The core suite enables ASan/UBSan when supported. Host checks and synthetic routes
do not establish device performance, visual correctness, sound quality or how controls feel.

Local validation of the combined PR #81/#82 candidate is recorded in [issue #85](https://github.com/YoshKoz/ro-miyoo/issues/85).
The strict-C99 `putenv` declaration issue on glibc is fixed in `tools/hostcheck.sh` by enabling
`_DEFAULT_SOURCE`. Direct GCC and Clang hostcheck runs pass without the external wrapper;
[the fix dossier](playtest-results/2026-11-19-hostcheck-fix/RESULTS.md) preserves the earlier failure and new proof. Native Windows/MSYS2 and current-device acceptance
remain separate from the Linux/WSL results.

There is **no complete physical playtest of current main**. Historical device evidence includes
[eight field camera angles at 57.5–59.6 fps and 19.0 MiB peak memory](playtest-results/2026-11-13-expanded-harness/2ec179f/STARTUP-GATE.md).
The [2026-11-15 device attempt](playtest-results/2026-11-15-device-route/ca4e4718/RESULTS.md)
did not present a first frame and reported full `/config` storage and low free RAM. That is the
last recorded condition, not a fresh measurement. Recheck it before another device run.
[Progress](docs/progress.md) and [playtest results](playtest-results) retain evidence for specific
builds; those results do not automatically apply to later changes.

## Build and install on Miyoo

Prepare the pinned ARM hard-float toolchain and Miyoo SDL dependency tree described in
[BUILD.md](BUILD.md#build-for-miyoo-mini-plus), then run:

```sh
bash build.sh all
```

This stages assets, runs core/content/shop checks, builds the ARM game and benchmarks, and
writes `build/ROMiyoo-playtest.zip`. UI checks run separately. Copy the ZIP's **App/** folder
to the SD-card root, then launch **RO Miyoo** from Onion's Apps menu. **RO Bench** is included.

The launcher rotates logs and event traces in the app folder. For the same event evidence on a PC:

```sh
./build/ro_host --trace events.jsonl
```

Follow the [physical checklist](packaging/PLAYTEST.md) for hand-play and the
[guarded harness guide](docs/device-harness-hardening.md) for automated device work.

## Your own game data

A release ZIP (`build/ROMiyoo-release.zip`, attached to each GitHub release) runs out of the box on the
synthetic playtest map. It contains **no Ragnarok maps, sprites, sounds or fonts**:
`tools/release.sh` refuses to publish a ZIP that does (`tools/release_guard.py`). For the real world,
convert your own copy of the client:

1. Get the converter inputs: your own `data.grf`, the external `extract-grf.mjs`, Node 18+, uv and the
   rAthena tree at the commit in [docs/sources.md](docs/sources.md). Details:
   [BUILD.md](BUILD.md#prepare-game-data).
2. In a checkout of the release tag, convert and stage:

   ```sh
   # BGM_DIR is optional: without the client's BGM folder the game runs silent.
   BGM_DIR=/path/to/client/BGM \
       tools/ro_assets.sh /path/to/data.grf /path/to/extract-grf.mjs /path/to/rathena   # writes data/conv/
   bash build.sh assets                                                                 # data/conv -> assets/
   ```

3. Copy `assets/` over `App/ROMiyoo/assets/` on the SD card.

`data/`, `assets/` and every `*.grf` are ignored by Git. Keep them local: never commit, upload or
attach them to a release.

## Remaining work

1. **Finish progression content and controls.** Complete NPC/content wiring and dialogue,
   controls for the remaining skills, weight feedback and job-specific body sprites. Class/job information,
   equipment rows, job-change confirmation and Kafra storage already have player-facing UI; their
   presence does not prove complete playable progression for every class.
2. **Validate the expanded content pipeline.** Audit all 14 converted maps, their warp destinations,
   NPCs and monster coverage against the exact candidate build. The expanded conversion includes 20 monsters;
   old three-map/four-monster results do not validate this candidate. Ground item sprites, headgear and
   more player bodies remain open.
3. **Fix visual gaps.** Interior walls, building billboards seen from other camera angles and
   portal/decor depth need comparison against the client and device screenshots.
4. **Validate the current package on hardware.** Recheck startup, all camera angles, shops,
   travel/combat feel, save/reload, repeated Onion launches and audio by listening. M01–M06
   physical acceptance remains incomplete.

[Track B's work packages](docs/archive/instructions-track-b.md) describe the pipeline/UI work.
[TODO.md](docs/archive/TODO-2026-11-13-audit.md) contains the older asset audit and open visual issues;
[BOARD.md](BOARD.md) holds task ownership and acceptance criteria. Some historical statuses
still need reconciliation with the later Track A merges.

## Project layout and contributing

[Build and install](BUILD.md) · [Architecture](ARCHITECTURE.md) · [Performance budget](docs/perf-budget.md) · [Task board](BOARD.md) · [Changelog](CHANGELOG.md) · [Device checklist](packaging/PLAYTEST.md)

`engine/` contains the game and C tests; `tools/` holds converters and test/board tooling;
`toolchain/` builds pinned SDL dependencies; `packaging/` contains Onion launchers;
`bench/` holds device benchmarks. `data/` is the tracked client-data staging/conversion tree.
`docs/` contains design notes and references; `playtest-results/` preserves historical evidence.

For agent onboarding, start with [AGENTS.md](AGENTS.md). Use a branch and pull request, run the checks, and coordinate [CHANGELOG.md](CHANGELOG.md) updates with the integrator.
Read [CONTRIBUTING.md](CONTRIBUTING.md), [the work process](docs/process.md) and
[AI_REVIEW.md](AI_REVIEW.md) before changing code or making evidence claims.
Reviews and PRs are project convention; do not assume GitHub branch protection is enforced.
Report vulnerabilities through [SECURITY.md](SECURITY.md).

## Scope and license

The plan covers Novice, the six original first jobs and their pre-trans second jobs.
The current core defines the 2-1 and 2-2 branches and Super Novice; content and class artwork remain incomplete. Multiplayer, trading,
guilds, PvP, Renewal and third/fourth jobs are outside scope.

Engine code uses **GNU GPL v3.0** because game rules and formulas derive in part from rAthena;
see [LICENSE](LICENSE) and [sources.md](docs/sources.md). Ragnarok artwork, maps, audio and
client fonts retain their respective rights holders' terms; the code license does not cover them.
Do not add GRFs, converted client data, proprietary fonts or personal saves.
See [THIRD_PARTY.md](THIRD_PARTY.md) for dependency notes.
