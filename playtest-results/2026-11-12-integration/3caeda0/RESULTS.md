# Integration playtest results

Status: AUTOMATED PARTS RUN, PHYSICAL TEST (M01–M06) NOT RUN YET.

## Candidate and environment

- Full commit SHA / clean or dirty / RO_VERSION: `3caeda085793a0f358043d92884d8e43d336644c`
  (main `48211e9` + PR #20 docs + the fixes and tests below), clean `git archive`, `RO_VERSION=3caeda0`.
- Binary SHA-256 / package SHA-256: `ro_miyoo` `83fbcf6c44eed0805873af5ecffb154dccbf72baa18a90a98a68110c5ae9e039`,
  `ROMiyoo-3caeda0.zip` `60b5713e8dc85de9464de2962f38a71bd2facdcb2dfd0c1ea2c97aea638121fd`. Delivered privately, not uploaded.
- Toolchain and SDL/dependency versions: see `manifest.txt` (arm gcc 8.3.0, SDL2 2.0.20 steward-fu `0631abc8`,
  SDL2_ttf 2.20.2, SDL2_mixer 2.6.3). Host tests: gcc 16.2.1, SDL2 2.32.74 / ttf 2.24.0 / mixer 2.8.2.
- Asset inventory identity / missing or fallback assets: `data/conv` 329 files (tree hash in `manifest.txt`),
  package 338 files hashed locally. Missing (fallback named by `host-content.log`): icon 2226, wav
  `pupa_attack`, `pupa_damage`, `lunatic_damage`, `drops_attack`, `drops_damage`, `drops_die`. All sprites, maps,
  ground, decor, db, NPC sprites and BGM present.
- Miyoo model / Onion / firmware: Miyoo Mini Plus, Onion v4.4.0-beta-20260120-07505ea5, kernel 4.9.84.
- CPU policy / volume / swap: ondemand governor (same as earlier rounds), MemTotal 103360 kB, swap 130880 kB.
- Save case and format version / backup confirmed: existing save (md5 `a07d701e…`) backed up to
  `/mnt/SDCARD/ROMiyoo-save-backup-20261112/` and off-device, md5 verified; previous app at `/mnt/SDCARD/ROMiyoo.prev`.
  Tester starts with no save (fresh). Progressed case: current format v3 (made on the host). Supported formats:
  v3 and v2 load (v2 migrates the player and inventory); v1 and anything else is rejected.
- Tester / date: automated parts by YoshKoz's AI, 2026-11-12. Physical tester: pending.

## Results

| ID | Status | Evidence type, file | Observed result |
|---|---|---|---|
| A01 | PASS | host packaged-content, `host-content.log` | prontera start (real content), db 4 monsters, start cell walkable and outside warps; required assets present, 7 optional ones named. Fallback map path (`playtest.txt`) only when no `.rmap` exists; `content` exits 77 (NOT RUN) without converted data. |
| A02 | PASS | host packaged-content, `host-content.log` | all 16 + 1 + 27 warps: walkable arrival near the target, no re-warp in 3 s standing; walking out of the south gate keeps progression; map identity after reload. |
| A03 | PASS | host packaged-content + fixture, `host-content.log`, `host-test.log` | death in prt_fild08 respawns in prontera at the save point, HP refilled, level/EXP/zeny/inventory kept (no death penalty implemented), no target from the old map. |
| A04 | PASS | host packaged-content + UI, `host-content.log`, `host-ui.log` | Tool Dealer 50/25 z: exact deltas; too little zeny, full inventory and full stack refused with no charge; selling more than owned refused; potion heals. |
| A05 | PASS | host fixture + UI, `host-test.log`, `host-ui.log` | cost and point deltas, refusal without points, cap 99; closing shop/menu consumes nothing. |
| A06 | PASS | host packaged-content + UI + device demo, `device-savecases.txt` | map, position, facing, level/EXP, zeny, stats, status points, item ids/counts, HP/SP, kills and respawn point survive; on device the v3 progressed case reloads identical. |
| A07 | FAIL → fixed | host UI + fixture + device demo | **Defect D1** (below). After the fix: unloadable save kept as `<save>.bad-<time>`; truncated, bit-flipped, v1 and trailing-byte saves rejected without crash (`host-test.log`). |
| A08 | PASS | host UI + content under ASan/UBSan/LSan | 80 warps through `ro_tick` and 80 rendered map changes through the real main loop (ground, decor, BGM reload): no sanitizer report, no leak. Device: 10-minute soak RSS flat. |
| M01–M06 | NOT RUN | | physical tester, checklist `PLAYTEST.md` in the package |
| Final 10-minute soak | PASS (demo only) | device demo, `device-soak-10min.txt` | see below; a lighter load than hand-played combat |

## Session timeline and measurements

| Log file | Phase | Activity | fps / worst frame | RSS / HWM / MemAvailable |
|---|---|---|---|---|
| `device-soak-10min.txt` | 0–600 s | `--demo` on the progressed field save, 140 monsters | 57.8 first 10 s (map load, worst 250 ms), then 59.2–59.7 per 10 s, worst 35 ms | VmRSS 19924 kB every sample, HWM 30680 kB (start-up), MemAvailable 40620–40924 kB |
| `device-savecases.txt` | 6 s / 4 s | progressed load, corrupt-save start | 54.7 / 59.4 avg | HWM ~30.6 MB |
| `device-soak-aborted-town.txt` | 15 s | first soak attempt with `--new`: starts in prontera with 0 monsters, so the demo has nothing to fight; stopped and rerun on the field | — | — |

- Automated commands, exit codes, actual counts and sanitizer status: `exit-codes.txt`. `build.sh test` rc 0,
  167 `ok` lines + soft_gfx; `build.sh content` rc 0, 46/46; `build.sh ui` rc 0, 30/30. ASan+UBSan enabled
  (probe compile succeeds), LSan active (checked with a deliberate leak: exit 1).
- Before/after transaction values: `host-content.log` (1000 → 850 for 3 Red Potion, +50 for selling 2).
- Before-save/after-reload comparison: `device-savecases.txt`, `host-content.log` A06.
- Physical picture/buttons/audio and Onion restoration: NOT RUN. Over ssh audio is off ("Mix_OpenAudio: (sound off)"),
  so audio is a physical check only.
- Profile cost split: soak only, `prof` lines in `device-soak-10min.txt` (draw ≈4.7 ms, copy ≈3.1 ms, present ≈8.8 ms).
  Combat profile comparison needs the physical M03 log.
- Memory trend: RSS flat over 10 minutes and repeated host map cycles leak-free; device map cycling waits for M02/M06.

## Defects

**D1 (data loss, fixed in `97adf68`).** Build: main `48211e9`. Save case: any `save.dat` that does not load
(older version, corrupt, or map missing). Steps: launch via Onion (no `--new`), play, press SELECT. Expected:
the original file survives. Actual: a new game started and its exit save overwrote the only copy. Frequency: always.
Fix: the file is renamed to `<save>.bad-<unix time>` first; if that fails the game refuses to start.
Retest: `host-ui.log` "unloadable save kept" PASS (FAIL 28/29 without the fix); device case 2 in `device-savecases.txt`.

**Observation (not blocking):** launch.sh overwrote `log.txt` on every start, losing the M05 pre-relaunch log or a
crash log. Fixed in `3caeda0`: the previous log moves to `log.<n>.txt`.

## Decision

- ACCEPT / FIX AND RETEST / BLOCKED: **ready for the physical test**. Not accepted until M01–M06 pass.
- Remaining unknowns and untested cases: everything visual, audible and physical-button (M01–M06), multi-monster
  hand-played fps and the combat profile, Onion/MainUI/audio restoration on this build, device RSS over repeated
  map changes, missing optional wavs/icon (silence/placeholder).
- Candidate identity actually covered by this decision: `3caeda0` only.
