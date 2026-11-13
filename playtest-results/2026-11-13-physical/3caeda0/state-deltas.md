# State deltas (device, build 3caeda0, automated driver)

Source: `runs/*-checks.json`, `runs/*-steps.jsonl`. Values are read from the live game process (RoWorld in
`/proc/<pid>/mem`) and from `save.dat` (decoded with the build's own `ro_load`, `runs/savedump.c`).

## Progression reached in the field (run-3, session pid 3852)

| | start | after combat |
|---|---|---|
| level | 1 | 3 |
| EXP / next | 0 / 9 | 9 / 25 |
| status points | 0 | 6 |
| kills | 0 | 11 (8 Bash hits, 22 swings, 0 deaths, min HP 43/44) |
| zeny | 0 | 0 (monsters drop no zeny) |
| inventory | empty | Knife 1202 x1, Apple 512 x1, Jellopy 909 x6, Clover 705 x2, Red Herb 507 x1, Chrysalis 915 x1 |

## STR allocation (START menu > Status, run-4 session pid 3852)

| | before | after |
|---|---|---|
| STR | 10 | 11 |
| status points | 6 | 4 |

Cost 2 points for 10 -> 11 = `1 + (10 + 9) / 10`, the db formula (not the assumed 1 point). Closing the menu changed
no zeny, items or stats.

## SELECT save vs live state (exact)

| run | live at SELECT | file save.dat | result |
|---|---|---|---|
| run-4 | prontera (8352.0, 8406.0), lv 3, EXP 9, STR 11, 4 points, HP 55, SP 14 | identical in every field + inventory | equal |
| run-9 | prontera (5587.0, 8399.0), lv 3, EXP 9, STR 11, 4 points, HP 55, SP 14 | identical in every field + inventory | equal |

## Relaunch compare, before any movement

| run | before SELECT | after relaunch | result |
|---|---|---|---|
| run-4 | feet (174,175), HP 55, SP 14, same inventory | feet (174,175), HP 55, SP 14, same inventory | no diff |
| run-9 | feet (116,175), HP 55, SP 14, same inventory | feet (116,175), HP 55, SP 14, same inventory | no diff |

HP/SP did not regenerate between the two reads (both at maximum), so no regen explanation is needed.

## Not measured (see result.json: BLOCKED/OPEN)

- Buying two Red Potions (50 z each), drinking one while injured, selling one (25 z): never executed on the device.
  The shop did not open in run-4, run-5, run-7, run-8 because the key-driven walker never reached the Tool Dealer
  (wrong door, `runs/*` logs); the shop money flow is covered by host tests A04/A05 only.
- Potion use through the menu with a real HP deficit.
