# Roadmap

Goal: the complete single-player, pre-renewal Ragnarok Online on the Miyoo Mini Plus (about 60 fps, under 48 MB), growing from
Prontera outwards. Each step is tracked as a GitHub issue; this file is the order and the reason. Progress against the whole game
is drawn in [docs/media/progress.svg](docs/media/progress.svg) by `tools/progress_card.py`.

## Current private-development status

The project is a private development environment; a public release is **not
planned**. W9 and N4 below are retained as roadmap history/backlog context, not
current delivery targets. See [AGENTS.md](AGENTS.md) for policy and
[docs/asset-workflow.md](docs/asset-workflow.md) for asset handling.

The local workspace contains three converted-map candidates (14 maps, 14 maps,
and 25 maps). Their overlapping output hashes differ, so none is currently an
accepted asset set. Map count, reachability or catalogue connectivity is not
proof that a map is installed or playable. W3 coverage is **BLOCKED** until an
asset-set ID is accepted, its manifest is complete, and per-map checks run.

### Asset migration and map coverage

| Stage | Required result | Current status |
|---|---|---|
| Inventory and preserve | Record source/output identities and compare map corrections without overwriting | Local metadata captured; content comparison and G14 inventory **BLOCKED** |
| Select shared baseline | Owner approves one complete asset-set ID; both machines verify the lock and hashes | **BLOCKED** — no candidate accepted |
| Enforce safe conversion | Preflight proves source identity, extractor output, formats, map completeness and no overlap; positive/negative tests pass | **NOT COMPLETE**; coordinate the overlapping P0 work in #216 |
| Expand playable coverage | Validate each accepted map's rendering, monsters, reachability, memory and device evidence | **BLOCKED** until the shared baseline is accepted |

## Whole game (pre-renewal, single player)

"The whole game" is what rAthena's `npc/pre-re` scripts load (`catalog/world.json`), minus content that needs other players:
526 maps, 2,681 warps, 186 shops, 516 monster species, 8,615 NPCs (2,777 with quests), and 39 job classes with 453 skills
(rAthena `db/pre-re/skill_tree.yml`). Nothing from Renewal is ported.

