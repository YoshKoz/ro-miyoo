# Agent Instructions — RO Miyoo

**Verplicht vóór iedere taak:** lees de actuele [docs/SAMENWERKING.md](docs/SAMENWERKING.md) op GitHub main. Die pagina bepaalt reserveringen, exclusieve bestandsgrenzen, één integrator voor gedeelde documentatie en de gezamenlijke afronding van PR #81/#82. Claim geen werk uitsluitend in een lokale branch.

You are working on **RO Miyoo**, an offline single-player C99 Ragnarok Online game for the **Miyoo Mini Plus (Onion OS)**.
Keep your workflow simple, clean, and strictly scoped.

**Current task queue:** follow the coordinated cards/claims in BOARD.md and SAMENWERKING.md. The checked feature roadmap below records the implemented baseline; do not restart completed work from an old handoff.

## 1. Core Technical Constraints (Never Break These)
- **Language & Rendering:** Pure C99, software rendering (640x480 RGB565), no OpenGL, no external server or database.
- **Hardware Budget:** Target ~60 FPS and keep peak memory well below **48 MB** on the Miyoo Mini Plus (ARMv7 Cortex-A7).
- **No Dynamic Allocation in Game Loop:** Only allocate memory when loading a map or asset; always free it cleanly on map change or exit.
- **Game Scope:** Pre-renewal / pre-trans only (Novice, 6 original first jobs, original 2-1 and 2-2 jobs, max level 99). No Renewal, no 3rd/4th jobs, no multiplayer.
- **Assets:** Never commit proprietary Gravity files (`data.grf`, extracted sprites/maps/audio) or personal `save.dat` files.

## 2. How to Work (Step-by-Step Loop)
1. **Pick the next unfinished task** from the **Active Roadmap** below (work strictly top-to-bottom, one small task at a time).
2. **Create a branch** (`fix/...` or `feat/...`) in `YoshKoz/ro-miyoo`. Never push directly to `main` without owner approval.
3. **Implement the change** cleanly in `engine/` or `tools/`.
4. **Verify your work** before finishing:
   - Always run: `bash build.sh test` (must pass with 0 errors and 0 compiler warnings).
   - If SDL2 dev libraries are installed on the host, also run: `bash tools/hostcheck.sh`.
   - For changes to `tools/ro_db.py` or `tools/ro_mob_scan.py`, also run `tools/test_ro_db_pipeline.py` normally and with `-O`, using the existing converter interpreter with PyYAML (`/usr/bin/python3` on the validated WSL host). Missing coverage/dependencies are BLOCKED, not PASS; do not install automatically without existing owner authorization.
   - With a configured Miyoo SDK: source its env.sh in the same command/session (separate AI terminal calls may not retain exports), verify the scoped SDK environment and run `EXTRA_CFLAGS=-Werror RO_VERSION="$(git rev-parse HEAD)" bash build.sh arm` for build/gameplay changes. Record actual target compiler/exit and keep this separate from device acceptance. Missing SDK is BLOCKED/NOT RUN, not ARM PASS. With qemu-user installed, also run `ARM_CORE_ONLY=1 bash build.sh armtest` for simulation/save changes; this proves ARM engine execution, not device rendering/performance.
   - For changes to SDK bootstrap/lock: run `python3 toolchain/test_setup_wsl.py` normally and with `-O`, and `bash toolchain/test-pins.sh`; preserve original build failures. For package writer changes also run `tools/test_package_zip.py` normally/-O and verify real Unicode asset names after ZIP roundtrip. User-local setup and commands are in BUILD.md.
   - Update `CHANGELOG.md` with a short, factual bullet point of what changed. Only the assigned integrator edits shared instructions/changelog/BOARD; another agent supplies a proposal. After every package record actual tests, remaining work, exact file ownership and next step in the current collaboration handoff. Mark review before merge and Done only after accepted merge.
5. **Report to Yoshi in plain language** (see Section 4).

## Physical playtest handoff

For physical-test preparation/execution read `docs/PLAYTEST-AI.md` after current-main
SAMENWERKING and your assigned card. New runs use `tools/playtest_kit.py`; preserve raw
failed logs and explicit NOT RUN/BLOCKED. The legacy physical checker is structural only.
Yoshi confirms physical observations; no host result or AI inference closes a device gate.
Only the designated integrator updates shared instructions/cards/BOARD after review.

## 3. Active Roadmap (Work Top-to-Bottom)

