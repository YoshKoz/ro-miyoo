# Roadmap

Goal: the whole single-player, pre-renewal Ragnarok Online on the Miyoo Mini Plus.

This page answers three questions: what is done, what still has to be built, and who built what.
Last generated coverage snapshot (2026-12-04): **25 of 526 maps playable · 39 of 39 job classes · 64 of 369 active skills.** These figures have **not** been recalculated after the 2026-12-05 direct ports; do not treat them as current measured coverage.

Every step under "Still to build" has a GitHub issue. The last column of each table links to it, and the
column before it names who is assigned.
The numbers come from the [progress card](docs/progress-card.md). The card with every detail is
[docs/media/progress-detail.svg](docs/media/progress-detail.svg).

## One canonical status and task registry

**This file (ROADMAP.md) is the human/agent entry point for current project scope.** Do not maintain a second independent progress ledger in PR descriptions, archived roadmaps, AI handoffs or conversation threads.

1. **What code exists:** the files and commit history on `main`, not the PR state. A PR can be **closed without merge** because its reviewed changes were cherry-picked or implemented directly on `main`.
2. **What remains to do:** the acceptance checkboxes in the **open GitHub issues**, linked below. A ported slice does not automatically close an issue.
3. **What has been measured:** the generated progress card and `catalog/progress-model.json`, with their source commit/date. Older counts remain historical until regeneration. **NOT RUN** and **BLOCKED** are never PASS.
4. **How work is contributed:** issue-linked PRs **or** owner-authorized direct commits; both must record actual commit SHA, tests and remaining acceptance criteria on the issue.
5. **Communication and historical evidence:** [GitHub workflow](docs/github-workflow.md), [history index](docs/github-history-index.md), archived documents and closed PRs are references, **not additional task lists**. Unsupported/orphan historical work does not become an active issue by default.

Safety and integration authority remain governed by [AGENTS.md](AGENTS.md). Gameplay, asset and physical-device acceptance cannot be inferred from documentation alone.

### G14 integration reconciliation — verified 2026-12-05

Yoshi's closure comments on PRs #271–#284 explicitly record direct integration to `main`; the corresponding commits were independently checked as ancestors of current `main`. Their GitHub PR status is **closed, not merged**, but this **does not mean the code is missing**. PR #270 was normally merged.