| Step | What | Done when | Status |
|---|---|---|---|
| W1 | Data pipeline: convert your own `data.grf`, world catalogue, release guard | P1, P2 and P5 below | done |
| W2 ([#160](https://github.com/YoshKoz/ro-miyoo/issues/160)) | Full-world device budget: load one map at a time, measure RAM, load time and storage | every map loads on the Miyoo inside the budget below | open |
| W3 ([#161](https://github.com/YoshKoz/ro-miyoo/issues/161)) | All 526 maps convert, load and link by warp | `mapcheck` and `region_gate` pass for the whole catalogue against one accepted asset set | **BLOCKED** — candidate sets differ; verified coverage not established |
| W4 ([#162](https://github.com/YoshKoz/ro-miyoo/issues/162)) | All monsters: 516 species, spawns, boss and MVP behaviour | every catalogue spawn line runs | 57 species |
| W5 ([#163](https://github.com/YoshKoz/ro-miyoo/issues/163)) | NPC scripts run from the catalogue (`tools/ro_npc.py`, `engine/npcvm.c`) | every script NPC on a playable map talks and acts | first slice |
| W6 ([#164](https://github.com/YoshKoz/ro-miyoo/issues/164)) | Quests can be finished, including job-change and access quests | every quest NPC chain completes in a host test | open |
| W7 ([#165](https://github.com/YoshKoz/ro-miyoo/issues/165)) | All 39 classes and their skills: first, second and transcendent jobs, Super Novice, Gunslinger, Ninja, Taekwon, Star Gladiator, Soul Linker | job change and every skill tested | 21 classes, 31 skills |
| W8 ([#166](https://github.com/YoshKoz/ro-miyoo/issues/166)) | Items and systems: equipment, cards, refining, status effects, crafting, pets | the item database loads in full | partly |
| W9 ([#167](https://github.com/YoshKoz/ro-miyoo/issues/167)) | Full-world release (ZIP without client data) | one verified candidate on the device | **Not planned**; retained as historical backlog |

### Device limits

| Limit | Value | Source |
|---|---|---|
| Hardware | SigmaStar SSD202D, Cortex-A7 2 × 1.2 GHz, 128 MB DDR3, 640×480, microSD | retrocatalog.com and 8bitbongo.com spec sheets |
| RAM budget | under 48 MB resident | [docs/perf-budget.md](docs/perf-budget.md) |
| RAM measured | 19.0 MiB peak, 57.5–59.6 fps on `prt_fild08`, 8 camera angles (2026-11-13) | docs/perf-budget.md |
| Free RAM seen | about 27 MB when `/config` was full (2026-11-15 run, blocked) | docs/perf-budget.md |
| Storage | Historical: 25 staged maps = 1,369 MB (decor 1,291 MB, maps 36 MB, BGM 26 MB); about 55 MB per map, so roughly 29 GB for 526 maps. The 14-map set on `main` stages 966 MB | `du` of `assets/` after `./build.sh assets`, 2026-11-26; not tied to the currently accepted asset set |

The whole world cannot sit in RAM, so W2 means streaming: only the current map in memory, and decor kept under its 6 MiB cache.
Decor is 94% of the staged data (eight camera views per billboard), and at ~29 GB the full world needs a large SD card. Shrinking decor is part of W2 and should happen before W3 grows past the first regions.

## Now: first outing, from 25 maps outwards

The client-data plan, in five phases:

| Phase | What | Status |
|---|---|---|
| P1 | Convert your own `data.grf` locally (`RO_DATA=... ./build.sh all`) | done |
| P2 | World catalogue (`tools/ro_world.py`, `tools/mapcheck.py`): 578 maps with content, 3,120 warps, 186 shops | done |
| P3 | Measure RAM and map-load time on the Miyoo as maps are added | open |
| P4 | Region gate (`tools/region_gate.py`) and a 20-warp device soak (`tools/devtest.py warps`) | tools done, device run open |
| P5 | Release guard: no client data in a published ZIP | done |

First findings from `mapcheck --conv` on the 14 converted maps: 42 catalogue warps are missing. Warps to maps outside the set are
dropped on purpose; warps that point to the same map (prt_castle 15, izlude 2, prt_church 2) and monster 1261 are converter bugs.

## Next: make the first outing good

1. N1. Make combat and movement read clearly: tap feel, damage numbers, a visible Bash cue.
2. N2. Make character and loot art match the UI: job bodies, ground drops, headgear. Blocked on art source files.
3. N3. Build one complete early-game route: a reason to leave Prontera, fight, loot, sell, upgrade and return, with save/reload.
4. N4. Ship one verified candidate as the first GitHub release (ZIP without client data). **Not planned**; retained as historical backlog.

## Later

- Then W3-W8 region by region, in the order the warps reach them from Prontera.

Out of scope: everything from Renewal (including third and fourth jobs), and content that needs other players: trading, guilds
and War of Emperium castles, PvP, arenas, battlegrounds, and adoption (Baby classes). The one exception is local two-player
co-op, which is tracked in the close-out section below; the deterministic core and the UDP
transport exist, the in-game host/join path does not.

## Tracker close-out (2026-12-02)

The GitHub issue tracker was cleared on 2026-12-02 by owner instruction. The
work those issues described is not gone: it is tracked here, in the order it has
to happen. Closing an issue meant "tracked in `ROADMAP.md`", never "done". Each
row keeps the status it actually had. Reopen a GitHub issue only when a step
becomes the next thing to build.

| Former issue | Tracked as | Status on 2026-12-02 |
|---|---|---|
| #137 job bodies, ground drops, headgear | N2 | Novice/Swordman/Knight job bodies are drawn from the client (`job<id>_m_body`); per-item ground art and headgear layering are **blocked** on permitted source `.spr`/`.act` pairs with provenance |
| #138 one complete early-game route | N3 | **done**: `engine/test_route.c` drives Prontera -> prt_fild08 (fight, loot) -> prt_in (sell, buy, equip) -> back -> save/reload inside `./build.sh test`; the Culvert Guard quest gives the outing a purpose |
| #139 first GitHub release | N4 | **not planned**: private development, no public distribution |
| #153 two-player co-op over WiFi | `docs/co-op.md` | phases 1-2 built: `players[2]` in `RoWorld`, deterministic lockstep and `ro_world_checksum` held over 10,000 ticks. Phases 3-4: `engine/net.c` (UDP session, handshake, input packets, 16-tick redundancy, desync/timeout detection) built and covered by `engine/test_net.c`; host/join UI, the partner in the renderer and two devices over WiFi are **not built / NOT RUN** |
| #160 W2 full-world device budget | W2 | open: one-map streaming exists and decor PNGs are already 32.3% smaller in RGB565-exact storage; decor cache pressure and a real 48 MB measurement on the device are open |
| #161 W3 all 526 maps convert, load, link | W3 | **BLOCKED** on an accepted asset set; catalogue connectivity is not conversion |
| #162 W4 all monsters, spawns, bosses | W4 | 57 of 516 species |
| #163 W5 NPC scripts from the catalogue | W5 | first slice; the VM and the converter are in place |
| #164 W6 quests can be finished | W6 | open: `test_quests` and `test_job_quests` cover the first chains |
| #165 W7 all 39 classes and their skills | W7 | 21 of 39 classes, 64 of 453 skills playable and tested |
| #166 W8 items and systems | W8 | capacity and systems done: `RO_MAX_ITEM_DEFS` 8192, `RO_MAX_MOB_DEFS` 1024, `engine/test_db_scale.c`; converters, cards, refining, ailments, crafting and pets tested. Loading a real `item_db` end to end is a conversion run |
| #167 W9 full-world release | W9 | **not planned**; historical backlog |
| #215 G14 map QA marathon | [docs/map-qa.md](docs/map-qa.md) | the static checks are in `tools/asset_gate.py`; visual review and every device row are **NOT RUN** |
| #216 P0 asset drift, conversion gate, misleading QA PASS | [docs/map-qa.md](docs/map-qa.md) | **done except the local asset action**: `tools/asset_gate.py` reports `RDE2` as `LEGACY_UNSUPPORTED`, validates `RDE3`/`RDE4` record by record, `build.sh assets` no longer treats "any `.rmap` exists" as "all maps are ready", and the renderer names rejected decor. Regenerating the three `RDE2` files in the G14 directory is a private asset step, not a code change |

`docs/map-qa.md` records why a gate run is neither a visual nor a device verdict,
and keeps the 213 / 526 / 578 denominators apart.
