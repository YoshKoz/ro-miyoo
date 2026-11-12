# Changelog

Reconstructed from `git log` and `docs/progress.md`. All 12 commits are dated 2026-11-11 (the project is new; no releases or version numbers exist). No claim here goes beyond what those two sources say.

## 2026-11-12 (fork jaaperror/ro-miyoo, branch fix/core-stability)
- Fix: `ro_load` freeing an uninitialised pointer; map/save failure-path leaks.
- Fix: potion stacking (item id was incremented); inventory now type + count.
- Fix: save truncated gold/hp/sp to 16 bit; save format v2 (little-endian, validated, atomic). v1 saves start a new game.
- Fix: out-of-bounds reads in `.rspr`/`.rgnd` loaders; parsers moved to `engine/assets.c`.
- Fix: ASCII map row width cap; shader/font/init error handling; diagonal chase zig-zag.
- Add: `engine/test_regress.c` (41 checks incl. fuzzing), placeholder-sprite fallback, asset-free playtest map, on-screen fps/RSS and 10 s perf log.
- Build: configurable toolchain paths, in-tree SDL2 configure fix, `bench` target, packaging of all needed libs, `ROMiyoo-playtest.zip` with ROBench app and `PLAYTEST.md`.

## Unreleased
- Add review hand-off docs: `ARCHITECTURE.md`, `BUILD.md`, `AI_REVIEW.md`, `CHANGELOG.md`, `THIRD_PARTY.md`.
- Add `bench/` sources (M1 on-device benchmark: meminfo, GLES sprite throughput); ignore the built `bench/robench` ELF.
- Extend `.gitignore` (benchmark binary, saves/logs, zips, caches, key material).
- `docs/progress.md`: record M1 deferred (benchmark built, never run on device), M2 blocked on assets, M3 started.
- README: note that code is GLES2 and formulas are placeholders.

## Commit history (oldest first)
- `f6b01c0` M0: cross toolchain + static SDL2 family; ARM hard-float gate ELF passes
- `fa9a714` Add GPLv3 LICENSE
- `6302037` Record M0 commit hashes in progress log
- `2391f1a` Add SPR/ACT and GAT converter for engine assets
- `fe41104`, `c7fcd70`, `1d70dd3` Converter type-annotation fixes
- `28ad0d2` M3: engine core, GLES2 renderer, headless test
- `de4305f` Converter: ground mesh, binary sprite metadata, 2048 atlas cap
- `c51874d` Render real RO ground and sprites, load `.rmap` maps
- `a7afebf` Onion OS app package with SwiftShader GL libs
- `5d85290` Document game build, install and controls
