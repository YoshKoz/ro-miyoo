# G14 Atlas Marathon #214 — lokaal bewijsrapport

- Initial `main`: `b1393c4e1901015c403200bab4e82b6e455d4854`
- Latest `main`: `a3db49b5defe795f21cc97ccc1b6c69e8f0c366d`
- Deterministic audit units: 40
- Verified audit failures: 0
- Device RAM/FPS/hardware: **NOT_RUN**
- Codex and premium calls: **NOT_RUN**
- New direct-to-main commits: 0

## Taken

- ATLAS-02: **VERIFIED_NOT_PUSHED**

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
