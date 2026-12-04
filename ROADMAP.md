# Roadmap

Goal: the whole single-player, pre-renewal Ragnarok Online on the Miyoo Mini Plus.

This page answers three questions: what is done, what still has to be built, and who built what.
Status on 2026-12-04: **25 of 526 maps playable · 39 of 39 job classes · 64 of 369 active skills.**

The numbers come from the [progress card](docs/progress-card.md). The card with every detail is
[docs/media/progress-detail.svg](docs/media/progress-detail.svg).

## Done

Built and merged to `main`. A host test covers each row where one exists. The last run on the Miyoo is from
2026-11-13 and is older than the 25-map set. "Owner" is the GitHub account that opened the pull requests.

| What is done | Owner | Pull requests |
|---|---|---|
| Engine core: movement, combat, stats, experience, regeneration and monster chase | Yoshi | #6, #7 |
| Software renderer: 45-degree camera, ground and building decor, warp effect | Yoshi and Jaap | #3, #8, #15, #26, #107 |
| Start region: Prontera, Izlude, the Prontera fields and their interiors (25 maps) | Yoshi | #19, #157, #169 |
| Interface: character creation, START menu, HUD, shop window and dialogue window | Yoshi | #17, #50, #66, #106, #148 |
| Sound: map music and sound effects | Yoshi | #18 |
| All 39 job classes, including job change | Yoshi and Jaap | #70, #71, #72, #77, #80, #207 |
| Items and systems: equipment, cards, refining, crafting, storage and shops | Yoshi and Jaap | #72, #77, #205, #209 |
| NPC script interpreter and service NPCs: Kafra, Inn and Refiner | Yoshi and Jaap | #148, #205, #240 |
| Quests: the first quest chains, the Culvert Guard quest and one complete early-game route | Yoshi and Jaap | #200, #205, #222, #240 |
| Saves up to version 10, including quest state | Yoshi | #75, #149 |
| Content pipeline: local conversion of a user's own `data.grf`, world catalogue, asset gate and release guard | Yoshi | #120, #121, #123, #124, #221, #223, #246 |
| Miyoo build: toolchain package, ARM package and startup checks | Yoshi and Jaap | #48, #53, #57, #102 |
| Tests and CI: host tests on every pull request, ARM tests under qemu and a device test script | Yoshi and Jaap | #36, #37, #78, #88, #90, #98, #125 |
| Two-player co-op, part 1: the lockstep core and the network transport | Yoshi | #157, #225 |

## Still to build

The rows are in build order. The first two come first: more maps need one accepted asset set and a device budget.

| Step | What still has to be built | Today | Done when |
|---|---|---|---|
| A1 | One accepted asset set | Three local candidates disagree. None is accepted. | One set is approved and its checksums match on both machines |
| W2 | Device budget for the current maps | Not measured on the Miyoo since the 25-map set exists | Every map loads on the device under 48 MB, with the load time measured |
| W3 | More maps | 25 of 526 playable | Every map converts, loads and connects by warp |
| W4 | More monsters | 57 of 516 species, 175 of 3,837 spawn lines | Every spawn line runs |
| W5 | More NPC scripts | 72 of 112 commands that the current maps use, 367 of 8,615 NPCs | Every script NPC on a playable map talks and acts |
| W6 | More quests | 174 of 2,777 quests | Every quest chain completes in a host test |
| W7 | More skills | 64 of 369 active skills | Every skill is built and tested |
| W8 | Full item database | The system groups have host tests. A full item database load has not run. | The full item database loads and is tested |
| S1 | Save version 11 migration | The contract is written (#244). Saves are still written as version 10. | Old saves load without loss |
| C2, C3 | Co-op in game: host and join, and a test on two devices | The network core is built. There is no in-game menu. The two-device test has not run. | Two Miyoo units play one session over WiFi |
| N2 | Character and loot art: job bodies, ground drops and headgear | Blocked on permitted art source files. Three job bodies are drawn. | The art is built from source files that may be used |
| None | Playtest of the current build on the Miyoo | Not run | One full route is played and recorded on the device |

Decor takes about 55 MB per map. It must become smaller before more maps are added.

No public release is planned. Renewal content, guilds, PvP, arenas and trading are out of scope, because they need other
players or a server.

## Who did what

| | Yoshi (`YoshKoz`) | Jaap (`jaaperror`) |
|---|---|---|
| Merged pull requests | 119 | 60 |
| Lines added in merged pull requests | 63,125 | 119,301 |
| Lines removed in merged pull requests | 122,709 | 2,586 |
| Built most of | engine, renderer, interface, content pipeline, saves, co-op, tests and CI, roadmap and progress card | jobs and skills, items and systems, NPC services and quests, Miyoo SDK, camera-facing buildings, scanner checks |

Four automated dependency updates are left out of these counts. Line counts are the size of the changes, not hours of work.
Both worked with AI agents, and a pull request counts for the account that opened it. The list of every closed pull request
is in `catalog/pr-ledger.json`.

## More detail

- [Progress card with every gate, ladder, lane, map and pull request](docs/media/progress-detail.svg)
- [How the numbers are measured](docs/progress-card.md)
- [The detailed roadmap of 2026-12-04](docs/archive/roadmap-2026-12-04.md), kept for reference
