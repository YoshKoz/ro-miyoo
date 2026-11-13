# Review guide

## Current assignment

The open work lives on [the task board](BOARD.md); `board/cards/` is the source
of truth. `python3 tools/board.py next` names a startable card and
`python3 tools/board.py claim <ID> --owner <name>` takes it. The shop, camera
and map-object assignment is QA-001 to QA-003. The physical checks only the
owner can record are DEV-004 to DEV-006. [board/README.md](board/README.md)
describes the protocol.

These constraints outlive any single card:

- Separate automated evidence from physical confirmation; do not block shop
transactions on a physical-button checklist.
- Execute `docs/execute-shop-yaw-results.md`, which folds in round A of
  `docs/automated-shop-map-next.md`, and return one results/fix PR using
  `docs/automated-shops-results.md`. That PR is execution work, not a
  documentation review.
- PR #24 supplied the plan; merging it is not evidence that its tests ran.
- YoshKoz's physical sound confirmation is recorded at PR #22,
  issuecomment-6849107692; do not request the same listening test again.
- No broad feature expansion before these results, and no silent asset
  omissions.

## Evidence gates

- **Automated gate, per change:** `./build.sh test`, `./build.sh content` and
  `./build.sh ui`. A failing check blocks the change. Exit code 77 from
  `content` means the check was not run, not that it passed.
- **Physical gate, per release candidate:** record the M01–M06 observations in
  [the playtest checklist](packaging/PLAYTEST.md) and the P01–P06 dossier
  described in [physical-closeout.md](docs/physical-closeout.md), then check it
  with `tools/check_physical_evidence.py`. This gates a release or hand-off,
  not ordinary content merges.

The validator checks structure only: exit 0 means the dossier is complete, not
that the game passed. A documented FAIL stays a defect.

Review the current code and the evidence for the build being discussed. This is an offline, single-player C99 game for the Miyoo Mini Plus, not a complete Ragnarok Online client.

Start with [README.md](README.md), [ARCHITECTURE.md](ARCHITECTURE.md) and [BUILD.md](BUILD.md). The detailed source references are in [docs/sources.md](docs/sources.md).

## Current evidence

The latest integration candidate recorded here is **`3caeda0`**. Its [results](playtest-results/2026-11-12-integration/3caeda0/RESULTS.md) cover automated checks of real converted content, map travel, combat and respawning, shops, stat allocation, saves and repeated loading. The report also records a 10-minute device run near 59 fps after startup, with about 19.5 MiB resident memory.

Those measurements come from an automated run. They do not confirm physical control feel, audible sound, visual quality or the entire quit/reload sequence.

A later interactive session on `3caeda0` reached the Tool Dealer and observed a return to Onion. The installed binary, launcher and device logs confirm the build; see `device-build-check.txt` alongside the results. **M01–M06 are still incomplete.** Do not turn partial observations into passes. YoshKoz needs to fill in each observed result; untested parts stay open.

Earlier notes about a GLES renderer, placeholder-only combat, absent menus or no device run describe older revisions. The current engine uses software rendering and includes combat, shops, stats, audio and saving. Job progression and broader content remain unfinished.

## Useful review areas

- **Game rules:** compare implemented formulas with the pinned rAthena references. Check limits, overflow, item and money handling, death, leveling and transitions between menus and combat.
- **Map changes:** check exit rectangles, arrival positions, collision and resource cleanup. Repeated automated travel does not establish that every hand-played route is comfortable.
- **Save safety:** check short reads, invalid values, interrupted writes and preservation of unreadable saves. A corrupt-save overwrite found during testing was fixed in `97adf68`; report regressions against the current code.
- **Input and menus:** check held buttons, releases, repeat behavior, pause state and actions while moving or changing maps. The later session reported sticky input during external injection; it does not yet identify an engine defect.
- **Drawing and sound:** look for allocations that grow across map changes, clipping errors, missing resources and audio ownership problems. Device sound still needs a listening test.
- **Build and packaging:** check external dependencies, bundled libraries, asset paths, launcher cleanup and what a fresh checkout can actually reproduce.

The device targets are smooth play around 30 fps or better and engine resident memory below 48 MB. Existing runs are evidence for their particular scenes and inputs, not a guarantee for all content.

## Checks to run

```sh
./build.sh test
./build.sh host
./build.sh ui
./build.sh content
```

The first command needs GCC and the C math library. The others need SDL development packages; the content checks also need converted and staged game data. A content test that exits with status 77 was **not run**, not passed. Sanitizers are used by the test builds when supported; check the output to see whether they were enabled.

For device work, follow [the integration procedure](docs/integration-playtest.md) and [the physical checklist](packaging/PLAYTEST.md). Identify the commit and package before collecting results. Keep raw logs, build-specific results and manual observations distinguishable.

## Reporting findings

Give each finding a concrete trigger, expected and actual behavior, severity, and a file and line reference. Include a reproducer or test when practical. Separate confirmed defects from things that need inspection, and state which checks you could not run.

Preserve the project's scope: one process, no server or database on the device, C99, software rendering and assets loaded from the SD card. Do not add Gravity assets or change the license. [THIRD_PARTY.md](THIRD_PARTY.md) records the dependency and asset boundaries.