### Phase A: Polish & Bugfixes (Current Focus)
- [x] **TASK-01 (Portal Render Cap):** In `engine/render.c`, cap the maximum number of warp portals drawn in a single frame (e.g., max 8 closest on-screen portals) so maps with many warps like `prt_in` (27 warps) never drop frames. Add a unit/render check if applicable. *(Implemented: host-verified, device NOT RUN)*
- [x] **TASK-02 (NPC & Decor Dithering):**
  - [x] **TASK-02a (Scaled Decor Dithering):** Scaled decor dithering over the player via `sg_quad_key_dither` in `soft_gfx` / `engine/render.c`. *(Implemented: host-verified, device NOT RUN)*
  - [x] **TASK-02b (NPC Dithering & Foot Alignment):** Decor that sorts in front of an NPC now dithers over the pixels that NPC actually drew, so the NPC stays visible like the player does. Every `.act` frame's own feet origin drives placement, pinned by assertions on all NPCs of the three converted maps. *(Implemented: host-verified, device NOT RUN)*
- [x] **TASK-03 (Icon Cache LRU):** In `engine/render.c` (`ro_draw_icon`), replace the direct-mapped `id % ICON_CACHE` slot lookup with a proper Least-Recently-Used (LRU) lookup (matching `text_get`) so item icons never collide and reload every frame. *(Implemented: host-verified, device NOT RUN)*
- [x] **TASK-04 (Expand Neighbouring Maps):** In `tools/ro_assets.sh` and `tools/ro_db.py`, add support and conversion targets for `prt_fild01`..`prt_fild07`, `izlude`, `izlude_in`, `prt_church`, and `prt_castle` so city exits connect to real maps. *(Implemented: host-verified, device NOT RUN)*

### Phase B: Combat & Job Progression (Novice -> Swordsman -> Knight)
- [x] **TASK-05 (Equipment & Weapon ATK):** Extend `RoPlayer` in `engine/core.h` / `engine/core.c` to support equipped weapon ATK and basic armor DEF instead of hardcoded `RO_WEAPON_ATK`, while keeping save-file backwards compatibility (bump `RO_SAVE_VERSION` safely or preserve v3 loading). *(Implemented: host-verified, device NOT RUN)*
- [x] **TASK-06 (Job System Foundation):** Add `job_id` (Novice, Swordsman, Knight) and job-specific HP/SP modifiers and job-level stat bonuses to `ro_recalc_stats` in `engine/core.c` following pre-renewal rAthena formulas. *(Implemented: host-verified, device NOT RUN)*
- [x] **TASK-07 (Job Change Quest / NPC):** Add a Job Changer NPC interaction so a Novice at Job Level 10 can change into a Swordsman (and later Knight), unlocking class skills. *(Implemented: host-verified, device NOT RUN)*

### Phase C: Full Pre-Renewal Classes, Elemental Combat, Refinement, Cards & World Services (`WP-A01`..`WP-A60`)
- [x] **WP-A01..WP-A10 (Core Job System, 7 Equip Slots, 2-1 Jobs & Kafra Respawn):** Integrated `ro_jobs`, v6 saves, 7 equipment slots, 50%/90% weight thresholds, all 2-1 jobs, and Kafra save/heal service. *(Implemented: host-verified, device NOT RUN)*
- [x] **WP-A11..WP-A60 (All 2-2 Jobs, Super Novice, MATK/MDEF, 10×10 Elements, 25+ Class Skills, 35+ Weapons/Accessories, Refinement, Cards, Wings/Potions/Ailments, Sitting, Storage & Looter/MVP AI):** Full pre-renewal expansion across `engine/ro_jobs.*` and `engine/core.*` with 109 job checks and expanded gameplay/regression test suites. *(Implemented: host-verified, device NOT RUN)*

## 4. Mandatory Report Format for Yoshi
Yoshi is the project owner and playtester. **Every time you finish a task, end your message with this exact summary in plain, non-technical Dutch** (no C jargon, no git hashes):

> **Klaar voor Yoshi:**
> - **Wat ik heb gebouwd/opgelost:** (1-2 simpele zinnen)
> - **Wat jij hiervan merkt in het spel:** (bijv. "De game hapert minder in gebouwen" of "Je kunt nu van baan wisselen")
> - **Hoe je het kunt testen:** (concrete stappen op de PC of Miyoo Mini Plus)
> - **Volgende stap:** (welke `TASK-XX` hierna aan de beurt is)