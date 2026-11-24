# Roadmap

Goal: an offline, pre-renewal Ragnarok Online that plays from Prontera outwards on the Miyoo Mini Plus (about 60 fps, under
48 MB). Each step is tracked as a GitHub issue; this file is the order and the reason.

## Now: grow from 14 maps to the full world

The client-data plan, in five phases:

| Phase | What | Status |
|---|---|---|
| 1 | Convert your own `data.grf` locally (`RO_DATA=... ./build.sh all`) | done |
| 2 | World catalogue (`tools/ro_world.py`, `tools/mapcheck.py`): 578 maps with content, 3,120 warps, 186 shops | done |
| 3 | Measure RAM and map-load time on the Miyoo as maps are added | open |
| 4 | Region gate (`tools/region_gate.py`) and a 20-warp device soak (`tools/devtest.py warps`) | tools done, device run open |
| 5 | Release guard: no client data in a published ZIP | done |

First findings from `mapcheck --conv` on the 14 converted maps: 42 catalogue warps are missing. Warps to maps outside the set are
dropped on purpose; warps that point to the same map (prt_castle 15, izlude 2, prt_church 2) and monster 1261 are converter bugs.

## Next: make the first outing good

1. Make combat and movement read clearly: tap feel, damage numbers, a visible Bash cue.
2. Make character and loot art match the UI: job bodies, ground drops, headgear. Blocked on art source files.
3. Build one complete early-game route: a reason to leave Prontera, fight, loot, sell, upgrade and return, with save/reload.
4. Ship one verified candidate as the first GitHub release (ZIP without client data).

## Later

- Second region (working name IJzerbeek: village, valley, mine); the prototype maps are in `playtest-results/2026-11-23-ijzerbeek-v2/`.
- NPC scripts and quests from the catalogue, beyond shops.
- Full second-job content and class artwork.

Out of scope: multiplayer, trading, guilds, PvP, Renewal, third and fourth jobs.
