# Agent Instructions — RO Miyoo

RO Miyoo is an offline single-player C99 game for the Miyoo Mini Plus with Onion OS. Follow [BUILD.md](BUILD.md) for
dependencies and commands, and use [ARCHITECTURE.md](ARCHITECTURE.md) to locate the subsystem before editing.

## 1. Core Technical Constraints (Never Break These)
- **Language & Rendering:** Pure C99, software rendering (640x480 RGB565), no OpenGL, no external server or database.
- **Hardware Budget:** Target ~60 FPS and keep peak memory well below **48 MB** on the Miyoo Mini Plus (ARMv7 Cortex-A7).
- **No Dynamic Allocation in Game Loop:** Only allocate memory when loading a map or asset; always free it cleanly on map change or exit.
- **Game Scope:** Pre-renewal / pre-trans only (Novice, 6 original first jobs, original 2-1 and 2-2 jobs, max level 99). No Renewal, no 3rd/4th jobs, no multiplayer.
- **Assets:** Never commit proprietary Gravity files (`data.grf`, extracted sprites/maps/audio) or personal `save.dat` files.
- **Client data for testing:** the owner's `data.grf` is their own copy of the client, kept locally outside the repository (point `RO_DATA` at it, see [BUILD.md](BUILD.md)) and used only to test the complete build. Never commit, upload or package it, or anything converted from it. `data/` and `assets/` stay local. Only `build.sh package-release` output may be published.

## 2. How to Work
1. Create a branch (`fix/...`, `feat/...`, `docs/...`). Never push directly to `main`; changes go in through a pull request.
2. Keep the change small and in `engine/` or `tools/`.
3. Verify before finishing:
   - Always: `bash build.sh test` (0 errors, 0 compiler warnings).
   - With SDL2 dev libraries: `bash tools/hostcheck.sh`, and `bash build.sh content`, `ui`, `shops` when the data is local.
   - Changes to `tools/ro_db.py` or `tools/ro_mob_scan.py`: also `tools/test_ro_db_pipeline.py`, normally and with `-O`.
   - With a Miyoo SDK: `EXTRA_CFLAGS=-Werror RO_VERSION="$(git rev-parse HEAD)" bash build.sh arm`. A missing SDK is NOT RUN, not a pass.
4. Add one short factual bullet to `CHANGELOG.md`.
5. Report what actually ran. A check that did not run is NOT RUN, never "passed". A device claim needs a real device run.

## Mandatory Report Format for Yoshi
Yoshi is the project owner and playtester. **Every time you finish a task, end your message with this exact summary in plain, non-technical Dutch** (no C jargon, no git hashes):

> **Klaar voor Yoshi:**
> - **Wat ik heb gebouwd/opgelost:** (1-2 simpele zinnen)
> - **Wat jij hiervan merkt in het spel:** (bijv. "De game hapert minder in gebouwen" of "Je kunt nu van baan wisselen")
> - **Hoe je het kunt testen:** (concrete stappen op de PC of Miyoo Mini Plus)
> - **Volgende stap:** (welke `TASK-XX` hierna aan de beurt is)