| Work issue | Verified code delivery on `main` | Still required before issue completion |
| --- | --- | --- |
| [#254](https://github.com/YoshKoz/ro-miyoo/issues/254) NPC positions/talk | [#274 → 9af195a](https://github.com/YoshKoz/ro-miyoo/commit/9af195a), [#275 → 76c9e0c](https://github.com/YoshKoz/ro-miyoo/commit/76c9e0c), review fixes `f947c07` | Accepted matching-map assets, layout fingerprints and remaining NPC acceptance tests |
| [#255](https://github.com/YoshKoz/ro-miyoo/issues/255) audio | [#271 → c2d52b9](https://github.com/YoshKoz/ro-miyoo/commit/c2d52b9), [#273 → 918e5a8](https://github.com/YoshKoz/ro-miyoo/commit/918e5a8), [#279 → 131a2d9](https://github.com/YoshKoz/ro-miyoo/commit/131a2d9) | Verify full map/BGM/SFX coverage with permitted local assets |
| [#256](https://github.com/YoshKoz/ro-miyoo/issues/256) monsters | [#278 → cbd9189](https://github.com/YoshKoz/ro-miyoo/commit/cbd9189), [#280 → 5f8d98f](https://github.com/YoshKoz/ro-miyoo/commit/5f8d98f), [#283 → d90f356](https://github.com/YoshKoz/ro-miyoo/commit/d90f356), fixes `f947c07` | Validate monster mode/AI and complete runtime species/spawn coverage |
| [#257](https://github.com/YoshKoz/ro-miyoo/issues/257) active skills | [#277 → a751eec](https://github.com/YoshKoz/ro-miyoo/commit/a751eec) | 20-skill target, skill points, prerequisites, UI and save dependency |
| [#258](https://github.com/YoshKoz/ro-miyoo/issues/258) passive mechanics | [#281 → d36abf6](https://github.com/YoshKoz/ro-miyoo/commit/d36abf6), [#282 → 481ea35](https://github.com/YoshKoz/ro-miyoo/commit/481ea35) | Remaining passive/mastery and racial effects |
| [#259](https://github.com/YoshKoz/ro-miyoo/issues/259) cards/items | [#284 → f947c07](https://github.com/YoshKoz/ro-miyoo/commit/f947c07) | Complete card coverage, multi-card compounding and save support |
| [#260](https://github.com/YoshKoz/ro-miyoo/issues/260) quest UI | [#272 → 9737e88](https://github.com/YoshKoz/ro-miyoo/commit/9737e88) | Remaining issue acceptance and real-content verification |
| [#261](https://github.com/YoshKoz/ro-miyoo/issues/261) character/loot art | [#276 → 9536fcb](https://github.com/YoshKoz/ro-miyoo/commit/9536fcb) | Job bodies/headgear/weapon overlays and approved art sources |
| [#262](https://github.com/YoshKoz/ro-miyoo/issues/262) decor/memory | [#270 → be5b78e](https://github.com/YoshKoz/ro-miyoo/commit/be5b78e) | Packed decor, on-device memory/load measurements |
| [#263](https://github.com/YoshKoz/ro-miyoo/issues/263) save chunks | No verified B19-specific port | Save-v11 contract, SKILLS/CARDS/PETS chunk integration and migration tests |

These links establish **code presence**, not that every required host/asset/device acceptance gate has passed. Yoshi reported `bash build.sh test` PASS for the direct port commits; that is not proof of device playtesting.

## Done

Built and merged to `main`. A host test covers each row where one exists. The last run of the full game on the Miyoo is from
2026-11-13 and is older than the 25-map set.

"Who wrote the code" comes from `git blame` on `main`: every line counts for the account that authored it. A commit by the
Codex agent counts for the account whose pull request delivered it.

| What is done | Who wrote the code | Where to look |
|---|---|---|
| World loading, warps, movement, input, pathfinding, shops and saves | Yoshi | `engine/core.c` (`ro_world_*`, `ro_path_*`, `ro_save*`), `engine/main.c` |
| Game rules: job classes, character stats, 64 active skills | Jaap | `engine/ro_jobs.c` (100% Jaap), `engine/core.c` (`ro_job_*`, `ro_cast_*`, `ro_skill_*`) |
| Items: equipment, cards, refining, crafting, pets, Kafra storage, inventory | Jaap | `engine/core.c` (`ro_item_*`, `ro_refine_*`, `ro_craft_*`, `ro_pet_*`, `ro_kafra*`, `ro_storage*`) |
| Monsters: base behaviour | Yoshi | `engine/core.c` (`ro_monster_*`) |
| Monsters: modes, boss and MVP behaviour | Jaap | `engine/core.c` (`ro_mon_*`, `ro_boss_*`) |
| NPC service commands: Kafra, Inn, Refiner, job change, hunting quests | Jaap | `engine/core.c` (`ro_npc_*`) |
| NPC script interpreter and dialogue window | Yoshi | `engine/npcvm.c` (79% Yoshi), `tools/ro_npc.py` (99% Yoshi) |
| Software renderer, camera, warp effect | Yoshi | `engine/render.c` (84% Yoshi), `engine/soft_gfx.c` |
| Building and ground decor tool | Jaap | `tools/ro_decor.py` (61% Jaap) |
| Interface: character creation, START menu, HUD, shop window | Yoshi | `engine/ui.c` (84% Yoshi) |
| Sound | Yoshi | `engine/audio.c` |
| Two-player co-op, part 1: lockstep core and network transport | Yoshi | `engine/net.c`, `engine/test_net.c` |
| Content pipeline: local `data.grf` conversion, world catalogue, asset gate, release guard | Yoshi | `tools/ro_convert.py`, `tools/ro_world.py`, `tools/asset_gate.py`, `tools/region_gate.py` |
| Monster scanner, map regions, route and quest fixtures | Jaap | `tools/ro_mob_scan.py`, `tools/ro_regions.py`, `tools/gen_route_fixture.py` |
| Engine tests | Yoshi and Jaap | `engine/test_*.c`: Jaap 54%, Yoshi 46% |
| Continuous integration on GitHub | Yoshi | `.github/workflows/` (`standalone-host.yml` mostly Jaap) |

## Still to build

### G14 lanes — integrated slices with remaining acceptance

Most listed G14 lanes have now received one or more reviewed commits on `main` (see reconciliation above). The following table tracks **remaining acceptance**, not whether the original PR button was used. Older source snapshots are in the [archived roadmap](docs/archive/roadmap-2026-12-04.md) and the closed handoff #234. Lanes B01–B09, B12–B14 were previously ported.

| Lane | What it adds | State | Assigned to | Issue |
|---|---|---|---|---|
| B10, B11 | NPC positions on matching map layouts; talking distance from 2 to 3 tiles | Ported slices; real-map checks pending | Jaap | [#254](https://github.com/YoshKoz/ro-miyoo/issues/254) |
| B22 | Music coverage per map, conversion per region, sound effects | Ported slices; asset coverage pending | Jaap | [#255](https://github.com/YoshKoz/ro-miyoo/issues/255) |
| B15 | More monster modes and AI; monster database for all maps | Ported slices; coverage pending | Jaap | [#256](https://github.com/YoshKoz/ro-miyoo/issues/256) |
| B16 | 20 extra active skills (64 to 84), skill points and skill tree | One skill ported; rest pending | Jaap | [#257](https://github.com/YoshKoz/ro-miyoo/issues/257) |
| B17 | Passive skills, masteries, racial modifiers, shop prices | Two mechanics ported; rest pending | Jaap | [#258](https://github.com/YoshKoz/ro-miyoo/issues/258) |
| B18 | Cards from 20 to 80, full equipment and card database, several cards on one item | RIT2 ported; other work pending | Jaap | [#259](https://github.com/YoshKoz/ro-miyoo/issues/259) |
| B21 | Quest tab, timers for active effects, warp compass | UI slice ported; acceptance pending | Jaap | [#260](https://github.com/YoshKoz/ro-miyoo/issues/260) |
| B20 | Job bodies, headgear and weapon overlays, loot icons | Loot icons ported; art pending | Jaap | [#261](https://github.com/YoshKoz/ro-miyoo/issues/261) |
| B23 | Packed decor (25 maps: 707 to 126 MiB) and measurement of memory on the device | Telemetry ported; decor/device pending | Jaap | [#262](https://github.com/YoshKoz/ro-miyoo/issues/262) |
| B19 | Save extension for skills, cards and pets | Blocked; no verified save-chunk port | Jaap | [#263](https://github.com/YoshKoz/ro-miyoo/issues/263) |

### Remaining roadmap work (including work in progress)

The rows are arranged by dependency and intended build order; some already have partial implementation or owner claims. "Code to build on" names code authors from the last recorded `git blame` snapshot.

| Step | What still has to be built | Today | Done when | Code to build on | Assigned to | Issue |
|---|---|---|---|---|---|---|
| A1 | One accepted asset set | Three local candidates disagree. None is accepted. | One set is approved and its checksums match on both machines | Yoshi (`tools/asset_gate.py`) | Yoshi | [#247](https://github.com/YoshKoz/ro-miyoo/issues/247) |
| S1 | Save version 11 | The reader is built and tested (#248). Saves are still written as version 10. | `ro_save()` writes version 11 and old saves load without loss | Yoshi (saves), Jaap (extension, lane B19) | Yoshi | [#248](https://github.com/YoshKoz/ro-miyoo/issues/248) |
| W2 | Device budget for the current maps | The full game was last measured on 2026-11-13. The 25-map set never ran on the Miyoo. | Every map loads on the device under 48 MB, with the load time measured | Yoshi (`engine/render.c`), Jaap (lane B23) | Yoshi | [#249](https://github.com/YoshKoz/ro-miyoo/issues/249) |
| W3 | More maps | 25 of 526 playable | Every map converts, loads and connects by warp | Yoshi (conversion tools), Jaap (`tools/ro_regions.py`) | Not assigned | [#268](https://github.com/YoshKoz/ro-miyoo/issues/268) |
| W4 | More monsters | 57 of 516 species. 15 Green Plants in `prt_fild06` have no walkable tile inside their spawn area. | Every spawn line runs on a walkable tile | Yoshi and Jaap (monsters) | Jaap | [#264](https://github.com/YoshKoz/ro-miyoo/issues/264) |
| W5 | More NPC scripts | 72 of 112 commands that the current maps use, 367 of 8,615 NPCs | Every script NPC on a playable map talks and acts | Yoshi (`engine/npcvm.c`) | Yoshi | [#252](https://github.com/YoshKoz/ro-miyoo/issues/252) |
| W6 | More quests | 174 of 2,777 quests | Every quest chain completes in a host test | Jaap (quest and route fixtures) | Jaap | [#265](https://github.com/YoshKoz/ro-miyoo/issues/265) |
| W7 | More skills | 64 of 369 active skills | Every skill is built and tested | Jaap (`ro_cast_*`) | Jaap | [#266](https://github.com/YoshKoz/ro-miyoo/issues/266) |
| W8 | Full item database | The system groups have host tests. A full item database load has not run. | The full item database loads and is tested | Jaap (items) | Jaap | [#267](https://github.com/YoshKoz/ro-miyoo/issues/267) |
| C2, C3 | Co-op in game: host and join, and a test on two devices | The menu, the CLI flags and the partner renderer are built (#250). The two-device test has not run. | Two Miyoo units play one session over WiFi | Yoshi (`engine/net.c`) | Yoshi | [#250](https://github.com/YoshKoz/ro-miyoo/issues/250) |
| N2 | Character and loot art: job bodies, ground drops and headgear | Blocked on art source files that may be used. Three job bodies are drawn. | The art is built from source files that may be used | Jaap (lane B20) | Not assigned | [#269](https://github.com/YoshKoz/ro-miyoo/issues/269) |
| None | Playtest of the current build on the Miyoo | Not run | One full route is played and recorded on the device | Yoshi (`tools/playtest_kit.py`), Jaap (`tools/devtest.py`) | Yoshi | [#253](https://github.com/YoshKoz/ro-miyoo/issues/253) |

One asset step is still open from the asset gate (#216): three old decor files (`RDE2`) in Jaap's G14 folder must be converted
again. This is a local step, not a code change.

Jaap's first check of all 526 maps found 20 warp errors, 311 reachability errors and 9 errors where there is no way back.
It also found 297 NPCs that stand on a blocked tile and 61 NPCs that are cut off.

Decor takes about 55 MB per map. It must become smaller before more maps are added.

No public release is planned. Renewal content, guilds, PvP, arenas and trading are out of scope, because they need other
players or a server.

## Who did what

**Historical snapshot from 2026-12-04**; refresh the ledger and `git blame` before describing these numbers as current.

| | Yoshi (`YoshKoz`) | Jaap (`jaaperror`) |
|---|---|---|
| Pull requests merged | 119 | 60 |
| Lines added in merged pull requests | 63,125 | 119,301 |
| Code on `main` today | 26,132 lines (52%) | 23,697 lines (48%) |
| Wrote most of | renderer, interface, input, world loading, saves, NPC script interpreter, co-op network, content pipeline | game rules (jobs, skills, stats, items, storage), NPC service commands, monster and region tools, engine tests |

"Code on `main`" counted 49,829 lines of C, Python and shell in the 2026-12-04 `git blame` snapshot.
A pull request counts for the account that opened it. Code is counted for the account that wrote it. The two rows therefore
differ: a part of the code that one of you delivered was written by the other.

Four automated dependency updates are left out. Line counts are the size of the changes, not hours of work. Both worked with
AI agents. The list of every closed pull request is in `catalog/pr-ledger.json`.

## More detail

- [Progress card with every gate, ladder, lane, map and pull request](docs/media/progress-detail.svg)
- [How the numbers are measured](docs/progress-card.md)
- [The detailed roadmap of 2026-12-04](docs/archive/roadmap-2026-12-04.md), kept for reference
