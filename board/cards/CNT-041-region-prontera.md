---
id: CNT-041
title: Region 1 - Prontera, its fields and Izlude pass the region gate
milestone: M5
lane: content
priority: high
status: blocked
owner: unclaimed
gate: automated
depends-on: []
evidence: []
blocked-by: local test data in ~/ro-data (plan phase 1), catalog/world.json (phase 2), all rAthena warps kept by the engine (phase 3)
updated: 2026-11-23
---

## Goal

The first region of the phase-4 rollout. A player can walk every map of the 14-map Prontera/Izlude slice from the
start and back, and every count matches the catalog, with each gap named. Later regions follow the same gate in
this order: Payon, Geffen, Morroc, Alberta, Al De Baran, the rest. Each region gets its own card and PR.

## Acceptance criteria

- [ ] `host`: `python3 tools/region_gate.py --start prontera prontera prt_fild01 prt_fild02 prt_fild03 prt_fild04
      prt_fild05 prt_fild06 prt_fild07 prt_fild08 prt_in izlude izlude_in prt_church prt_castle` exits 0:
      files, warps, reach, return and catalog all PASS; the report lists every out-of-region warp under `gaps`
- [ ] `host`: save, reload and dump give the same state (`tools/ro_save_dump.py`)
- [ ] `device`: `tools/devtest.py warps` PASS: 20 warps in a row, no crash, active fps >= 30, VmHWM < 48 MiB
- [ ] Evidence in `playtest-results/` with the gate report JSON and the devtest run

A FAIL is any gate check that fails, a map left out of the command, or a device case that is not PASS.

## Definition of done

- [ ] Every acceptance box is ticked with a result, not an intention
- [ ] The evidence path exists and someone else can re-run it
- [ ] Every result is labelled `host`, `device`, `NOT RUN` or `BLOCKED` with the reason
- [ ] A PR carries the card id and merged, or the card says why it stopped short
- [ ] `BOARD.md` was regenerated, not hand-edited

## Touch points

- `tools/region_gate.py`, `tools/devtest.py` (`warps` phase), `tools/device_evidence.py`
- `playtest-results/` for the region evidence

## Notes

- Never commit or upload `data/`, `*.grf` or converted assets. The gate reads them from the local tree only.
- 2026-11-23 `host`, 3 locally converted maps (prontera, prt_fild08, prt_in): files, warps, reach and return PASS;
  catalog NOT RUN because `catalog/world.json` does not exist yet. Exit 77.
- `devtest.py warps` is written and unit-tested on the host. It has not run on the Miyoo yet: one device executor at a
  time, and the phase-3 engine work is still landing.
