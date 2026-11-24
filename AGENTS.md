# Agent Instructions — RO Miyoo

Read [the collaboration rules](docs/SAMENWERKING.md) on current `main` before editing. Check [BOARD.md](BOARD.md), the open pull requests and [issue #92](https://github.com/YoshKoz/ro-miyoo/issues/92) for active claims. Pick a Ready task within your assigned scope and get its file reservation confirmed on GitHub. You can run the onboarding checks in a clean checkout while waiting for a reservation.

RO Miyoo is an offline single-player C99 game for the Miyoo Mini Plus with Onion OS.

## First build

Follow [BUILD.md](BUILD.md) for dependencies and commands. Start with `bash build.sh test`. With the SDL development packages installed, use the PC preview to check your changes and run `bash tools/hostcheck.sh`. Use [ARCHITECTURE.md](ARCHITECTURE.md) to locate the subsystem before editing.

## Handoff for a second AI

1. From a clean checkout of current `main`, run `bash build.sh test` and `bash tools/hostcheck.sh`. Record the tested commit and the results. [BUILD.md](BUILD.md) lists the host dependencies and PC preview commands.
2. Check [issue #92](https://github.com/YoshKoz/ro-miyoo/issues/92) and [BOARD.md](BOARD.md). Ask the coordinator to confirm a Ready task and its exact file scope before editing. The five tasks QA-036, ART-037, ART-038, ART-039 and QA-040 are assigned to Codex.
3. If reviewing the [yoshi-01 report](playtest-results/2026-11-20-device/b48be28/RESULTS.md), keep observations on build `b48be28`. Use [the playtest guide](docs/PLAYTEST-AI.md) for evidence collection. Record physical checks as `NOT RUN` when no tester is available. Yoshi has requested an automated handoff with no manual testing assigned to him.

## 1. Core Technical Constraints (Never Break These)
- **Language & Rendering:** Pure C99, software rendering (640x480 RGB565), no OpenGL, no external server or database.
- **Hardware Budget:** Target ~60 FPS and keep peak memory well below **48 MB** on the Miyoo Mini Plus (ARMv7 Cortex-A7).
- **No Dynamic Allocation in Game Loop:** Only allocate memory when loading a map or asset; always free it cleanly on map change or exit.
- **Game Scope:** Pre-renewal / pre-trans only (Novice, 6 original first jobs, original 2-1 and 2-2 jobs, max level 99). No Renewal, no 3rd/4th jobs, no multiplayer.
- **Assets:** Never commit proprietary Gravity files (`data.grf`, extracted sprites/maps/audio) or personal `save.dat` files.
- **Client data for testing:** the owner's `data.grf` is their own copy of the client, kept locally outside the repository (point `RO_DATA` at it, see [BUILD.md](BUILD.md)) and used only to test the complete build. Never commit, upload or package it, or anything converted from it. `data/` and `assets/` stay local. Only `build.sh package-release` output may be published.

## 2. How to Work (Step-by-Step Loop)
1. **Pick the next unfinished task** from the [task board](BOARD.md) after checking dependencies and reservations.
2. **Create a branch** (`fix/...` or `feat/...`) in `YoshKoz/ro-miyoo`. Never push directly to `main` without owner approval.
3. **Implement the change** cleanly in `engine/` or `tools/`.
4. **Verify your work** before finishing:
   - Always run: `bash build.sh test` (must pass with 0 errors and 0 compiler warnings).
   - If SDL2 dev libraries are installed on the host, also run: `bash tools/hostcheck.sh`.
   - For changes to `tools/ro_db.py` or `tools/ro_mob_scan.py`, also run `tools/test_ro_db_pipeline.py` normally and with `-O`, using the existing converter interpreter with PyYAML (`/usr/bin/python3` on the validated WSL host). Missing coverage/dependencies are BLOCKED, not PASS; do not install automatically without existing owner authorization.
   - With a configured Miyoo SDK: source its env.sh in the same command/session (separate AI terminal calls may not retain exports), verify the scoped SDK environment and run `EXTRA_CFLAGS=-Werror RO_VERSION="$(git rev-parse HEAD)" bash build.sh arm` for build/gameplay changes. Record actual target compiler/exit and keep this separate from device acceptance. Missing SDK is BLOCKED/NOT RUN, not ARM PASS. With qemu-user installed, also run `ARM_CORE_ONLY=1 bash build.sh armtest` for simulation/save changes; this proves ARM engine execution, not device rendering/performance.
   - For changes to SDK bootstrap/lock: run `python3 toolchain/test_setup_wsl.py` normally and with `-O`, and `bash toolchain/test-pins.sh`; preserve original build failures. For package writer changes also run `tools/test_package_zip.py` normally/-O and verify real Unicode asset names after ZIP roundtrip. User-local setup and commands are in BUILD.md.
   - Update `CHANGELOG.md` with a short, factual bullet point of what changed. Only the assigned integrator edits shared instructions/changelog/BOARD; another agent supplies a proposal. After every package record actual tests, remaining work, exact file ownership and next step in the current collaboration handoff. Mark review before merge and Done only after accepted merge.
5. **Report to Yoshi in plain language** (see the report format below).

## Physical playtest handoff

For physical-test preparation/execution read `docs/PLAYTEST-AI.md` after current-main
SAMENWERKING and your assigned card. New runs use `tools/playtest_kit.py`; preserve raw
failed logs and explicit NOT RUN/BLOCKED. The legacy physical checker is structural only.
Yoshi confirms physical observations; no host result or AI inference closes a device gate.
Only the designated integrator updates shared instructions/cards/BOARD after review.

## Project history

Use [CHANGELOG.md](CHANGELOG.md) for completed changes and [TODO.md](docs/archive/TODO-2026-11-13-audit.md) for the historical content audit. Use the board for current assignments.

## Mandatory Report Format for Yoshi
Yoshi is the project owner and playtester. **Every time you finish a task, end your message with this exact summary in plain, non-technical Dutch** (no C jargon, no git hashes):

> **Klaar voor Yoshi:**
> - **Wat ik heb gebouwd/opgelost:** (1-2 simpele zinnen)
> - **Wat jij hiervan merkt in het spel:** (bijv. "De game hapert minder in gebouwen" of "Je kunt nu van baan wisselen")
> - **Hoe je het kunt testen:** (concrete stappen op de PC of Miyoo Mini Plus)
> - **Volgende stap:** (welke `TASK-XX` hierna aan de beurt is)
