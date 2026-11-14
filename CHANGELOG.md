# Changelog

Selected changes from git history and the recorded tests. No release has been published. Results apply to the named build, assets and test conditions.

## 2026-11-14 — Client UI chrome and crisp HUD text

- HUD and menu text now render with `TTF_RenderUTF8_Solid` at 13 px instead of blended at 12 px. The client draws its UI face as a 1-bit bitmap (Gulim through GDI), so blended glyphs left a grey fringe that read as blur over cobblestone, and the four-way black outline then thickened it further. Text keeps the client's white-on-black outline.
- The menu window is now the client's own nine-slice (`basic_interface\sysbox_comparison_*`: rounded tiles, white highlight, 1 px black rule, light blue body) instead of drawn rectangles, with a centred white title on the client's blue gloss bar and a 1 px dark shadow.
- Menu and shop lists sit on a white inset with the client's thin frame, an alternating row tint and tan selection; the footer key hints use the client's dark navy, and the Close key is the client's own `btn_close` bitmap (42x20, 닫기 baked in) with the drawn text button kept as the asset-free fallback.
- The shop window no longer repeats Zeny: the HUD already carries it and the row sat on the list panel's edge.
- `UI_CACHE` 12 -> 32. The nine-slice frame alone needs nine of the twelve slots, which had silently pushed the tab icons out of the cache, so the tabs fell back to plain rectangles.
- The chrome needs `assets/ui` staged (`./build.sh assets` after `tools/ro_ui.py`); without it every piece falls back to the drawn rectangles, so an asset-free build still has a usable menu. Host suites after the change: 181 core checks, 63 content checks, 30 UI checks, 54 hostcheck blocks (GCC and Clang).
- Device, audio and physical appearance: **NOT RUN** (the handheld was off the network for this round).

## 2026-11-13 — Shared host basis and the expanded candidate (PR #44)

Lands with [PR #44](https://github.com/YoshKoz/ro-miyoo/pull/44); `main` does not contain it before that merge. Its host-test delivery came via PR #41, which was closed in favour of this candidate.

- Added an asset-independent integration suite that drives the real `main`/SDL/UI/core/render/save path with generated fixtures: `bash tools/hostcheck.sh`, `engine/test_host_loop.c` and `engine/test_host_edges.c`. Only input and time are wrapped; after the synthetic start save no player, map, monster or inventory state is patched.
- Added fail-closed evidence gates with their own negative tests (`tools/check_host_loop.py`, `tools/check_host_edges.py`, `tools/test_host_evidence.py`, `tools/test_host_edges_evidence.py`). They reject a nonzero exit status, `BLOCKED`, a text value where a boolean belongs, a wrong schema or environment label, missing and duplicated checks and a truncated trace, and they keep working under `python -O`.
- Added the `standalone-host` workflow: core suite, full route, negative cases and UI edges. Evidence is uploaded even when the job fails.
- Fixed a false-green in the device shop test: Bash `read` strips a trailing field separator, so the `inv=|` expectation lost its marker and a non-empty inventory matched too. The rows now separate fields with `!`, and three host tests exercise the real reader and matcher.
- Repaired the device runner: SSH, driver, game and helper exit statuses are no longer swallowed, artifacts must be fresh and owned, the lock is only released after the process is proven gone, and a turned camera with no ground submissions can no longer pass. See [the hardening plan](docs/device-harness-hardening.md).
- Recorded the measurement for source commit `2537e74` under [the expanded-harness dossier](playtest-results/2026-11-13-expanded-harness/2537e74/RESULTS.md): 181 core checks, 50 harness tests plus fault matrix, 23+15 validator regressions, 22 continuous-route and 3 cold-reload checks, and 271 UI-edge checks over 48 processes per compiler (GCC 15.2.0, Clang 21.1.8).
- Added [the host basis description](docs/standalone-host.md), [the reconciliation handoff](docs/shared-host-reconciliation.md) and [an index of every pull request](docs/pull-requests.md).
- Result labels stay strict: real converted content is NOT RUN (`build.sh content` exits 77 without assets), the asset-bound `ui` suite is NOT RUN here, and the larger device round has only a dry-run plan. No device, ARM, audio or visual claim follows from this candidate.

## 2026-11-13 — Interactive test observations

- Added the later device session to the [integration report](playtest-results/2026-11-12-integration/3caeda0/RESULTS.md): movement calibration, entering the Tool Dealer and returning to Onion.
- Confirmed build `3caeda0` using the installed binary, launcher and device logs.
- Kept M01–M06 incomplete. Unchecked controls, field combat, shop actions, complete save/reload comparison, audio and repeated launches remain listed individually.

## 2026-11-12 — Integrated game and tests

- Added the Prontera, nearby field and shop-interior slice, with map travel, converted scenery, monsters and items.
- Added the inventory and stats menu, NPC shops, buying and selling, map music and sound effects.
- Protected unreadable saves from being overwritten (`97adf68`).
- Added packaged-content and repeated-travel checks, a device checklist, and rotation of earlier session logs.
- Recorded automated results for candidate `3caeda0`: travel, combat and respawning, shops, stats, saving and repeated map loading passed. The 10-minute device run stayed near 59 fps after startup, using about 19.5 MiB of resident memory. Sound was not checked by listening.

## 2026-11-12 — Faster drawing

- Replaced the engine's GLES2 renderer with software drawing into a 16-bit image. SDL presents that image using the Miyoo's 2D blitter.
- Added drawing tests, software benchmarks, cached text and ground drawing, and timing information in the performance log.
- The earlier GL build measured 9.5 fps in the game, 3.16 fps in its sprite benchmark and 58 MB peak resident memory on the device.
- The software build tested for PR #8 averaged 48.1 fps during play, fell to 34 fps in a combat interval, and used 16.9 MB peak resident memory. See [that report](playtest-results/2026-11-12-pr8/).
- These are separate builds and workloads. The newer integration result above does not replace the older measurements.

## 2026-11-12 — Stability and packaging

- Fixed invalid frees, leaks during failed loads, inventory stacking and truncated save values.
- Added bounds checks and regression tests for sprite and ground-file loading, plus placeholder graphics when assets are missing.
- Improved failed-startup handling, path movement and build-version reporting.
- Added configurable build paths, device benchmarks, dependency packaging, an Onion app zip and regular performance logs.

## 2026-11-11 — Initial engine and tools

- Added the ARM build setup and SDL libraries, then checked the generated ARM executables.
- Added sprite, animation, collision-map and ground converters, followed by real map and sprite loading.
- Added the first engine, GLES2 renderer, headless tests and Onion package.
- Added build instructions, architecture and review notes, dependency references and the GPL v3.0 license.
