# G14 Atlas Marathon #214 — lokaal bewijsrapport

- Initial `main`: `5a0533c3895a7ae559f0d8c04ab450b799002788`
- Latest `main`: `148f814ff8fc89b089943585bac9ba74d175b09b`
- Deterministic audit units: 40
- Verified audit failures: 0
- Device RAM/FPS/hardware: **NOT_RUN**
- Codex and premium calls: **NOT_RUN**
- New direct-to-main commits: 1

## Taken

- ATLAS-01: **BLOCKED**
- ATLAS-02: **BLOCKED_REVIEWER_UNRELIABLE**
- ATLAS-03: **PUSHED_MAIN** — `148f814ff8fc89b089943585bac9ba74d175b09b`
- ATLAS-04: **BLOCKED**

## Aanvullende tests

- T01_ro_regions_verify: PASS
- T02_world_graph_full: PASS
- T03_ro_world_unit: PASS
- T04_mapcheck_unit: PASS
- T05_inventory_unit: PASS
- T06_region_io_unit: PASS
- T07_region_gate_unit: PASS
- T08_world_graph_unit: PASS
- T09_matrix_unit: PASS
- CLANG_FULL_SUITE: PASS
- ARM_QEMU_OFFLINE: NOT_RUN

## Bewijsbestanden

- `state.json`, `trusted-audit.json`, `postrun-audit.json`
- `ATLAS-*/red.log`, `targeted-*.log`, `host-*.log`
- `ATLAS-*/inkling-negative-control.log`, `inkling-review-*.log`
- `ATLAS-*/main-push.log` (alleen bij werkelijk gepushte commits)

De lokale rapporten bevatten geen originele client-assets; geen deviceclaim zonder echte hardware.
