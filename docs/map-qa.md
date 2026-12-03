# Map QA: what a gate run does and does not prove

`tools/asset_gate.py` reads a converted map set and classifies it the way the
engine loads it. It is the in-repo check that a staged set is complete and in a
format the engine can read.

## Three claims that must stay separate

| Claim | Produced by | Means |
|---|---|---|
| The runner executed | exit code 0 or 3 | every check ran; nothing crashed |
| The asset set is complete | the word `ASSET_GATE_COMPLETE` | every wanted map has `.rmap` + `.rinfo`, and no decoration file is stale or malformed |
| The map *looks* right | a human or vision review of screenshots | not produced by this tool, and not by any file-format check |

Exit codes are `0` complete, `3` ran but the set is short
(`ASSET_GATE_INCOMPLETE`), `2` could not run at all. "All commands exited 0" is
only the first claim. A previous QA pass that reported PASS because every
command returned rc=0, while one map had a `RDE2` decoration file and 210 maps
were absent, is the mistake this split exists to prevent.

## What it reads

For every wanted map:

- `.rmap` header (`RMAP`, width, height) and `.rinfo` presence. Both are
  required; a map with only one of them is `PARTIAL`, neither is `MISSING`.
- `.rdec`, when present, is parsed with the same rules as
  `engine/assets.c::ro_rdec_parse`: `RDE3`/`RDE4` only, `n_types` 1..1024,
  `n_inst` <= 4096, views of 1, 8 or 16, 14-byte type records, sizes and anchors
  inside bounds, a usable footprint on flat models, known flags only, an exact
  instance block, and instance positions inside the map.

A file is `LEGACY_UNSUPPORTED` when it is `RDE2`: the engine reads neither the
bytes nor the magic, so the map still loads but draws no decorations. That is a
regeneration task, not a parser bug, and it must never be relabelled as
`RDE3`/`RDE4` or accepted by changing the engine.

## Denominators

Do not use one number for "maps":

| Number | What it counts | Source |
|---|---|---|
| 213 | Prontera-reachable single-player maps in the static pre-renewal warp graph | `tools/ro_regions.py`, `catalog/world.json` |
| 526 | eligible single-player maps in the whole-game plan | `ROADMAP.md` |
| 578 | content maps in `catalog/world.json`, including out-of-scope categories | `catalog/world.json` |
| *n* | maps actually installed as `.rmap` + `.rinfo` in the directory being checked | this tool |

A map is installed only in the last sense. Catalogue connectivity is not
conversion, and conversion is not a visual or device verdict.

## NOT RUN unless separately evidenced

- Visual quality review of screenshots (camera yaw, decor placement, z-order).
- Miyoo Mini Plus: RAM under 48 MB, ~60 fps, input latency, 20-warp soak.
- Any map that is not in the checked directory.

The host benchmark numbers in `docs/perf-budget.md` are host numbers.

## Host render matrix (`tools/ro_yaw_matrix.py`)

The asset gate answers "is this set complete and readable". It does not answer
"does the renderer produce frames at every camera step". `tools/ro_yaw_matrix.py`
runs each `(map, yaw)` cell in its own `build/ro_host` process with
`SDL_VIDEODRIVER=dummy`, so no two cells compete for the CPU, and records the
steady-state `draw` split, `cells/frame`, `sprites/frame`, the process peak
`VmHWM` and one 640x480 PPM frame per cell.

| Claim | Status source | Means |
|---|---|---|
| The renderer ran at that camera step | exit code 0, a `prof` window, a `shot ...: ok` line | the process executed and produced counters |
| The frame is mechanically healthy | PPM size, non-black ratio, magenta key leaks, colour count | the buffer is not empty, blank or key-coloured |
| The map looks right | human or vision review | **not** produced by this tool; the report says `NOT_RUN` |
| Device performance | a run on the Miyoo | **not** produced by this tool; host numbers are never Cortex-A7 claims |

Exit codes: `0` every cell passed, `1` at least one cell failed, `77` the run
did not happen (no `build/ro_host`, no `assets/maps`, no `.rmap`, a requested map
outside the set, or `--run-ms` not above `--perf-ms`). A `77` is `NOT RUN`, never
a pass and never a failure of the maps.

Per-map `mapload` timings only exist on a build that emits them; without that
line the report says `map_load_timing: NOT_RUN` instead of printing zeros.

The report repeats the `config/assets.lock.json` status next to the numbers. A
matrix PASS over an unapproved or `BLOCKED` asset set is evidence about that set
only, never a world-acceptance result.

    ./build.sh yaw                # build/ro_host + the staged assets/ directory
    ./build.sh yaw /path/to/conv  # an explicit converted set

## Monster audit (`build.sh monsters`, `tools/ro_monster_audit.py`)

The asset gate proves a set is complete and readable. It says nothing about whether the species in
that set are usable. The monster audit has two halves that answer different questions:

| Half | Command | Answers |
|---|---|---|
| engine census | `./build.sh monsters ASSETS` | does every species in `db/` satisfy the rules the engine applies when it loads that db, and does every spawn a map creates land on a known species and a walkable cell |
| source cross-check | `tools/ro_monster_audit.py` | do the converted records, spawn rows and sprites agree with a pinned pre-renewal rAthena tree, the world catalogue and the staged art |

The engine census prints machine-readable `AUDIT_MOBS` / `AUDIT_MAP` / `AUDIT_SPAWN` /
`AUDIT_SUMMARY` lines so two runs can be compared without reading prose. The Python half needs
PyYAML, Pillow and a rAthena checkout; without them it reports the inputs as incomplete rather than
passing.

Exit codes: engine census `0` every check passed, `1` a finding, `77` not run (no readable `db/`, no
`.rmap`). Python cross-check `0` no findings, `1` a finding, `2` the inputs were incomplete or
unreadable - nothing was proven either way. The JSON report path must not exist yet: a report is
evidence, not a file to overwrite.

Denominators stay explicit in the summary: maps checked, spawn rows, spawn instances, species, item
records, sprite directions. A run over a slice is a run over that slice.

A blocked spawn area is reported with the official coordinates, the walkability of that area, and
the conversion provenance, so a source error and a runtime behaviour are not confused. `NOT_RUN`
stays `NOT_RUN`: hit/death animations, per-species live combat and real drop rolls are **not**
assessed by either half.
