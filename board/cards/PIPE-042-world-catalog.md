---
id: PIPE-042
title: The pre-renewal world has a catalogue, and mapcheck names every gap against it
milestone: M5
lane: pipeline
priority: high
status: blocked
owner: claude
gate: automated
depends-on: []
evidence: []
blocked-by: local test data in ~/ro-data (plan phase 1) for the data.grf hash and the per-map conversion run
updated: 2026-11-23
---

## Goal

Plan phase 2: define what "100% of the pre-renewal world" means. `catalog/world.json` lists every map the
pre-renewal map-server loads, with its warps, spawns, shops, NPC scripts and quests, pinned to one rAthena commit
and (once phase 1 lands) the SHA-256 of the local `data.grf`. `tools/mapcheck.py` compares that catalogue with what
`tools/ro_db.py` actually put in the converted maps, so every dropped warp or spawn is named instead of hidden.

## Acceptance criteria

- [x] `host`: `python3 tools/ro_world.py --rathena <rAthena @ 1ca3e77009>` writes `catalog/world.json` with 0 errors:
      578 of the 1265 listed maps have content; 3120 warps, 3911 spawn lines (40470 monsters), 186 shops,
      9264 NPC scripts, 2871 quest NPCs, from the 527 files of the `npc/pre-re/scripts_main.conf` chain
- [x] `host`: the counts match an independent grep of the same 527 files (3911 spawn lines equal; grep finds 3126
      warps, the 6 extra sit in a `/* [Disabled] */` block in `npc/quests/quests_morocc.txt`, which rAthena skips)
- [x] `host`: `python3 tools/test_ro_world.py` passes (chain-only loading, comments and script bodies, empty field and
      trailing comment, unlisted map, unknown mob id, `.rinfo` compare); it runs in `build.sh test` and CI lint
- [x] `host`: `python3 tools/mapcheck.py --slice <the 14 slice maps>` lists 21 catalogue warps that leave the slice
- [ ] `BLOCKED` (phase 1): `python3 tools/ro_world.py --rathena ... --grf ~/ro-data/data.grf` fills `grf_sha256`
- [ ] `BLOCKED` (phase 1): every content map through `tools/ro_assets.sh`; `python3 tools/mapcheck.py --conv data/conv
      --json ...` records per map conversion OK/FAIL, size on SD and the named gaps. RAM at load stays `NOT RUN`
      until the engine can load maps one by one (phase 3)

A FAIL is a catalogue error, a count that an independent read of the same rAthena files contradicts, or a gap that
`mapcheck` does not name.

## Definition of done

- [ ] Every acceptance box is ticked with a result, not an intention
- [ ] The evidence path exists and someone else can re-run it
- [ ] Every result is labelled `host`, `device`, `NOT RUN` or `BLOCKED` with the reason
- [ ] A PR carries the card id and merged, or the card says why it stopped short
- [ ] `BOARD.md` was regenerated, not hand-edited

## Touch points

- `tools/ro_world.py`, `tools/mapcheck.py`, `tools/test_ro_world.py`, `catalog/world.json`
- one line each in `build.sh` (`test`) and `.github/workflows/lint.yml`

## Notes

- The catalogue holds rAthena data only (GPL-3, same as `docs/sources.md`); nothing from `data.grf` but its hash.
- The script set is the loaded chain, not every `.txt` under `npc/`. `ro_db.py` still scans every `.txt`
  (including `npc/re/` and `npc/custom/`); `mapcheck --conv` shows what that costs per map.
- The slice check keeps `prt_fild08 -> izlude`; the converted maps drop it through `RENEWAL_LAYOUT` in `ro_db.py`.
  Only `--conv` sees that drop, which is why the converted run is the real check.
- `region` is a hint for phase 4 (stem of the first city/field/dungeon warp file); 96 content maps have none.
- `tools/region_gate.py` (CNT-041, phase 4) reads this file: `maps` is a dict keyed by map id; the per-map counts are
  `len(warps_out)`, `len(spawns)`, `len(shops)` and `sum(npcs.values())`.
