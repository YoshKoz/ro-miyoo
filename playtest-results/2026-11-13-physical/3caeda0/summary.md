# Physical closeout, build 3caeda0: summary

Status: **NOT a physical PASS.** No human pressed a button or listened. All six checks are OPEN or BLOCKED. The
dossier shows what an automated driver measured on the same binary (installed `ro_miyoo` sha256 `83fbcf6c...e039`,
all device starts log `ro-miyoo 3caeda0`).

## Measured on the device (driver: key events via /dev/input/event0, state from process memory)

- Combat window (923 s, prt_fild08, 140 monsters spawned, 11 kills, 8 Bash, 22 swings, 4 pickups, level 1 -> 3, no
  death): 94 ten-second intervals, **fps 57.5-59.7**, worst frame **37 ms**, VmRSS max 24.6 MB, VmHWM 30.8 MB
  (limit 48 MiB), MemAvailable min 41.3 MB. No interval below 30 fps.
- Whole-session log (`logs/log.15.txt`, 3301 s): worst frames of 118-250 ms only at map loads (t=10, 20, 160, 2881,
  3261, 3301 s); VmHWM peaks at 38.4 MB at a map change. Both well under 48 MiB.
- SELECT save equals the live state exactly, twice; relaunch restores it with no diff before movement.
- STR allocation costs 2 points at STR 10 (db formula), not 1.

## Errors and open points

| # | what | evidence | verdict |
|---|---|---|---|
| 1 | Tool Dealer trip failed: the driver entered the wrong doors (arrival (165,65), (59,128), (170,63) instead of (131,128)) in 5 attempts | runs/run-4..8 logs | driver route bug, not a game defect; shop, potion drink/sell NOT run on device |
| 2 | Sound unverifiable: `/appconfigs/system.json` vol=0, mi_ao bMute=1 (-60 dB) | runs/*-ao-*.txt | needs a human with the volume up |
| 3 | `Mix_LoadWAV_RW with NULL src` x2 in the log | logs/log.15.txt | the known missing optional wavs (earlier report), silence for those sounds |
| 4 | Injected keys: a lost release left a direction held (up+down cancelled), cleared by tapping every direction | driver notes | test harness artefact, never seen with real buttons |

## Owner statement on sound

YoshKoz (owner) states, 2026-11-13, that he physically tested the game's sound on the device himself. He gave no
details (which sounds, which volume) and no recording; it is recorded here on his word and was not measured by the AI.
The vol=0 / bMute=1 readings above belong to the automated run only.

## What a human tester must still do (P01-P06)

Press every physical button and judge colours/orientation/HUD; walk the town -> field -> town -> Tool Dealer -> town
route by eye; fight several monsters in dense trees with A held, Bash and drops, judging stutter and hearing hit/Bash/
death sounds (raise the Onion volume first); buy two Red Potions, drink one while hurt, sell one; hear Onion come back
after SELECT and after the relaunch.

## Dossier check

`python3 tools/check_physical_evidence.py playtest-results/2026-11-13-physical/3caeda0/result.json` exits 1
(all six checks report not executed and missing physical confirmation). That is the correct outcome and is not hidden.
