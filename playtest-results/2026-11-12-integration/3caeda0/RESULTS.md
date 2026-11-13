# Integration playtest results

Status: AUTOMATED PARTS RUN; LATER INTERACTIVE DEVICE SESSION PARTIALLY RECORDED. M01–M06 NOT COMPLETE.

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
- Tester / date: automated parts by YoshKoz's AI, 2026-11-12. Later interactive session: user-supplied
  AI session transcript, incorporated on 2026-11-13; build confirmed on device 2026-11-13 (`device-build-check.txt`): every device start since log rotation
  (2026-11-12 21:45–21:55 UTC) logs `ro-miyoo 3caeda0`, and the installed binary and `launch.sh` match the candidate hashes.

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
| M01 | INCOMPLETE | later session transcript, below | directional movement calibrated; full physical-button and visual checks remain open |
| M02 | INCOMPLETE | later session transcript, below | Tool Dealer interior reached and NPC visible; complete travel cycle and music checks remain open |
| M03 | OPEN | later session transcript, below | route toward the field started; no field arrival or combat observations recorded |
| M04 | OPEN | later session transcript, below | shop reached, but no purchase, sale, potion use or stat allocation recorded |
| M05 | INCOMPLETE | later session transcript, below | SELECT restored MainUI and audioserver; reload reported working; full state comparison and audible restoration remain open |
| M06 | OPEN | later session transcript, below | no completed repeat walk/fight/menu/SELECT cycle recorded |
| Final 10-minute soak | PASS (demo only) | device demo, `device-soak-10min.txt` | see below; a lighter load than hand-played combat |

### Physical checklist ownership and open checks

The later physical session ran build `3caeda0` (`device-build-check.txt`). YoshKoz must complete the
M01–M06 observations for that build, identifying which checks were actually performed. The transcript
observations above do not establish a full-case PASS. Each unobserved check below stays open independently.

| ID | Checks still open for YoshKoz |
|---|---|
| M01 | Confirm physical input in all four directions and every button; real player/monster rendering, colors/orientation, readable HUD and correct button mapping. Injected movement alone does not complete these checks. |
| M02 | Complete town → field → town → Tool Dealer → town; check each entrance/exit, sticking and warp bounce, music changes, tree/building visibility and player occlusion. Record the observed wrong-door route and corner snags separately from untested checks. |
| M03 | Confirm field arrival; fight multiple monsters among dense trees, hold A, use Bash (X) repeatedly and collect drops; observe smoothness/stutters and hit/damage/Bash/death audio, recording stutter timestamps. |
| M04 | Record initial zeny/potions; buy two at 50 each, take damage and drink one through the menu, sell one at 25, allocate one STR point; verify exact zeny/item/HP/STR/point changes, pause menus and absence of accidental transactions. |
| M05 | Compare map, position, level/EXP, zeny, potions and STR before SELECT and after relaunch; resolve the unexpected position; physically confirm Onion sound restoration. Process restoration and a successful load message are already reported. |
| M06 | After relaunch, repeat a short walk, fight, menu interaction and SELECT; verify behavior remains correct and Onion returns with audible sound. |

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
- Physical picture/buttons/audio checklist remains incomplete. The later transcript reports Onion process restoration
  and a screenshot inspection (below). Over ssh audio is off ("Mix_OpenAudio: (sound off)"), so audible output still needs a physical check.
- Profile cost split: soak only, `prof` lines in `device-soak-10min.txt` (draw ≈4.7 ms, copy ≈3.1 ms, present ≈8.8 ms).
  Combat profile comparison needs the physical M03 log.
- Memory trend: RSS flat over 10 minutes and repeated host map cycles leak-free; device map cycling waits for M02/M06.

### Later interactive device session (transcript evidence)

Source: the user-pasted session transcript, added here on 2026-11-13. The observations below are reported
by that session; its raw command outputs, screenshot and updated helper script were not supplied with the
excerpt or added to this evidence directory. Build identity was checked afterwards over ssh
(`device-build-check.txt`): installed `ro_miyoo` SHA-256 `83fbcf6c…e039` and `launch.sh` match `3caeda0`, and all
12 device starts between 2026-11-12 21:45 and 21:55 UTC log `ro-miyoo 3caeda0`.

- **Onion restoration and reload:** after SELECT, MainUI and audioserver were reported running again
  (the session called the M05 restoration OK). Reload logged `loaded save save.dat`. The initial position
  was `prontera 83,134`, unexpectedly far from the anticipated position; no complete before/after save-state
  comparison was recorded. A low MainUI PID (559) prompted a reboot check: uptime was about 10 hours,
  supporting PID wrap rather than a reboot. Running audioserver alone does not establish audible output.
- **Movement calibration:** an initial 1-second downward hold moved only two cells while against a wall.
  A subsequent unobstructed calibration confirmed approximately 200 ms per cell (800 ms for four cells).
  Open-loop cell routes snagged on corners, attributed in the session to a 24×24 hitbox; shorter moves
  with position checks were used. Direction carry-over was also observed (a 300 ms left hold moved ten
  cells). The session reported adding a pause and extra release after each hold in `drive.sh`; that helper
  change is not verified or included by this report update.
- **Warp routing and Tool Dealer:** the initial BFS route ignored warp areas and crossed the door near
  `prontera 107,176`, arriving in the wrong interior at `prt_in 251,71`. The reported exit was
  `prt_in 240,58` → `prontera 107,173`. Routing was adjusted around the door's warp area
  (`105–109,174–178`), moving three cells right before moving down. After overshooting the Tool Dealer
  entrance to x=136, one cell left entered the shop at `prt_in 130,128`. Decor reloaded; the session's
  screenshot inspection reported the Tool Dealer visible and `Entered prt_in.` on screen.
- **Log rotation:** `log.1.txt` through `log.3.txt` were reported present and working.
- **Stopping point:** routing from the shop toward the south gate/field for M03 began, then the session
  hit its usage limit. The excerpt contains no confirmed field arrival, combat result, shop transaction,
  completed travel cycle, or subsequent soak measurement.

## Defects

**D1 (data loss, fixed in `97adf68`).** Build: main `48211e9`. Save case: any `save.dat` that does not load
(older version, corrupt, or map missing). Steps: launch via Onion (no `--new`), play, press SELECT. Expected:
the original file survives. Actual: a new game started and its exit save overwrote the only copy. Frequency: always.
Fix: the file is renamed to `<save>.bad-<unix time>` first; if that fails the game refuses to start.
Retest: `host-ui.log` "unloadable save kept" PASS (FAIL 28/29 without the fix); device case 2 in `device-savecases.txt`.

**Observation (not blocking):** launch.sh overwrote `log.txt` on every start, losing the M05 pre-relaunch log or a
crash log. Fixed in `3caeda0`: the previous log moves to `log.<n>.txt`.

## Decision

- ACCEPT / FIX AND RETEST / BLOCKED: **physical checklist incomplete**. The later session supplies partial
  interactive observations, including reaching the Tool Dealer and restoring Onion processes. Not accepted until M01–M06 pass.
- Remaining unknowns and untested cases: complete visual, audible and physical-button checks (M01–M06), multi-monster
  hand-played fps and the combat profile, full save-state comparison and audible Onion restoration on the identified
  candidate, device RSS over repeated map changes, missing optional wavs/icon (silence/placeholder). Movement injection
  carry-over and corner handling need retesting with the session's helper adjustments.
- Candidate identity actually covered by this decision: `3caeda0` only.
