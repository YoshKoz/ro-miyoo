# Review Guide — RO Miyoo

This guide defines how code, pull requests, and test results are reviewed for **RO Miyoo** (offline single-player C99 game for the Miyoo Mini Plus on Onion OS).

## 1. Current Status & Focus
- **Active Workflow:** Follow the **Active Roadmap** in `AGENTS.md` (`Phase A` polish/bugfixes first, then `Phase B` equipment and job progression).
- **Primary Repository:** All development and PR reviews happen in branches on `YoshKoz/ro-miyoo` (`fix/...`, `feat/...`). Never push directly to `main`.
- **Latest Verified Baseline:** Commit `5694ee0` (PR #44) verified the host suite and device startup/camera gates. Treat newer changes as unverified until tested.

## 2. Technical Review Checklist
When reviewing code or pull requests (from Qwen or any contributor), check these six areas:

- **Game Rules & Scope:** Compare formulas against pre-renewal rAthena references (`docs/sources.md`). Keep strict scope: Novice, 6 original first jobs, and original 2-1/2-2 jobs up to level 99. Reject Renewal mechanics or 3rd/4th jobs.
- **Memory & Performance (Hardware Targets):**
  - Target **~60 FPS** (minimum 30 FPS) in software rendering (640x480 RGB565).
  - Keep peak resident memory (`VmHWM` / `VmRSS`) well below **48 MB**.
  - Verify there are **no dynamic allocations** (`malloc`/`calloc`/`realloc`) inside the per-tick simulation or frame render loops.
- **Save Safety:** Check that save changes preserve backwards compatibility (or cleanly migrate older saves) and never overwrite an unreadable save file (`save.dat.bad` protection).
- **Map Changes & Assets:** Verify exit rectangles, arrival coordinates, and resource cleanup across repeated map warps. Never allow proprietary Gravity files (`data.grf`, extracted sprites/maps/audio) or personal saves in commits.
- **Input & Menus:** Check button edge-handling vs. held buttons so closing a menu or shop (`B`) never triggers a world action (like drinking a potion) on the same frame.
- **Packaging & Dependencies:** Ensure `build.sh` bundles only required libraries and does not re-introduce unused EGL/GLES software stubs.

## 3. Required Checks Before Merging
Every code change must pass these host checks before a PR is marked ready:

```sh
bash build.sh test          # Core rules, saves, parsers, software rasteriser, gameplay (0 warnings)
bash tools/hostcheck.sh     # Real SDL/main/UI/render loop with synthetic fixtures (requires SDL2 dev libs)