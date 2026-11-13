# Changelog

Selected changes from git history and the recorded tests. No release has been published. Results apply to the named build, assets and test conditions.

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
