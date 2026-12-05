# Changelog

## 2026-12-04 — Map load and memory telemetry (#262)

- Record first-frame timing on map loads and warps, plus process memory, system page cache and swap. Summarize the logs with `python3 tools/ro_hw_telemetry.py log.txt`.

## 2026-12-04 — NPC placement for rebuilt Izlude (#254)

- Use rebuilt-Izlude positions for matching shop and script NPC names while keeping the pre-renewal script bodies.

## 2026-12-04 — Monster sprite-cache validation (#256)

- Missing PNGs and sprites too large for the cache preserve the resident monster sprites.

## 2026-12-04 — Monster mode flags (#256)

- Honor NoCast for MVP abilities and explicit StatusImmune for poison and stun. Export boss-class immunity flags using the pinned pre-renewal mode values.

## 2026-12-04 — Optional equipment and card database (#259)

- Read RIT2 equipment and card extensions while retaining the RITM default. `tools/ro_db.py --full-items` writes RIT2 locally. The runtime keeps one card per weapon and body armor.

## 2026-12-04 — Local BGM coverage audit (#255)

- `tools/bgm_coverage.py` reports missing and ambiguous music mappings and shared tracks for single-player content maps using the local client table and BGM directory.

## 2026-12-04 — Quest log and gameplay HUD (#260)

- The Quests tab displays script quests and Culvert Guard progress. The gameplay HUD displays active buff timers and points toward the nearest warp.

## 2026-12-04 — Regional conversion and music lookup (#255)

- Add Alberta and all single-player content map profiles. Regional builds can match uniquely named local tracks when their filename case differs.

## 2026-12-04 — NPC interaction distance (#254)

- Talk to NPCs up to three cells away, including across counters and bars. The content check accepts airborne idle frames with a grounded pose and up to 64 pixels of lift.

## 2026-12-04 — Ground-loot icons (#261)

- Ground loot uses the inventory icon cache, falls back to the atlas when an icon is missing and shows the item name nearby.

## 2026-12-04 — Impositio Manus (#257)

- Priests and High Priests can bind a self-targeted Impositio Manus to X. Co-op peers need the same protocol version for the new transient buff state.

## 2026-12-04 — Gameplay sound cues (#255)

- Queue cues for job changes, refinement, cards, magic, buffs and loot pickup. Reuse an existing cue when a dedicated local sound is missing.

## 2026-12-04 — Shop price display (#258)

- The shop shows the price the character pays or receives, including Discount and Overcharge.

## 2026-12-04 — Monk Dodge passive (#258)

- Monk Dodge grants FLEE using the pre-renewal formula. Champion retains the maximum bonus.

## 2026-12-04 — Single-player monster export (#256)

- `tools/ro_db.py --all-sp-mobs` includes monster definitions from the whole single-player catalogue while writing spawn records only for the maps being converted.

## 2026-12-04 — Co-op host and join in the game (#250)

- The START menu has a Co-op tab with **Host game**, **Join game**, an editable four-octet address and **Leave session**. Left/right choose an octet; up/down change it. `--host [port]` and `--join ip[:port]` start the same session from the command line; `--help` lists them.
- `main.c` drives the session: it pumps the handshake, rebuilds the world with both characters when both sides are READY, feeds both players' inputs to `ro_tick_players()` on each lockstep tick, and ends the session with the reason when the transport reports a desync, silence or a closed partner. A session does not write the solo save.
- `render.c` draws every player from its own state, animates the partner from its own movement, gives it a `P2` label and keeps the depth order. `engine/test_coop_render.c` checks that a second player changes the frame and that moving it changes the frame again.
- `engine/test_ui_windows.c` covers the new tab: row list, address editing, host/join/leave requests and drawing. No resync protocol was added: the transport still ends a desynced session with a clear message, as `docs/co-op.md` specifies.

Checks: `bash build.sh test` PASS, including `UI window tests: 41/41` and `COOP RENDER: 4/4`. `engine/test_net.c` still covers the handshake, lockstep, loss, desync and reload. A session between two Miyoo units over WiFi is **NOT RUN**.

## 2026-12-04 — Save version 11 reader (#248)

- `ro_load()` accepts version 11: the version 10 layout followed by a trailer of tagged chunks (`u16 chunk_count`, then per chunk `u16 tag`, `u32 payload_length`, payload), as agreed in `docs/save-migration.md`. Every length and count is checked before use. An unknown tag is skipped. Of two chunks with one tag, the first wins. A malformed chunk rejects the whole file and nothing is applied.
- Applied on this build: card slot 0 (CARDS), the selected skill (SKILLS) and the pet (PET, also mirrored into the `__pet_*` variables). Skill points, allocated skill levels and card slots 1 to 3 are checked and not stored until lanes B16 and B18 add that state.
- `ro_save()` still writes version 10. The writer switches when skill allocation exists on `main`.
- `engine/test_save_v11.c` generates every fixture from a file `ro_save()` wrote and checks 44 cases: zero chunks, each chunk, unknown and repeated tags, 18 rejected files and 2000 damaged files. `engine/test_net.c` reloads both devices mid-session from version 11 files and compares the checksums. `engine/test_route.c` reloads the Culvert quest fields and a `__quest` variable together from a version 11 file.
- `tools/ro_save_dump.py` reads the trailer, prints every chunk and ends each line with `layout=` (`upstream-v10`, `upstream-v11`, `foreign-trailing-bytes` or `newer-than-tool`). `tools/test_save_dump.py` covers it.

## 2026-12-04 — One GitHub issue per open step

- Every step under "Still to build" now has a GitHub issue (#247 to #269) with the state today, the condition for done,
  where to start and who is assigned. `ROADMAP.md` links each row to its issue. Two steps are not assigned yet: more maps
  (W3, #268) and the character and loot art (N2, #269).

## 2026-12-04 — Roadmap owners checked against the code

- `ROADMAP.md` now names the author of each done row from `git blame` on `main` instead of from the pull request that
  delivered it. Game rules in `engine/core.c` and `engine/ro_jobs.c` (jobs, skills, stats, items, storage, NPC service
  commands) are Jaap's code; the renderer, interface, input, world loading, saves, NPC interpreter, network and content
  pipeline tools are Yoshi's code.
- "Still to build" now separates work that exists on Jaap's machine and is not on `main` (lanes B10-B11 and B15-B23) from
  work that nobody has started, and names whose code each open step changes. The page states that no step is assigned.
- The detail card lists all G14 lanes with their port state.

Checks: `tools/check_doc_policy.py` PASS, both cards parse as XML.

## 2026-12-04 — Short roadmap, short card, detail kept apart

- `ROADMAP.md` is now one page with three parts: what is done, what still has to be built, and who built what. Each done row
  names its owner (Yoshi, Jaap, or both) and the pull requests that built it. The former detailed roadmap is kept as
  `docs/archive/roadmap-2026-12-04.md`.
- The progress card is split. `docs/media/progress.svg` is the short card on the README again and is byte-identical to the
  card before the detail sections were added. `docs/media/progress-detail.svg` holds every detail section and the pull-request
  ledger. `tools/progress_card.py` takes the second output path as an optional sixth argument.
- `docs/progress-card.md` describes how the numbers are measured and how to regenerate both cards and the ledger.

Checks: `python -m py_compile tools/progress_card.py` PASS, `tools/check_doc_policy.py` PASS, both cards parse as XML.

## 2026-12-04 — Progress card carries the full status

- `docs/media/progress.svg` now also renders the delivery gates with their reason and evidence, the asset-migration stages, the
  W ladder with done-when conditions, the G14 integration lanes, the 2026-12-02 tracker close-out, per-map counts for the 25
  playable maps, and the pull-request ledger.
- `catalog/pr-ledger.json` adds a committed snapshot of the 213 closed pull requests (183 merged, 30 closed without merge;
  +182,434/-125,303 lines in merged PRs) with the regeneration command recorded in the file. The card reads it offline.
- `tools/progress_card.py` gains the matching sections; the measured rows and totals are unchanged at overall 38.56%
  (content 8.0%, engine 69.2%).
- Re-measured with rAthena `db/pre-re/skill_tree.yml` + `skill_db.yml` at `1ca3e77`; the card is rendered at `9c7e644`
  (2026-12-04). Device, physical-playtest and two-device checks remain **NOT RUN**.

## 2026-12-04

- `catalog/schema.json` defines one row per content item: stable id, type, source, work package, offline policy, dependencies, acceptance test and required files. Progress is derived from the catalogue plus the converted assets; no hand-maintained status file.
- `tools/ro_catalog.py` bootstraps `catalog/catalog.json` from `data/conv`, marks the source provisional and checks for dangling dependencies, duplicate ids, missing files and unresolved warp targets. `--drift` fails when the catalogue is stale after an asset change; `bash build.sh catalog` runs the gate.
- `tools/ro_accept.py` adds the route-in/route-back check per map and reports `NOT RUN` (exit 77) when the real content harness is unavailable.
- Eight unit tests with synthetic fixtures in `tools/test_ro_catalog.py`. `bash build.sh test`, `shellcheck build.sh` pass. The catalogue gate is `NOT RUN` on a checkout without `data/conv`; device and visual checks remain **NOT RUN**.

## 2026-12-03

- NPC scripts accept `copyarray` for numeric and string arrays, including overlapping ranges, missing source entries and sparse ranges, without changing existing opcode IDs.
- `tools/ro_yaw_matrix.py` runs every staged map at all 16 camera steps, one `ro_host` process per cell, and reports the `draw` split, sprites/cells per frame, peak `VmHWM` and one PPM frame per cell next to the claims those numbers do and do not support.
- `ro_host` gains `--perf-ms N` and can now run a timed `--run-ms` capture and write its `--shot` from the same process, so a matrix cell pairs its window counters with its pixels.
- `build.sh yaw [assets-dir]` builds the host and runs the matrix; `build.sh test` runs its unit tests.
- `ro_monsters --audit-assets ASSETS [map...]` audits a staged set read-only: every species in `db/` against the engine's own rules (identity, stats, drop IDs and rates, element/race/size, companion `.rspr` and `.png`), then every spawn each map actually creates (known species, walkable cell). Exit 0 pass, 1 a finding, 77 not run.
- `tools/ro_monster_audit.py` cross-checks the converted db, spawn rows and sprites against a pinned pre-renewal rAthena tree and reports a blocked spawn area with its coordinates, walkability and provenance; `--maps` selects the slice, exit 2 means the inputs were incomplete.
- `build.sh monsters [assets-dir]` runs both; `build.sh test` runs the tool's unit tests when PyYAML and Pillow are available.
- Keep long NPC choice menus selectable and scroll the visible rows to the current choice.
- The host decor capture tool now visits all 16 camera positions at each checkpoint.
- Warps and saves now accept map identifiers containing `@` and `-`, including instance and guild maps.
- Reject inventory additions above the stack limit before doing stack arithmetic, leaving the inventory intact.

## 2026-12-02 — Progress card re-measured from repo data

- `tools/progress_card.py` now reads the playable map list from `default_maps` in `tools/ro_assets.sh` instead of keeping a
  second copy, so the card cannot drift from the asset pipeline.
- Replaced the skill proxy ("class skills named in the engine", which counted any matching identifier in three source files)
  with a measured row: active skills implemented in `engine/core.h` against the active entries in the rAthena skill trees of
  the 39 classes — 64 of 369, with the 84 passive tree entries excluded. All 64 are exercised by `engine/test_skills.c`.
- Added a measured quests row (174 of 2,777 catalogue quests on the playable maps) and a co-op status row (C1 met, C2 and
  C3 open).
- Corrected the milestone tiles against `ROADMAP.md`: W3 is **blocked** (no accepted asset set), W6 is partial, N3 is met by
  `engine/test_route.c`, P1/P2/P5 are shown, and co-op is tracked as C1–C3.
- Net effect: overall 32.98% → 33.31% (world 8.0%, jobs 58.7%). The world area moved only by the new quests row; the jobs area
  moved because the skill denominator is now 369 active entries instead of all 453 tree entries.
- `ROADMAP.md` gained a measured-coverage table, a complete P/N ladder and a C co-op ladder, and lost the stale
  "21 classes, 31 skills" line: 39 classes and 64 skills have been built since.
- Still **NOT RUN**: device performance and map-load time on current `main` (#132), and a co-op session between two Miyoo
  units (#153). The device figures on the card are the dated 2026-11-13 run.

## 2026-12-02 — Two-player co-op transport (#153)

- `engine/net.c` + `engine/net.h`: a UDP session between two devices that runs the same simulation on both. Each 25 ms tick sends the local input for that tick plus the previous 15 ticks, so one lost datagram costs nothing; a tick is simulated only when both inputs are known. A 100 ms retransmit covers a lost burst, and a partner that goes silent for 2 s ends the session instead of freezing it.
- Every packet carries `ro_world_checksum()`; a mismatch stops the session with the tick and both numbers (`desync at tick N: partner …`). The handshake sends both characters and an FNV-1a hash of the host's `.rmap`, so a device with a different converted set is refused before the first tick.
- `engine/test_net.c` (31 checks in `build.sh test`) runs two peers over a loopback socket: handshake, slot mapping, 600 equal ticks, 1-in-6 loss with 1-in-7 duplication, a mutated world, a silent partner, a mismatched map and malformed packets.
- Not in this change: the host/join menu and command-line flags, drawing the partner, resync after a desync, more than two players, LAN discovery. A session between two Miyoo units over WiFi is **NOT RUN**.

## 2026-12-02 — Asset gate: stale and partial conversions can no longer pass silently (#216)

- New `tools/asset_gate.py` classifies a converted map set the way the engine loads it: `.rmap` + `.rinfo` make a map `INSTALLED`, a lone companion is `PARTIAL`, neither is `MISSING`; every `.rdec` is parsed record by record with the same rules as `engine/assets.c`, and `RDE2` is reported as `LEGACY_UNSUPPORTED` instead of counting as present decoration. It never rewrites a magic or accepts a version the engine would reject.
- Exit codes keep two claims apart: `0` = `ASSET_GATE_COMPLETE`, `3` = every check ran and the set is short, `2` = could not run. A previous report that said PASS because every command returned rc=0, while one map carried a stale `RDE2` file and 210 maps were absent, is exactly the case this separates. `docs/map-qa.md` records it, including the 213 / 526 / 578 denominators.
- `build.sh assets` converts when the gate says the wanted set is incomplete, instead of the old "no single `.rmap` exists" test that a three-map partial inventory disabled for good; it also prints the gate verdict after staging.
- The renderer now says why decor was dropped (`decor <map>.rdec: RDE2 is a legacy layout …` / `rejected (N bytes)`) instead of loading the map with no decorations and no explanation.
- The ground profiler already logs both `cells/frame` and `ground_submits/frame`; nothing changed there.

## 2026-12-02 — Pre-push CI resolves workflow expressions

- `tools/prepush_ci.py` passed the unresolved `${{ github.event.repository.private }}` expression to the asset storage check as a literal, so the local lint job could never pass. The local run now substitutes `unknown` for repository visibility (the runner cannot verify it, and the check then only demands that no client assets are committed) and stops with an explicit error if any other expression is left unresolved.

## 2026-12-01 — Culvert Guard Poring quest and save v10 (#138)

- Prontera's Culvert Guard now gives a start/hunt/turn-in quest: kill 10 Porings for 5,000 zeny and 5 White Potions. Progress is shown as `Poring killed: n/10`.
- `RO_SAVE_VERSION` is now 10. The quest state (`quest_state`, `quest_kills`) is written after the Kafra storage block and before the inventory; a v9 save still loads and starts the quest as not started.
- `tools/ro_save_dump.py` reads v2..v10 and prints `quest=…`; `engine/test_regress.c` covers start, kills, reward, one-time payout and the save roundtrip.
## 2026-12-01 — Shared private asset workflow and collaboration policy

- Replaced the blanket client-asset restriction with a private, versioned
  lifecycle for local source archives, converted outputs, approved small
  patches, hash-verified sync and non-destructive recovery. No real asset
  files were changed or added to Git.
- Added an explicitly **BLOCKED** asset lock for the three observed local
  candidates; conflicting hashes, unknown converter provenance, dirty
  rAthena inputs and missing G14/two-machine verification remain unresolved.
- Added manifest-integrity and Git storage-policy checks with positive and
  negative tests. The asset set remains unaccepted; conversion/build gating
  and map-content verification are not complete.
- Updated collaboration, environment, build, roadmap, security and playtest
  documentation. Public distribution remains not planned and separately
  guarded.

## 2026-12-01 — Job body sprites for Swordman and Knight

- The renderer draws `job<id>_m_body` for the player's current job instead of always using the Novice body, so a Swordman shows 검사_남 and a Knight shows 기사_남 from the client's data.grf (#137). `tools/ro_assets.sh` stages both bodies and their palettes; a job body that is not staged falls back to the Novice sheet.

## 2026-12-01 — Sprite frames keep the feet origin

- `tools/ro_convert.py` now includes the layer origin `(0, 0)` in the composed frame bounds, so a sprite whose layers all sit on one side of its feet anchor no longer gets a truncated canvas and a shifted anchor.

## 2026-12-01 — Refresh README artwork and progress card

- Replaced the duplicated README banner with separate Prontera exploration and merchant screenshots.
- Regenerated the progress card from the latest main-branch data.

## 2026-11-29 — lokale CI zonder WSL

- `tools/local_ci.py --bash` en `tools/local_ci.ps1` draaien de pull-request-workflows nu op Windows met MSYS2 UCRT64 (gcc, clang, pkg-config, SDL2) en de Windows-Python; stappen die alleen `sudo apt-get` doen worden als overgeslagen gemeld. `tools/test_release_guard.py` houdt backslash-paden ook op Windows vast.

## 2026-11-30 — Complete 1st/2nd/Expanded/Transcendent Job-Guild Quest E2E Suite (#163, #164, #165)

- Added `tools/gen_job_quest_fixture.py` and `engine/test_job_quests.c` (`ro_job_quests`, 36 checks) wired into `build.sh test`, proving end-to-end progression through compiled `.rnpc` Guild Master scripts and UI dialogs across all 6 first classes (`Swordman`, `Mage`, `Archer`, `Acolyte`, `Merchant`, `Thief`), 6 second classes (`Knight`..`Assassin`), Valkyrie Transcendent Rebirth (`Lord Knight`..`Assassin Cross` with `Upper=1`, +25% HP scaling, and signature `X`-skills), all 4 Expanded branches (`Taekwon`, `Ninja`, `Gunslinger`, `Super Novice`), and cold v9 save/load.

## 2026-11-30 — Full-world 213-map SCC, Glast Heim & Juno region profiles + inter-city Kafra network (#161)

- Expanded `tools/ro_regions.py` and `tools/test_ro_regions.py` with `glastheim` (53 maps), `juno` (58 maps), and `world` (all **213** Prontera-reachable strongly connected single-player maps across 13 cities/hubs: Prontera, Izlude, Geffen, Payon, Aldebaran, Alberta, Glast Heim, Juno, Einbroch, Einbech, Lighthalzen, Hugel, Rachel — 1,457 warps, 252 unique monster species, 0 one-way traps).
- Added canonical pre-renewal inter-city Kafra Teleport destination table (`ro_kafra_dest_count`, `ro_kafra_dest`, `ro_kafra_warp_town`) in `engine/core.h` and `engine/core.c` covering Prontera, Izlude, Geffen, Payon, Morroc, Alberta, Aldebaran, and Juno.

## 2026-11-30 — 16 more classic pre-renewal active skills (48 -> 64 playable X-skills) (#165)

- Added 16 classic pre-renewal active skills in `engine/core.h` and `engine/core.c` (all playable via `X` / `Skills` tab, bringing total playable `X`-skills to **64**): `Meteor Storm`, `Lord of Vermilion`, `Frost Diver`, `Lex Aeterna` (doubles next physical/magic damage dealt to target), `Gloria` (+30 LUK buff), `Turn Undead`, `Occult Impaction` (DEF-scaling), `Finger Offensive`, `Brandish Spear`, `Grand Cross`, `Shield Boomerang`, `Arrow Shower`, `Grimtooth`, `Steal` (steals monster drop directly into inventory), `Hammer Fall`, and `Maximize Power` (forces max weapon ATK rolls).
- Expanded `engine/test_skills.c` to functionally execute and verify all 64 active skills through `in.skill` across all 39 pre-renewal classes.

## 2026-11-30 — RGB565-exact decor PNG storage optimization (-32.3% on real maps) (#160)

- Added `save_decor_png()` in `tools/ro_decor.py`: zeroes only the sub-RGB565 bits and non-binary alpha values that `engine/render.c` `surf_from_rgba()` discards on load, and selects the smallest `stb_image`-compatible PNG encoding among RGBA, opaque RGB, and indexed `P+tRNS` (`<=256` unique colours) at `compress_level=9` (with optional `--lossless-rgba` for strict RGBA8).
- Measured on all 324 real converted Prontera decor PNGs: `17.44 MiB -> 11.81 MiB` (**-32.3%** storage saved) with **0 / 324** RGB565 pixel differences after `surf_from_rgba()` and zero engine or `.rdec` format changes.
- Added `DecorStorage` tests in `tools/test_decor.py` proving bit-exact RGB565 and RGBA8 round-trips plus size reduction.

## 2026-11-30 — Pet, Sit & Alchemist/Blacksmith Crafting tab in START menu (#166)

- Added a **Pet** tab (`RO_TAB_PET`, placed before Skills so `START + LEFT` still jumps directly to Skills) in `engine/ui.h` and `engine/ui.c` with live pet status/intimacy/hunger readout, Sit/Stand toggle, Feed Pet, Return Pet to Egg, and job-specific Alchemist Pharmacy & Blacksmith Forging actions.
- Fixed a latent out-of-bounds read in `draw_storage()` when `openstorage` opened Kafra Storage from a script (`ui->npc == -1`).
- Expanded `engine/test_ui_windows.c` (`ro_uiwin`, 34 checks) verifying Pet/Craft UI interactions and script-opened storage rendering.

## 2026-11-30 — 13 rAthena NPC VM commands (sc_start/monster/itemskill/look/getitem2) & Culvert/Buffer e2e quests (#163, #164)

- Implemented 13 additional pre-renewal rAthena NPC VM commands in `tools/ro_npc.py` and `engine/npcvm.c`: `sc_start`, `sc_end`, `getitem2`, `delitem2`, `countitem2`, `itemskill`, `monster`, `killmonster`, `mobcount`, `getlook`, `setlook`, `npctalk`, `sleep2`, plus `strcharinfo(3)` (current map name).
- Added dynamic NPC quest-monster helpers (`ro_spawn_quest_mob`, `ro_clear_quest_mobs`, `ro_count_quest_mobs`) in `engine/core.h`/`engine/core.c` yielding full EXP/drops/kills while staying excluded from v9 map monster save counts.
- Expanded `tools/gen_quest_fixture.py` and `engine/test_quests.c` (`ro_quests`, 41 checks) with end-to-end Prontera Buffer/Stylist and Culvert Access Ambush trial quest chains.

## 2026-11-30 — Pre-renewal Pet Companion system (taming, eggs, feeding, bonuses & v9 save) (#166)

- Added pre-renewal pet taming, egg hatching, feeding, intimacy tiers (`Awkward`..`Loyal`), hunger/starvation decay, and passive Cordial/Loyal stat bonuses for 8 pre-renewal pets (`Poring`, `Drops`, `Lunatic`, `Chonchon`, `Picky`, `Savage Babe`, `Desert Wolf Baby`, `Isis`) in `engine/core.h` and `engine/core.c`.
- Wired taming items, pet eggs, and pet food directly into `ro_use_item()` and persisted active pet state across v9 save/load via permanent character variables (`__pet_egg`, `__pet_intimacy`, `__pet_hunger`) with 100% v4–v9 save backward compatibility.
- Expanded `engine/test_items_systems.c` (`ro_items_sys`) to verify full pet lifecycle, overfeeding/starvation rules, passive stat bonuses, egg return, and v9 cold reload.

## 2026-11-30 — 23 Transcendent, Expanded & 2nd-class signature active skills (25 -> 48) (#165)

- Added 23 playable pre-renewal active skills to `engine/core.h` and `engine/core.c` (all castable via `X` / `in.skill` and selectable in the `Skills` menu tab, raising playable active skills from 25 to 48):
  - 2nd-class skills: `Heaven's Drive`, `Acid Terror`, `Musical Strike`, `Throw Arrow`.
  - Transcendent 2nd-class signature skills for all 13 Transcendent classes: `Spiral Pierce`, `Napalm Vulcan`, `Sharpshooting`, `Assumptio` (halving incoming physical & boss AoE damage), `Cart Termination`, `Meteor Assault`, `Shield Chain`, `Palm Push Strike`, `Soul Burn`, `Raid`, `Acid Demonstration`, `Arrow Vulcan`.
  - Expanded class signature skills for all 5 Expanded classes: `Flying Kick` (7-cell gap-closing leap), `Warmth of the Sun`, `Esma`, `Throw Kunai`, `Crimson Fire Blossom`, `Desperado`, `Tracking`.
- Expanded `engine/test_skills.c` to functionally execute all 48 active skills through `in.skill` across all 39 pre-renewal classes.

## 2026-11-30 — Boss/MVP skill AI, monster status DoT/stun & MVP rewards (#162)

- Added Boss/MVP skill AI in `engine/core.c`: slave summoning below 65% HP (dismissed on boss death, skipped in v9 save to keep map spawn counts exact), boss self-heal below 50% HP, and 5-cell MVP AoE attacks respecting Kyrie Eleison and Endure.
- Added guaranteed MVP reward drops (`Yggdrasil Berry` / `Oridecon` / `Elunium` / `Royal Jelly`) alongside +50% MVP bonus Base/Job EXP, active monster Poison DoT and Stun immobilize (with Boss/MVP status immunity via `ro_mon_apply_status()`), Envenom poison application, and pre-renewal monster status-inflicting attacks (Poison, Curse, Blind, Stun).
- Added `engine/test_mvp_combat.c` (`ro_mvp_combat`) wired into `build.sh test`.

## 2026-11-30 — Class active skills on X and Skills menu tab (#165)

- All implemented pre-renewal jobs (including Transcendent classes via base-class inheritance) can now cast their active class skills through `X` (`in.skill`) and switch their bound skill in a new **Skills** tab in the character menu (`START`), keeping Novice/Swordman/Knight default Bash behavior and v9 save compatibility unchanged (#165).

## 2026-11-30 — All 39 pre-renewal job classes (#165)

- Expanded `engine/ro_jobs.h` and `engine/ro_jobs.c` from 21 to all 39 pre-renewal classes: added all 13 Transcendent 2nd classes (Lord Knight through Gypsy with +25% HP/SP rebirth scaling, Max JLv 70, JLv 70 stat bonuses, and BaseLv 99 / JLv 50 advancement) plus the 5 Expanded classes (Taekwon, Star Gladiator, Soul Linker, Ninja, Gunslinger).
- Widened `RoEquipSpec.job_mask` to `uint64_t` and inherited base 2nd-class equipment, passive, and active skill eligibility for all 13 Transcendent classes in `engine/core.c`; expanded `RA_JOB[]`, `BaseClass`, and `Upper` in `engine/npcvm.c` to all 39 classes.
- Expanded `engine/test_jobs.c` to cover all 39 classes, transcendent HP/SP scaling, expanded branches, and advancement rules.

## 2026-11-30 — Elemental Converters, 10 Monster Cards & Crafting (#166)

- Added pre-renewal Elemental Converters (Fire/Water/Earth/Wind) and Cursed Water weapon endow plus Holy Water and Panacea ailment cures to `ro_use_item()` in `engine/core.c`.
- Added 10 pre-renewal monster cards (`Drops`, `Willow`, `Picky`, `Peco Peco`, `Mandragora`, `Vadon`, `Drainliar`, `Kaho`, `Desert Wolf`, `Minorous`) with stat, MaxHP%, MaxSP, HIT, and elemental/size combat damage modifiers plus v9 save/load persistence.
- Added pre-renewal Alchemist `ro_craft_potion()` and Blacksmith `ro_craft_weapon()` crafting plus `engine/test_items_systems.c` (`ro_items_sys`, 24 checks).

## 2026-11-30 — NPC services, Kafra storage, refiner & job/hunting quests (#163, #164)

- Implemented `openstorage` (automatically transitions UI into `RO_UI_STORAGE`), `heal`, `SkillPoint` parameter, equipment/refiner commands (`getequipisequiped`, `getequipid`, `getequipname`, `getequiprefinerycnt`, `getequipisenableref`, `getequipweaponlv`, `getequippercentrefinery`, `successrefitem`, `failedrefitem`, `getbrokenid`), `getiteminfo`, `checkriding`/`checkfalcon`/`checkcart`, `gettimetick`, safe `getskilllv` fallback, and `checkquest(id, PLAYTIME|HUNTING)` kill tracking in `engine/npcvm.c` + `tools/ro_npc.py`.
- Added end-to-end NPC service & quest chain test (`engine/test_quests.c`, `tools/gen_quest_fixture.py`) covering Kafra Save/Storage/Teleport, Innkeeper `heal 0,0`, Hollgrehenn refinement/break, and a Swordman job-change + hunting quest chain across combat and v9 save/reload.

## 2026-11-30 — Monster Assist/NoRandomWalk/MVP AI and 12-species combat suite (#162)

- Support rAthena `RO_MD_ASSIST` pack alerts, `RO_MD_NORANDOMWALK` idle behavior, `RO_MD_MVP` boss recognition for all converted MVPs, and exact range boundary checks for stationary/ranged monsters in `engine/core.c`.
- Add deterministic 12-species monster AI, combat, Boss/MVP, map-transition, and save/reload test suite (`engine/test_monsters.c`) wired into `build.sh test` (#162).

## 2026-11-30 — Full-world monster/item DB capacity & O(1) lookup (#161, #162, #166)

- Raised `RO_MAX_MOB_DEFS` (`64 -> 1024`, full pre-renewal world has 526 spawned species) and `RO_MAX_ITEM_DEFS` (`1024 -> 8192`) in `engine/core.h`.
- Replaced O(N) linear scans in `ro_item_def`/`ro_mon_index` and O(N²) validation in `ro_db_parse` with O(1) ID lookup tables and temporary staging buffers (atomic rollback without doubling permanent static BSS).
- Added `engine/test_db_scale.c` (`ro_db_scale`, 16 checks) verifying 1024-mob / 8192-item parsing, O(1) lookups, atomic rejection of duplicates/unknown drops/overflow, and built-in reset.

## 2026-11-30 — Named connected region expansion profiles (#161)

- Added `tools/ro_regions.py`, `tools/test_ro_regions.py`, and `--region prontera|geffen|payon|aldebaran|midgard` support to `tools/ro_assets.sh` (scaling cleanly from 25 Prontera maps up to a 68-map connected Rune-Midgarts slice covering Prontera, Izlude, Geffen, Payon, Aldebaran, and Alberta with 100% Prontera reachability and 0 one-way traps).

## 2026-11-30 — World warp graph & expansion-ring audit (#161)

- Added `tools/world_graph.py` and `tools/test_world_graph.py` to audit static warp reachability from Prontera, detect one-way traps (such as `moc_fild20`), report engine capacity headroom (`RO_MAX_MOB_DEFS`, `RO_MAX_WARPS`, `RO_MAX_MONSTERS`, `RO_MAX_NPCS`), and list the 1-hop expansion ring beyond the active map slice (catalog or converted `.rmap`/`.rinfo` mode).

## 2026-11-30 — W2 renderer memory cleanup and monster sprite budget (#160)

- Free player palette variant sprites (`r->var[]`) in `ro_render_free`.
- Clear `r->npc[]` sprite cache on map transitions and replace slot-0 eviction with LRU.
- Write `warpfx_build` directly to RGB565, removing the 3.74 MiB temporary RGBA startup buffer.
- Load monster sprites on first visible draw under an 8 MiB LRU byte budget (`MOB_SPR_BUDGET`) to bound dense-map RAM usage such as `prt_maze01` (#160).
## 2026-11-30 — Job stat overflow boundary
- Clamp HP/SP calculations at `INT_MAX` for extreme VIT/INT inputs, using 64-bit intermediates without changing normal pre-renewal calculations.

## 2026-11-30 — Robust save inspector
- `tools/ro_save_dump.py` now reports incomplete ROMS headers and truncated save payload fields without an uncaught `struct.error` traceback.

## 2026-11-30 — Robust region metadata validation
- `tools/region_gate.py` rejects truncated NPC records and start maps without walkable cells with explicit errors instead of unhandled exceptions.

## LAB-001–005

- Eén ontwikkelcommando bundelt bestaande controles en schrijft lokale testlogs en rapporten (`tools/dev_validate.py`, LAB-001–005).

## 2026-11-28 — W2/W3/W4 audit & #170 fixes

- W2/W3/W4: added a bounded 30-minute real-content map, camera, monster, asset integrity and host-memory audit with unit checks and local evidence handoff; actual Miyoo device tests NOT RUN.
- W2/W3/W4: added an outcome-first autonomous team contract and read-only map/camera/monster audit work-queue generator; game runtime behavior unchanged, device checks NOT RUN.
- De respawntest controleert de monsters van de bestemmingskaart, ook als er monsters in Prontera leven (#170).
- De Bash-interfacetest gebruikt voorspelbare treffers en missers (#177).
- De lokaal geconverteerde blauwe warpring wordt naar de spelbestanden gekopieerd (#170).
- Bash verhoogt de berekende trefkans met 5% per vaardigheidsniveau en kan een misser niet meer omzetten in een kritieke treffer (#170).
- De NPC-converter schrijft lokale functie- en labelaanroepen met het juiste adres en aantal argumenten (#170).

## 2026-11-26 — W3: 11 kaarten erbij, 25 in totaal (#161)

- De standaardset in `tools/ro_assets.sh` bevat nu ook elke kaart waar een warp uit de Prontera-set heen gaat: prt_fild00, prt_fild09, prt_monk, prt_gld, prt_maze01, gef_fild01, gef_fild02, mjolnir_09..11 en moc_fild01.
- `tools/ro_client_names.py` zoekt de spritenaam van elk monster op zoals de client dat doet (mob-id -> npcidentity.lub -> jobname.lub): Chonchon heet `chocho`, sommige sprites staan in `sprite\npc`. Van de 1.004 pre-re-monsters vinden er nu 933 een sprite (was 560).
- `RO_MAX_MONSTERS` 160 -> 384 (drukste pre-re-kaart: 332) en `RO_MAX_ITEM_DEFS` 256 -> 1024 (de 25 kaarten gebruiken 377 items; boven de grens laadde de database niet).
- A02 in `engine/test_content.c` parkeert monsters tijdens de warpcontrole: een level-1-speler stierf op agressieve kaarten, geen warpfout.
- Host getest: region_gate PASS (25 kaarten), mapcheck 0 fouten, `build.sh test` exit 0, content 350/355. De vijf content-fouten en de link-fout van `build.sh soak` zitten ook op main (54e054b, 14 kaarten: 219/224). De renderer laadt alleen nog de monstersprites van de huidige kaart: alle 57 tegelijk gaf 80 MB piek op de PC-build (main: 45 MB), nu 55 MB op prt_maze01 (44 soorten) en hoogstens 45 MB op de andere 24 kaarten. Apparaat NIET GEDAAN; 25 kaarten kosten 1.369 MB aan assets.
## 2026-11-25

- Houd MENU één seconde ingedrukt om op te slaan en terug te keren naar Onion.

- De NPC-converter schrijft geldige aanroepen naar subroutines en lokale functies, zodat kaarten met die scripts laden.

## 2026-11-24 — release-guard weigert NPC-scripts (#141)

- `tools/release_guard.py` weigert nu ook `.rnpc` (NPC-scripts die `tools/ro_npc.py` uit rAthena compileert). De release-ZIP bevat dus nooit scripttekst; spelers maken die zelf met `tools/ro_assets.sh`. rAthena en deze engine zijn allebei GPL-3.0.

## 2026-11-24 — converter leest de scriptketen van rAthena (#134, #135)

- `tools/ro_db.py` leest nu dezelfde scriptbestanden als de server (`npc/pre-re/scripts_main.conf`), net als de catalogus. Daardoor komen de 15 kasteelwarps in prt_castle, 2 in prt_church, Wild Rose (1261) in prontera/izlude en alle winkels mee. Met een volledige rAthena-checkout; de oude losse bestandenset werkt nog maar mist die bestanden.
- `tools/region_gate.py` telt alleen warps binnen de regio. Gescripte NPC's (#141) en de renewal-indeling van izlude staan als "gap", niet als fout. Regio van 14 kaarten: PASS.
- Host getest op de desktop (conversie + mapcheck + region_gate + tooltests); apparaat NIET GEDAAN.
## 2026-11-24 — zwevende schadecijfers (#136)

- Treffers, kritieke treffers (goud), missers (grijs) en schade aan de speler (rood) tonen nu een zwevend cijfer boven het doel (`RoDmgPop`, 8 tegelijk, 0,9 s). Tijdelijk en niet opgeslagen. Host getest (gcc, clang -Werror, ASan); apparaat NIET GEDAAN.

## 2026-11-24

- Losse inventaris van afhankelijkheden en verwijzingen naar de leverancier van clientbestanden verwijderd.

## 2026-11-20 — exclusieve uitvoering vijf pakketten bij Codex

- Op eigenaarverzoek de vijf geplande pakketten aan codex-five-execution-20261120 toegewezen; alleen QA-036 actief. Andere AI behoudt oude fysieke test, geen overlappende bronuitvoering. Nieuwe downloads blijven lokaal.

## 2026-11-20 — vijf concrete vervolgpakketten gepland

- Vijf gekoppelde kaarten met scope, broninvoer, afhankelijkheden, tests en acceptatie: gezamenlijke PRintegratie, jobbodies, gronddrops, headgear en de veertien-kaarten-/stress-/kandidaatronde.
- Eén WIP en expliciete opeenvolging voor gedeelde renderer/staging; bestaande PRauteurs en Yoshi's oude fysieke kandidaat blijven apart. Geen runtimewijziging of implementatie-PASS met deze planning; nieuwe downloads worden nog niet geüpload.

## 2026-11-20 — VIS-033 cameragericht decor (PR107)

- Nieuwe RDE4-camera-aanzichten voor gebouwen en GND-wanden met behouden wereldanker, gedeelde schaal en per-view culling; RDE3 blijft ondersteund. Eén resident view per type en harde 6MiB RDE4-cache.
- Vijf gerichte checkpoints×acht hoeken vóór/na; 40 legacyframes bytegelijk; 14 kaarten/9202 PNGs geverifieerd. GCC/Clang, 540 ARM/QEMU-checks en nieuwe package/kitbinding bewezen. Geen golden-baselines, core/save/jobs/main/UI gewijzigd.
- Fysieke beeldkwaliteit/FPS/totale RAM blijven NOT RUN; aparte kandidaat circa 534MiB. Oude testrelease intact. Nieuwe uitgebreide private upload wacht op afzonderlijke toestemming; zie VIS-dossier.

Selected changes from git history and the recorded tests. No release has been published. Results apply to the named build, assets and test conditions.

## 2026-11-20 — VIS-033 execution package and baseline
- Record an explicitly owned nine-part camera/decor work package with source audit, fixed visual cases, representation/budget decision, converter/loader/renderer/cache work, regressions, ARM verification and separate hardware handoff.
- Inventory all 14 manifests/274 unique source models without missing source references; execute 24 real defaultspawn host captures. These are a starting baseline, not a visual fix or device PASS.
- Keep Yoshi's frozen package separate and all new client geometry/frames private; no production renderer changes in the planning/baseline integration.

## 2026-11-20 — PKG-034 WSL SDK setup (merged #102)
- Install the owner-authorized user-local official GCC8.2.1 SDK and pinned Mini SDL family, with archive/source identities, safe internal link relocation and explicit compiler/sysroot/BFD wrappers.
- Add read-only plan/verify and new-directory-only bootstrap, offline fault tests, scoped activation and target-build review instructions. Host packages: five build tools plus three ARM-emulation dependencies, zero upgrades/removals; no Docker, global /opt/profile/model changes or device deployment.
- Fix a real package interoperability failure: Python ZIP writing preserves Korean asset names with UTF-8 flags; original failing comparison retained, no asset renaming or weakened checker.
- Accept and merge SDK/ARM host scope via #102, release implementation claim; device/physical gates remain open.
- Final 23-group integration passes, including 16 SDK/five ZIP cases normally/-O, 522 actual ARM-ISA checks, strict game/package and genuine 3429-asset kit binding. Original stopped extraction/build diagnostics retained; physical gates remain separate.

## 2026-11-20 — QA-035 physical playtest preparation (merged #100)
- Add a host-only game-API fixture/route inspector, per-launch candidate/runtime identity checks, immutable raw capture, numeric state comparisons and allowlisted evidence export with independent checksum validation.
- Preserve FAIL/BLOCKED/NOT RUN and require actual Yoshi observations; retained legacy checker is structural only. No gameplay/runtime changes or device/ARM acceptance inferred.
- Verify 35 broad host command groups and 11 final targeted groups; all 36 kit tests pass normally/-O. Full raw logs and retained review regression: playtest-results/2026-11-20-qa035/.
- Accept host preparation via #100 and release the implementation claim; physical cards stay blocked, next executor is the existing SDK host for PKG-034.
- Give Yoshi and his AI one current runbook, corrected prices/SP/log-rotation guidance, extended coverage checklist and a scoped GitHub results/review handoff. SDK-host build and physical/device gates remain separate.

## 2026-11-20 — PIPE-032 scanner integration (merged #98)
- Cross-check converter spawn IDs/amounts through the standalone scanner and reject inconsistent or out-of-range records before output writes; absent scripts get a labelled four-mob catalogue only.
- Preserve valid conversion bytes: 20 outputs across 14 synthetic maps match the previous converter. Ten converter tests pass normally/-O; existing 14-map content and strict GCC/Clang host checks pass. Fresh full client/rAthena conversion is not claimed.
- Require converter regressions for future converter/scanner changes and keep task/overlap instructions current; no new build dependency installation.
- Record accepted merge and release the completed claim. Next: PKG-034 on an existing Miyoo SDK host; effective local crosscompiler/sysroot/SDL are absent, so no target/device/release result is claimed.

## 2026-11-20 — Host tooling, screenshot and Status follow-up (merged #94)
- Scanner/input safety work QA-019..028 merged in #90/#91; review status now precedes Done.
- Add 21-job boundary coverage, offline font fallback and still-capture transition regression tests; normal realtime fade remains.
- Show job-stat bonuses in Status. Final GCC/Clang host/content/shops/real UI and isolated eight-frame golden checks passed without baseline changes; exact source/log evidence in playtest-results/2026-11-20-pr94-final/.
- Resume the owner-authorized plan with exclusive PIPE-032 claim and current collaboration/progress instructions; physical, Windows and Actions acceptance remain separate.

## 2026-11-19 — Hostcheck strict-C99/glibc fix
- Enable `_DEFAULT_SOURCE` only in the hostcheck compile flags so `putenv` has its declaration. No engine/save/ARM logic changed. Direct GCC/Clang hostcheck runs pass without the external wrapper; see the separate fix dossier.

## 2026-11-19 — PR #81/#82 integration and verification
- Resolved README/CHANGELOG overlap while retaining both histories and the gallery; reconciled the 14-map and class/UI descriptions.
- Local Linux/WSL host validation is recorded in [issue #85](https://github.com/YoshKoz/ro-miyoo/issues/85), including exact candidate versions and separate raw/wrapped hostcheck outcomes. Native Windows/MSYS2 and device verification are not implied by these results.

## 2026-11-19 — README
- Added a Prontera cover image, a compact gallery with fresh PC captures of Prontera and Prontera Field 08 and icon links to gameplay, controls and setup.

## 2026-11-19 — All 14 maps of the Prontera slice converted
- `tools/ro_assets.sh` run for its default 14 maps: Prontera, `prt_fild01`..`08`, `prt_in`, Izlude, `izlude_in`, `prt_church`, `prt_castle`. 20 monsters, 28 sound effects, 6 BGM tracks; `ro_content` now covers all 14 maps (199 checks, 0 FAIL, host).
- **Izlude warps:** a current client ships the rebuilt Izlude, so pre-renewal warps landed in its walls (prt_fild08 -> izlude 35,78). Warps to or from `RENEWAL_LAYOUT` maps now come from `npc/re/warps/cities/izlude.txt`; game rules stay pre-renewal.
- **Castle and church reachable:** their warps live in `npc/pre-re/warps/cities/prontera.txt`, which the pipeline inputs did not list (BUILD.md updated).
- `tools/ro_db.py`: NPC sprites given by constant name (`4_F_ALCHE_A`) instead of number; `.txt` outputs written with LF so the shell loops work on Windows.
- Monster sprites keep only the idle/walk/attack groups the engine draws: Rocker's full set did not fit a 2048 px atlas.
- `tools/ro_decor.py`: a model too big for a 2048 px bitmap (Prontera castle's keep) is rendered smaller and drawn at full size through the instance scale.

## 2026-11-19 — Map decor sits on its real cells (`.rdec` v3)
- **Projection:** `tools/ro_decor.py` rendered billboards at a 30-degree pitch while the ground is a plan view, so every model's footprint was squashed to half its depth and walls, stalls, benches and shelves drifted off the cells the GAT blocks. Billboards now use the matching oblique view: a ground point lands on its cell, height goes straight up.
- **Transform as the client does it** (roBrowser `Model.js`): the node offset matrix is read column-major (it was transposed, which turned some models 90 degrees: Prontera's benches now run north-south like their blocked cells), the first rotation keyframe is the rest pose, single-node models skip the offset, and the instance X/Z tilt and non-uniform scale are baked in. Mirrored castle walls (negative x scale) were drawn at 1 % size; they now draw full size.
- **Height:** each placement carries a `lift` (RSW height above the GND floor, in screen px), so wall lamps, banners and pots on tables sit where the client puts them. `.rdec` is now `RDE3` (14-byte instances); `ro_rdec_parse` rejects `RDE2` and a lift beyond `RO_MAX_DECOR_LIFT`.
- **GND walls:** the ground converter draws only top tiles, so walls built from the GND's own front tiles (all of prt_in's room walls) were missing and rooms ended in black. `ro_decor.py` now renders south-facing GND walls of at least 10 units, capped by their rim cell, as billboard runs (at most 16 cells each), only where the wall covers no walkable cell on screen. They carry the new `RO_DEC_WALL` type flag and draw see-through while the player stands behind them. `RO_MAX_DECOR_TYPES` 256 -> 1024, `MAX_VIS_DECOR` 160 -> 320.
- **Warp portals are depth-sorted** with the entities instead of drawn with the ground: a building front standing behind a door warp painted over its portal (6 of Prontera's 16 warps, prt_fild08's, one in prt_in).
- **`tools/test_decor.py`** (run by `build.sh test`, through uv when numpy/pillow are missing): pins the oblique projection, the column-major offset matrix, the instance yaw and the GND wall rule on synthetic inputs.
- Converter instance-yaw quantization 45 -> 15 degrees; the game camera remains eight 45-degree steps. Re-converted prontera (249 types), prt_fild08 (67, 11 wall runs), prt_in (284, 130 wall runs); `ro_regress` covers the lift field and wall flag, `ro_content` A01/B01 pass on the new files. README shots replaced with host captures of this build.

## 2026-11-16 — Player UI: class/job/equipment on screen, take-off from the Items tab, Kafra storage, job-change confirmation
- **HUD:** shows the real class name (`ro_job_name`) instead of a hardcoded "Novice", and flags `SIT`/`PSN`/`STN`/`BLD`/`CRS` next to the HP bar — the -25% HIT/ATK those states carry no longer looks like random misses.
- **Status tab:** class, `Job Lv` + Job EXP %, all seven equipment slots with their refinement (`+7`), compounded cards, the weapon endow, and the active status effects.
- **Items tab:** equipped gear is listed first, marked `[E]`, and `A` takes it off (`ro_unequip_item`); `A` on an inventory weapon/armor equips it, as before.
- **Job change asks first:** `ro_tick` now only records the offer (`pending_job`) and the new `RO_UI_CONFIRM` window applies `ro_job_change` on `A` or drops it on `B` — a stray press next to a guildsman can no longer reset 40 job levels.
- **Kafra storage window (`RO_UI_STORAGE`):** inventory on the left, storage on the right, `</>` switches pane, `A` moves one item each way. Kafra NPCs keep setting the respawn point and healing.
- New SDL-free `engine/test_ui_windows.c` (17 checks: equipped rows, take-off, confirm accept/decline, storage both ways) runs in `build.sh test`; golden-frame baselines regenerated for the new Status/HUD drawing (0/128 blocks off); `tools/hostcheck.sh` still passes all 48 UI edge scenarios.

## 2026-11-16 — Monster size/race/element come from `mobs.rdb`, not from per-id switches
- `RoMonDef` now carries `size`, `race`, `element` and `element_level`, filled from the `mobs.rdb` record (the format already stored them since the first converter run — the engine was ignoring them) and from the built-in rows for the asset-free monsters.
- `ro_mon_size()`, `ro_mon_element()` and `ro_mon_race()` return the definition's data; the three hand-written switch tables (~150 lines of ids) are gone, so a monster the engine has never heard of can no longer be silently misclassified, and the maps' monsters get exactly what `db/pre-re/mob_db.yml` says. `ro_db_parse` validates the new bytes (size ≤ Large, race/element in range, element level ≤ 4).
- `test_regress` proves the data path: the same id 1002 with Large/Angel/Holy bytes reports Large/Angel/Holy, and an out-of-range size is rejected. `build.sh content` still pins Poring/Pupa/Drops against `mob_db.yml`.

## 2026-11-16 — Offline ARM check (`tools/arm_qemu_test.sh`, `bash build.sh armtest`)
- Added a cross-compiled ARMv7 suite run under `qemu-arm -cpu cortex-a7` so the 32-bit target build is exercised without the device: **516 checks pass across 5 suites** (headless, regress/fuzzer, soft-gfx, gameplay, jobs 109/109), and the ARM `build/ro_miyoo` binary loads the converted map + item db (headless). An inert ARM `libEGL.so` stub is built for the link-time name the vendor tree only ships as x86-64.
- Cross-ISA save interop verified: a v8 save written by the ARM binary loads identically on the host (job, job level, refine +7, Pupa card, Fire endow, sitting, poison 90, 4 stored potions).
- Documented what this does and does not prove (`BUILD.md`, `docs/perf-budget.md`): qemu is a TCG translator, so its timings are **not** device numbers, and the SDL Mini / MI-GFX renderer cannot run under emulation (needs `/dev/mi/*`) — only `--headless` completes.

## 2026-11-16 — Measured performance budget: `docs/perf-budget.md` and `tools/perf_snapshot.sh`
- Added a reproducible per-frame cost snapshot (`tools/perf_snapshot.sh`, maps x camera yaws, parses the engine's own `perf`/`prof` log lines) and `docs/perf-budget.md` with the numbers, the structural reasons they stay bounded (fixed 256/64-entry tables, 96/64-entry LRUs, 6 MiB decor budget, no steady-state allocation) and what is still unverified.
- Measured on this host after #74: worst draw **0.73 ms/frame** and worst total **<0.9 ms/frame** across all 24 map/yaw cells (budget 16.7 ms), `tick ≈ 0.00` ms, peak `VmHWM` ~32 MB (device budget 48 MB), and a 60 s 140-monster soak with **flat RSS** (31,936 → 32,000 kB, no leak). `gcc -fanalyzer` on `engine/core.c`: no findings.
- The snapshot only fails on catastrophic values (draw > 8 ms/frame or RSS > 200 MB) so it can be used as a smoke check without making CI flaky on shared runners.

## 2026-11-16 — Repository maintenance, complete equipment saves and firmware EGL

- Rewrote the README around the shipped three-map slice, the 14-map conversion target, current core features versus unfinished UI/content work, reproducible host commands and dated device evidence. Added native-filesystem guidance for WSL builds. Corrected BUILD and dependency notes: `data/conv/` and selected `data/raw/` files are tracked; their client-data terms are separate from the code license. Marked TODO's older measurements as historical (the v3-only standalone save inspector it listed was already fixed in #75).
- Save v7 persists shield, headgear, garment, footgear and accessory IDs in addition to weapon/body armour. Reload validates the new slots and two-handed/shield exclusion, restores carried weight and derives DEF from the complete outfit. v2–v6 saves still load; older engines cannot read v7 saves. Existing save checks now cover a full outfit, explicit v6 defaults and wrong-slot rejection. Before the fix, the outfit lost all five newer items on reload.
- Removed the packaging EGL shim and its unused configuration. It was compiled with host `CC` and copied into the ARM app, shadowing firmware EGL. An isolated ARM fixture reproduced an x86-64 `libEGL.so` in the original ZIP; the fixed package omits it and passes the existing library-closure check.
- Removed obsolete `.gitkeep` files from populated `bench/`, `engine/` and `tools/`. Ignore rules cover all save slots/temporary saves and GRF backups; raw GRFs stay ignored even under the `!data/**` inclusion rule. No client assets or historical evidence were removed.
- Host verification: GCC and Clang core suites with `-Werror`; SDL host integration and negative cases; content 82/82; UI 32/32; shops and access route. Full Miyoo SDL/ARM game build and device/physical/audio checks: **NOT RUN** (the isolated packaging check uses a minimal ARM fixture, not the game).

## 2026-11-15 — Tooling: the reviewer save dump reads every save version the engine writes (v2..v6)
- `tools/ro_save_dump.py` refused anything but a v3 save (`save version 6, expected 3`), so every save written since v4 — including the v6 job/equipment saves — could not be inspected by a reviewer. It now parses v2..v6 in `ro_load` order, prints job id/name, job EXP, `SM_BASH` level and equipped weapon/armour ids, reads `RO_NAME_LEN` / `RO_MAX_INV` / `RO_SAVE_VERSION` from `engine/core.h`, flags a save newer than the layout it knows instead of rejecting it, and closes its file handles.
- Added `tools/test_save_dump.py` (8 checks: v2..v6 layouts, v2 item types, non-save/v1 rejection, newer-version flag, and an assertion that the tool understands at least `RO_SAVE_VERSION`). It runs in `build.sh test` and in the `lint` CI job, so the tool cannot silently fall behind the save format again.

## 2026-11-15 — Track A (`WP-A11`..`WP-A60`, 50 workpackages): All 21 pre-renewal jobs (`2-2` & `Super Novice`), MATK/MDEF, 10×10 elemental matrix, 25+ class skills, 35+ weapons/accessories, Hollgrehenn refinement, monster cards, wings/potions/ailments, sitting, Kafra storage/warp, and Looter/MVP AI
- **Cluster 1 (`WP-A11`..`WP-A15` — 2-2 Jobs & Super Novice):** Added `RO_JOB_CRUSADER`, `RO_JOB_MONK`, `RO_JOB_SAGE`, `RO_JOB_ROGUE`, `RO_JOB_ALCHEMIST`, `RO_JOB_BARD`, `RO_JOB_DANCER`, and `RO_JOB_SUPERNOVICE` (`RO_JOB_COUNT = 21`, `RO_SUPERNOVICE_MAX_JOB_LEVEL = 99`) to `engine/ro_jobs.h` / `engine/ro_jobs.c` with pre-renewal HP/SP factors, `MaxWeight`, cumulative `JLv 50`/`JLv 99` stat bonus tables, `ro_job_branch_2_1` / `ro_job_branch_2_2`, and 2-2 / Super Novice (`Base Lv >= 45`) Job Changer NPC support in `engine/core.c`.
- **Cluster 2 (`WP-A16`..`WP-A20` — MATK, MDEF & 10×10 Elemental Matrix):** Added pre-renewal `matk_min`/`matk_max` (`INT+(INT/7)^2 .. INT+(INT/5)^2`, `+15%` with Rod/Staff) and soft `mdef` (`INT+VIT/2`), the 10×10 Level-1 attribute table (`ro_ele_mod`), monster element (`ro_mon_element`) and race (`ro_mon_race`) classification, and weapon elemental endow (`weapon_ele`) in `ro_player_hit`.
- **Cluster 3 (`WP-A21`..`WP-A25` — 1st Class Skills):** Added Mage `ro_cast_bolt` (`Fire`/`Cold`/`Lightning Bolt`) & `ro_sp_recovery_lv`, Acolyte `ro_cast_heal`, `ro_cast_blessing` & `ro_cast_inc_agi`, Archer `Owl's Eye` (`+1..+10 DEX`) & `ro_cast_double_strafe`, Thief `ro_double_attack_chance`, `ro_improve_dodge_bonus` & `ro_cast_envenom`, and Merchant `ro_discount_pct` (`ro_buy_price`), `ro_overcharge_pct` (`ro_sell_price_for`) & `ro_cast_mammonite`.
- **Cluster 4 (`WP-A26`..`WP-A30` — 2-1 & 2-2 Class Skills):** Added Knight `ro_cast_bowling_bash` & `ro_cast_pierce`, Crusader `ro_auto_guard_chance` & `ro_cast_holy_cross`, Wizard `ro_cast_jupitel_thunder` & `ro_cast_storm_gust`, Hunter `ro_cast_blitz_beat`, Priest `ro_cast_kyrie` & `ro_cast_magnificat`, Monk `ro_cast_asura_strike`, Blacksmith `ro_cast_adrenaline_rush`, Assassin `ro_cast_sonic_blow`, and Rogue `ro_cast_backstab`.
- **Cluster 5 (`WP-A31`..`WP-A35` — Weapon Classes, 35+ Weapons & Accessories):** Expanded `ro_weapon_size_mod` to all 15 weapon classes (`WC_KATAR`..`WC_WHIP`), added 27 pre-renewal weapons (`Jur`..`Wire Whip`, including Assassin Katar `2x` CRI) and 8 accessories (`Clip`..`Belt`) with `ro_item_stat_bonus`.
- **Cluster 6 (`WP-A36`..`WP-A40` — Equipment Refinement `+1..+10`):** Added `ro_refine_weapon_atk`, `ro_refine_overupgrade_max`, `ro_refine_armor_def`, `ro_refine_success_rate`, `ro_refine_equip`, and `ro_npc_is_refiner` (`db/pre-re/refine.yml`).
- **Cluster 7 (`WP-A41`..`WP-A45` — Monster Cards):** Added 10 monster cards (`ITEM_PORING_CARD`..`ITEM_SKEL_WORKER_CARD`), `ro_compound_card`, stat/pool bonuses in `ro_recalc_stats`, `Hydra`/`Skeleton Worker` damage modifiers in `ro_player_hit`, and `ro_mon_card_id`.
- **Cluster 8 (`WP-A46`..`WP-A50` — Wings, Potions, Status Ailments & Sitting):** Added `Fly Wing`, `Butterfly Wing`, `Concentration`/`Awakening`/`Berserk` potions, `Blue`/`Green` potions, `Royal Jelly`, `Yggdrasil Berry`/`Seed`, `Poison`/`Stun`/`Blind`/`Curse` status ailments, and `ro_toggle_sit` (`2x` HP/SP regen speed).
- **Cluster 9 (`WP-A51`..`WP-A55` — Kafra Storage/Warp, Looter AI, MVP & Town NPCs):** Added 32-slot weight-free `Kafra Storage` (`ro_storage_put`/`ro_storage_take`), `ro_kafra_warp`, `RO_MD_LOOTER` ground-item pickup & drop-on-death, `ro_mon_is_boss` (`+50%` MVP EXP), `ro_npc_is_healer`, and `ro_npc_is_culvert_guard`.
- **Cluster 10 (`WP-A56`..`WP-A60` — Test Suites & Docs):** Expanded `test_jobs.c` (109 checks), `test_gameplay.c`, `test_regress.c`, `docs/workpackages-plan.md`, `docs/worklog-track-a.md`, `docs/sources.md`, `docs/progress.md`, and `AGENTS.md`.
- **Review follow-ups on this branch:** `RO_SAVE_VERSION` is now **8** and persists everything the feature set adds (weapon/armour refinement, compounded weapon/armour cards, weapon endow, the four ailment timers, sitting and the 32-slot Kafra storage) — before this, refinement, cards and stored items were silently lost on reload; v7 and older saves load with those fields at their defaults. The `RO_ITEM_*` enum keeps its published numeric order (`Etc 0, Healing 1, Usable 2, Weapon 3, Armor 4, Card 5, Other 6`) instead of being reordered, so the converted `items.rdb` still classifies items correctly; `tools/ro_save_dump.py` reads the v8 layout. Four cells of the 10x10 Lv-1 element matrix said `90` where rAthena's `db/pre-re/attr_fix.yml` has `50` (Water->Wind, Earth->Fire, Fire->Water, Wind->Earth — the "attacker is weak" cells); corrected and pinned by a test. The other 96 cells match the source exactly. Drops (`1113`) is Fire/Plant in `mob_db.yml` but fell through the classification switches to Neutral/Formless — it is the only monster in the shipped slice that was misclassified; fixed and pinned in `build.sh content`. The element/race switches are still hand-written per monster id: moving `Element`/`Race` into `mobs.rdb` (`tools/ro_db.py`) is the follow-up that removes them.
- Host suites: `build.sh test` green on GCC and Clang with `-Werror` (0 warnings). Device checks: **NOT RUN**.

## 2026-11-15 — Track A (`WP-A06`..`WP-A10`): Active/passive class skills, 7 equipment slots, size/weight mechanics, all 2-1 jobs, and Kafra service (`CBT-009`, `CNT-010`, `CNT-011`)
- **WP-A06 (`CBT-009b` — Active Buff & AoE Class Skills):** Added `SM_MAGNUM` (`ro_cast_magnum_break`: 30 SP, 5×5 cell AoE `(100+20*lv)%` Fire damage + 10s `+20%` fire weapon bonus), `SM_ENDURE` (`ro_cast_endure`: 10 SP, `(10+3*lv)s` or 7-hit defense buff), and `KN_TWOHANDQUICKEN` (`ro_cast_twohand_quicken`: Knight + 2H sword `-30%` attack cooldown, auto-cancelled on 1H swap/unequip).
- **WP-A07 (`CBT-009c` — Extended Equipment Slots & Carrying Capacity):** Extended `RoPlayer` and `EQUIP_SPECS` to all 7 equipment slots (`RO_EQUIP_WEAPON`, `RO_EQUIP_ARMOR`, `RO_EQUIP_SHIELD`, `RO_EQUIP_HEAD`, `RO_EQUIP_GARMENT`, `RO_EQUIP_FOOT`, `RO_EQUIP_ACC`) with automatic 2H-weapon vs. Shield mutual exclusion, plus `ro_job_max_weight`, `ro_player_weight`, and `ro_player_max_weight` enforcing pre-renewal `>= 50%` regen pause and `>= 90%` attack/skill/pickup block.
- **WP-A08 (`CBT-009d` — Weapon Size Modifiers, ASPD & Formula Audit):** Added `ro_mon_size`, `ro_weapon_size_mod` (`db/pre-re/size_fix.yml`), and AGI/DEX + Quicken attack cooldown scaling (`ro_player_atk_cd`), updated `docs/sources.md`, and verified Lv 99 / all-99 stat boundaries across all 13 jobs.
- **WP-A09 (`CNT-010b` — All 2-1 Second Jobs in `ro_jobs`):** Added `RO_JOB_WIZARD`, `RO_JOB_HUNTER`, `RO_JOB_PRIEST`, `RO_JOB_BLACKSMITH`, and `RO_JOB_ASSASSIN` to `engine/ro_jobs.h` / `engine/ro_jobs.c` with pre-renewal HP/SP factors, `MaxWeight`, cumulative `JLv 50` stat bonuses, and 64 unit checks in `engine/test_jobs.c`.
- **WP-A10 (`CNT-011a` — Kafra Service & Multi-Map Travel Soak):** Added `ro_npc_is_kafra` and `ro_kafra_use` (saves respawn point and refills HP/SP on `B` interaction), a 100-iteration multi-map warp + Kafra soak test in `engine/test_regress.c`, and updated `docs/progress.md`.
- Host suites: `build.sh test` green on GCC and Clang with `-Werror` (0 warnings). Device checks: **NOT RUN**.

## 2026-11-15 — Track A (`WP-A1`..`WP-A5`): Job system integration, Job Changer NPC, Swordman/Knight skills, equipment slots, and v6 saves (`TASK-06`, `TASK-07`, `CBT-009`)
- **WP-A1 (`TASK-06` — Job System Integration & Save Migration):** `RoPlayer` now tracks `job_id`, `job_exp`, `job_exp_next`, `bash_lv`, `equip_weapon`, and `equip_armor`. `ro_recalc_stats` applies pre-renewal job-level stat bonuses (`ro_job_bonus_stats`) and job-specific MaxHP/MaxSP curves (`ro_job_calc_max_hp`, `ro_job_calc_max_sp`) while preserving exact Novice baselines (`40 HP / 11 SP` at Lv 1 all 1s; `44 HP / 12 SP` at all 10s). Added pre-renewal `NOVICE_JOB_EXP` (JLv 1..10), `FIRST_JOB_EXP` (JLv 1..50), and `SECOND_JOB_EXP` (JLv 1..50) tables (`ro_job_exp_next`) and job EXP progression in `ro_kill_monster`. Bumped `RO_SAVE_VERSION` to `6` with full backwards compatibility for v2, v3, v4, and v5 saves.
- **WP-A2 (`TASK-07` — Job Change Quest / NPC):** Added `ro_job_change` and `ro_npc_job_target` (`Swordman Guide`, `Knight Guildsman`, etc.) so interacting (`B`) with a Job Changer NPC advances `Novice` (JLv 10) -> `Swordman` (JLv 1) and `Swordman` (JLv >= 40) -> `Knight` (JLv 1), resetting `job_level = 1`, `job_exp = 0`, unlocking `SM_BASH Lv 5`, recalculating stats, and refilling HP/SP. Class skill levels earned before the change are kept.
- **WP-A3 (`CBT-009` — Class Skills):** Added `SM_BASH` Lv 1..10 scaling (`ro_bash_sp_cost`: 8 SP at Lv 1..5, 15 SP at Lv 6..10; `ro_bash_atk_mult`: `100 + 30 * lv`% ATK; `ro_bash_hit_bonus`: `+5 * lv` HIT), `SM_RECOVERY` passive HP regen (+5 HP/lv per tick) and item healing bonus (`+10% * lv` on potions), and `SM_SWORD` / Knight mastery flat ATK bonus (`+4 * lv`, capped at the skill's real maximum of `+40`). Skill levels follow the job level and are never lowered: `SM_BASH` starts at Lv 5 on advancement (the level whose `+25` HIT equals the legacy Novice baseline, so a job change is never a damage downgrade), gains `+1` every 4 job levels and reaches Lv 10 at JLv 21. `ro_recalc_stats` re-derives the level, so a level-up, a job change and a save load all agree.
- **WP-A4 (Equipment System):** Added 53 pre-renewal weapon and armor definitions (`EQUIP_SPECS` matching `db/pre-re/item_db_equip.yml` / `items.rdb`), `ro_equip_item`, `ro_unequip_item`, and `ro_job_can_equip`. Using a weapon or armor item from inventory via `ro_use_item` equips it, updates `weapon_atk` / `weapon_lv` or `armor_def`, and swaps any previously equipped item back into the inventory slot. On load an equipped item id is the authority on its own power (Katana 60 ATK, Chain Mail 8 DEF), so a v6 save can never mix a stale `weapon_atk` with a different `equip_weapon`.
- **WP-A5 (End-to-End Job & Combat Soak Suite):** Added 51 new C assertions across `test_headless.c`, `test_gameplay.c`, and `test_regress.c`, including a full Novice Lv 1 -> JLv 10 -> Swordman -> JLv 40+ -> Knight progression soak test, equipment swap/unequip tests, v4/v5/v6 save compatibility tests, and job/equipment state checks across the 4000 bit-flip save fuzzer.
- **Build:** `ro_jobs.c` is linked as its own translation unit next to `core.c` in `build.sh`, `tools/hostcheck.sh`, `tools/devtest.py` and `tools/test_device_harness.py` instead of being `#include`d into `core.c`.
- Host suites: `build.sh test` green on GCC and Clang with `-Werror` (0 warnings); `tools/hostcheck.sh`, `build.sh content` (82/82), `build.sh shops`, `build.sh host`, `tools/test_device_harness.py` (52/52), `tools/test_startgate.py` (32/32), `tools/test_board.py` and `tools/board.py check` green. Device checks: **NOT RUN**.

## 2026-11-15 — Pre-renewal job module, monster spawn scanner, and 2x5 AI workpackage plan
- Added the standalone pre-renewal job module (`engine/ro_jobs.h`, `engine/ro_jobs.c`, `engine/test_jobs.c`) with job specifications (`Novice`, the 6 original first jobs, and `Knight`), pre-renewal HP/SP scaling formulas, cumulative job-level stat bonus tables, and job advancement checks (`ro_job_can_advance`).
- Added the zero-dependency rAthena monster spawn scanner (`tools/ro_mob_scan.py`, `tools/test_mob_scan.py`) and integration guides (`docs/integration-wp04.md`, `docs/integration-wp07.md`).
- Added the coordinated 2x5 AI workpackage & reporting plan (`docs/workpackages-plan.md`) splitting Track A (Core, Jobs, Skills, Equipment & Soak-Tests: `WP-A1`..`WP-A5`) and Track B (Pipeline, Assets, UI & Host-Suites: `WP-B1`..`WP-B5`) with strict file boundaries and a shared reporting format.
- Wired both unit-test suites into `build.sh test` (45 C checks under ASan/UBSan and 2 Python `unittest` cases).
- The spawn scanner now parses the common `map,x,y<TAB>monster<...>` form as well as the area form. Before this it silently dropped every line without spread coordinates, so the Prontera field file reported 4 of its 37 monsters. `Thief` and `Knight` max weight now match `db/pre-re/job_stats.yml` (24000 and 28000).
- Host suites: `build.sh test` green on GCC and Clang with `-Werror` (0 warnings). Device checks: **NOT RUN**.

## 2026-11-15 — Decor dithers over NPCs, and NPC feet are pinned (WP-01 / TASK-02b)
- A decor billboard that sorts in front of an NPC and covers it now draws on the checkerboard, exactly like the existing player rule. The renderer remembers the screen box each NPC actually covered (`npc_box`, from the drawn `.act` frame) and a later decor hit tests against those boxes; 1:1 decor uses `sg_blit_key_dither`, scaled decor `sg_quad_key_dither`. Before this, a tree or building in front of a shopkeeper hid the NPC completely. The cover test for scaled decor now uses the same scaled rectangle that is drawn, so the hit test and the blit agree.
- NPC placement already used the frame's `.act` feet origin (`ox, oy`, which `tools/ro_convert.py` derives from the frame anchor). WP-01 pins that down rather than changing it: `test_content.c` now asserts, for every NPC frame of every converted map, that the feet origin lies inside the frame it is cut from, and that every NPC stands on a walkable foot cell. That closes the "check against the client" note in `TODO.md` with a check instead of an opinion.
- Content suite grows from 76 to 82 checks; `build.sh content` is green. Host suites after the change: `build.sh test` 189 checks green on GCC and on Clang with `-Werror` (0 warnings), `tools/hostcheck.sh`, `build.sh ui` (32/32) and `build.sh shops` green. Visual appearance on the device: **NOT RUN**.

## 2026-11-15 — Documentation sync and host baseline verification (WP-00)
- Project roadmap and task documentation (`AGENTS.md`, `TODO.md`, `board/cards/`, `BOARD.md`) brought in step with the 2026-11-15 changes: TASK-01, TASK-03, TASK-04, and TASK-05 marked as implemented (host-verified, device NOT RUN); TASK-02 split to reflect completed scaled decor dithering (`sg_quad_key_dither`) with NPC dithering and `.act` foot alignment remaining open for WP-01; host baseline re-verified across GCC and Clang (`-Werror`, 181 core checks, 0 warnings), `tools/hostcheck.sh` (22 continuous, 48 UI edge scenarios, 4 negative checks, 23+15 evidence regressions), and `build.sh content` (76/76 checks); full 14-map conversion NOT RUN (raw client assets not present on host).

## 2026-11-15 — Equipment: weapon ATK and armour DEF (TASK-05)
- `RoPlayer` carries `weapon_atk` and `armor_def` instead of every hit reading the `RO_WEAPON_ATK` constant. Damage still uses the same pre-renewal shape (weapon min from DEX and the weapon level, max from the weapon), and armour DEF is subtracted from incoming monster damage alongside soft DEF. A new game starts with `weapon_atk = RO_WEAPON_ATK` and `armor_def = 0`, so nothing the player could feel changes until equipment exists.
- Save format is v5: the two values sit right after the body/head colour bytes. v2, v3 and v4 saves still load; a v4-or-older save has no such fields, so it loads with `weapon_atk = RO_WEAPON_ATK` (the constant it used to be hardcoded to) and `armor_def = 0`. That keeps the damage of an old save exactly where it was rather than wiping it to bare hands.
- The status menu shows the equipped weapon ATK (`ATK <status> + <weapon>`) instead of the fixed constant.
- Nine checks added in `test_headless.c`: the new-game defaults, the weapon/armour round trip through the save, and an explicit v4 file built by stripping the two fields and stamping version 4, which must still load with the old weapon ATK and no armour.
- Host suites: `build.sh test` green with 0 warnings, `tools/hostcheck.sh` green. Device and visual appearance: **NOT RUN**.

## 2026-11-15 — City exits lead to real maps (TASK-04)
- `tools/ro_assets.sh` now converts the whole Prontera slice by default: `prontera`, `prt_fild01`..`prt_fild08`, `prt_in`, `izlude`, `izlude_in`, `prt_church` and `prt_castle` (14 maps, up from 3). Before this, walking out of a Prontera gate hit a destination the build had never converted, so the exit was a dead end. `tools/ro_db.py` needed no change: it already takes the map list as arguments and keeps only warps whose destination is inside the slice, reporting how many it skipped.
- The default grew rather than the tool changing shape, so a smaller slice is still one explicit argument list away (`tools/ro_assets.sh <grf> <ex> <rathena> prontera prt_fild08`).
- `tools/ro_assets.sh` passes `bash -n`, `tools/ro_db.py` passes `py_compile`; the default list evaluates to 14 entries.
- Host suites after the change: `build.sh test` green with 0 warnings, `tools/hostcheck.sh` green. Real asset conversion for the 11 new maps is **NOT RUN** here (it needs `data.grf`, node and `uv`).

## 2026-11-15 — Item icon cache is least-recently-used (TASK-03)
- `ro_draw_icon` no longer picks its cache slot with `id % ICON_CACHE`. That direct mapping let any two item ids differing by a multiple of 96 share one slot, so a shop listing both reloaded a PNG per row on every frame, forever. Slots now carry a `used` stamp and are replaced least-recently-drawn first (`icon_clock`), the same scheme `text_get` already uses for strings.
- Verified with a standalone model of the selection loop: two ids that collided under `id % 96` now cost 2 loads across 100 alternating draws instead of 100, and 288 distinct ids still fill exactly 96 slots and evict the rest (no unbounded growth).
- Host suites after the change: `build.sh test` green with 0 warnings, `tools/hostcheck.sh` green. Device and visual appearance: **NOT RUN**.

## 2026-11-15 — Scaled decor dithers over the player (TASK-02)
- Decor drawn larger or smaller than its bitmap (`d->scale != 100`) now gets the same see-through treatment in front of the player as 1:1 decor. It previously fell into a plain `sg_quad_key`, so a scaled building or tree hid the player completely: the same bug at a different scale. The cause was that no dithered quad existed, so `soft_gfx` grew `sg_quad_key_dither`, which samples a scaled quad but writes only destination pixels whose x and y are both even, the same 2x2 rule `sg_blit_key_dither` already uses.
- Four checks in `test_soft.c`: the dithered quad's exact 2x2-plus-key output, a scaled quad at an odd origin, a 1000-quad in-bounds fuzz, and the guard that odd pixels keep the destination.
- Host suites after the change: `build.sh test` green with 0 warnings, `tools/hostcheck.sh` green. Device and visual appearance: **NOT RUN**.

## 2026-11-15 — Warp portal cap (TASK-01)
- Warp portals are capped at the 8 nearest the player per frame (`MAX_VIS_WARPS` in `engine/render.c`). A map such as `prt_in` carries 27 warps, and each on-screen portal costs a sprite blit or two blended ellipses, so standing in the middle of a warp-heavy interior spent frame time on portals the player cannot tell apart. Only on-screen warps are candidates, and they are ranked by world distance rather than screen distance so the selection does not flicker while the camera drifts. The ranking is an insertion sort over two fixed arrays: no allocation in the render loop.
- Host suites after the change: `build.sh test` green with 0 warnings, `tools/hostcheck.sh` green (15+15 integration blocks, GCC). Device and visual appearance: **NOT RUN**.

## 2026-11-14 — Evidence trace, golden frames, colour variants, and CI that runs both compilers
- `--trace <file>` (device launcher: `trace.jsonl`, previous sessions kept as `trace.<n>.jsonl`): one JSON line per player-visible event with tick, map, position, camera step, level, HP/SP and zeny. Every event already funnelled through `ro_msg` and every warp through `ro_world_goto`, so the hook is one function and the normal build pays nothing when `--trace` is absent. This is the evidence QA-001..003 and DEV-004..006 ask for, collected by a hand-play session instead of a stopwatch. Covered by eight checks in `test_gameplay.c`.
- Golden frames: `build.sh ui` now compares a 16x8 grid of block-mean levels per shot against `engine/test_ui_golden.h`. Block means survive compiler and FreeType differences (GCC and Clang produce identical values here) while catching a missing sprite, a wrong camera angle or a black gap, which no host check covered before. Baselines are regenerated with `RO_GOLDEN_UPDATE=1 bash build.sh ui`; the check reports the shot name, how many blocks moved and the worst delta (verified against a deliberately broken baseline: 9/128 blocks, worst 26).
- The Look tab cycles body and hair colour through up to 8 palette variants (`data/palette`, staged as `novice_m_body_p<n>` / `novice_m_head_p<n>` by `tools/ro_assets.sh`). Variants load on demand and replace each other, so eight palettes cost two extra atlases rather than sixteen; a variant that is not staged draws the base sprite. The save is v4 and still loads v2 and v3, with both colours defaulting to the base.
- `build.sh` takes `CC` and `EXTRA_CFLAGS`, so the same suite runs under Clang and under `-Werror` (both green here). `assets` no longer needs `uv` or the network: a missing `uv` stages the build without an app icon instead of failing.
- CI: `host-tests` now runs a `gcc`/`clang` matrix, a `-Werror` job, and a `golden-frames` job (SDL packages, synthetic assets, `build.sh ui`, exit 77 tolerated for the two real-content checks).
- `tools/release.sh v<tag> [--dry-run]`: verifies the host checks, builds the SD-card zip, tags and publishes with notes from this file. Nothing was released from this session (the ARM package needs the pinned Miyoo toolchain, which is not on this host).
- Device content check (2026-11-14, `App/ROMiyoo-qa017`, `2d5c3e14`): the QA-017 install draws **no decor at all**. Same binary, save, map and tick count: its own assets give no `decor:` line and a bare map, the owner install's assets give `decor: 19 types, 565 placements` and trees. The two `.rdec` sets differ by 6 bytes per decor type (QA-017 writes 14 B records, the binary reads 8 B), so the pair is mixed and every `.rdec` is silently rejected. `load_map_assets` now prints `decor: none for <map>` when that happens, because a bare map looked finished. Evidence: [device-content/2d5c3e14](playtest-results/2026-11-14-device-content/2d5c3e14/RESULTS.md).
- Screenshots for the README and the results figures are committed under `docs/media/` and `playtest-results/**/media/` (the blanket `*.png` ignore rule has explicit exceptions for those two paths).
- Editor/tooling: `.clangd` files and a forwarding `core.h` make the device tools and the archived evidence copies resolve the engine header without build flags; `tools/device/savetool.c` drops an unused `<stdlib.h>`.

## 2026-11-14 — Package closure gate, no EGL/GLES stubs, pinned SDK re-verified

- `build.sh package` no longer copies the prebuilt `libEGL.so` / `libGLESv2.so` into either app. Nothing `NEEDED`s `libGLESv2.so`, the firmware supplies hardware-backed EGL/GLES (`DEVICE_LIBS`, as recorded in the M0 notes), and the swiftshader stubs were 21 MiB each while shadowing the firmware copies on `LD_LIBRARY_PATH`. `ROMiyoo-playtest.zip` drops from 38,440,518 to 20,560,708 bytes.
- New `verify_package_closure` in `build.sh`: it walks the `NEEDED` list of every ELF it is about to ship and fails the package when a library is neither bundled nor a known firmware one. Before this, a shipped library's own dependencies were never checked (the prebuilt `libEGL.so` wanted `libstdc++.so.6`, which nothing declared or bundled).
- Pinned SDK rebuilt twice from the pins on `3dca86e`, in two fresh clones with empty prefixes: member-identical archives (141/141, 20/20, 23/23, 1/1, 13/13, 1/1), identical generated `SDL_config.h`/`SDL_revision.h`, byte-identical gate ELFs, and a reproducible ARM binary across two `build.sh arm` runs. Mini video + Mini audio only; every fallback driver `#undef`.
- Host suites green after the packaging change: 181 core checks, 63 content checks, 30 UI checks, 54 hostcheck blocks per compiler.
- `docs/sources.md` recorded the tarball names from before the upstream rename (`libsdl-org/SDL2_image` -> `SDL_image`): the old URL answers `404` with a 9-byte body, and the pin refused it before anything was built. The working URLs hash-match `toolchain/pins.sh`.
- Device, audio and physical checks: **NOT RUN** (the handheld was off the network). The OpenGL benchmark is the only binary that touches GL and has not been run against the firmware's EGL/GLES.

## 2026-11-14 — Warp fade, and checks for the placement bugs that survived

- The world now fades in from black after a map change, the way the client cuts: `FADE_MS` (280 ms) on the `SDL_GetTicks64` clock, drawn after the HUD and before the menu so the menu is not dimmed. The first frame of a new map is fully black, which also hides the frame between two maps that a warp used to show. Keeping it on `SDL_GetTicks64` rather than real time means the test harness can drive it.
- `build.sh content` grew a `B01 placement` group that pins the two bugs that survived every other check when they were only looked at by eye: decor whose foot anchor fell outside its own bitmap made `ro_rdec_parse` reject the whole map (Prontera silently drew 0 of its 165 types), and NPC sprites that were missing or had no frames drew a placeholder nobody noticed. It parses each `.rdec` with that map's own bounds, requires every type to have a bitmap and every map to have placements, and checks that each NPC has a sprite with frames, sits inside the map and has a walkable cell within the talk range `ro_npc_near` uses. The client warp portal sprite must parse with at least one frame too. Tampering one instance of `prt_fild08.rdec` to x=9999 fails the suite, so the check bites. 63 -> 76 content checks.
- The `ui` suite grew a `warp fade` check: the first frame after a warp must be measurably darker than the settled frame (0.00 against 0.64 mean luminance). 30 -> 31 UI checks.
- The warp portal sprite (`sprites/npc_portal`, `tools/ro_convert.py --actions 0`) is converted and staged again from `data/raw`, so warps draw the client's portal instead of the fallback glow that logged `missing or corrupt assets/sprites/npc_portal.rspr`.

## 2026-11-14 — Client UI chrome and crisp HUD text

- HUD and menu text now render with `TTF_RenderUTF8_Solid` at 13 px instead of blended at 12 px. The client draws its UI face as a 1-bit bitmap (Gulim through GDI), so blended glyphs left a grey fringe that read as blur over cobblestone, and the four-way black outline then thickened it further. Text keeps the client's white-on-black outline.
- The menu window is now the client's own nine-slice (`basic_interface\sysbox_comparison_*`: rounded tiles, white highlight, 1 px black rule, light blue body) instead of drawn rectangles, with a centred white title on the client's blue gloss bar and a 1 px dark shadow.
- Menu and shop lists sit on a white inset with the client's thin frame, an alternating row tint and tan selection; the footer key hints use the client's dark navy, and the Close key is the client's own `btn_close` bitmap (42x20, 닫기 baked in) with the drawn text button kept as the asset-free fallback.
- The shop window no longer repeats Zeny: the HUD already carries it and the row sat on the list panel's edge.
- `UI_CACHE` 12 -> 32. The nine-slice frame alone needs nine of the twelve slots, which had silently pushed the tab icons out of the cache, so the tabs fell back to plain rectangles.
- The chrome needs `assets/ui` staged (`./build.sh assets` after `tools/ro_ui.py`); without it every piece falls back to the drawn rectangles, so an asset-free build still has a usable menu. Host suites after the change: 181 core checks, 63 content checks, 30 UI checks, 54 hostcheck blocks (GCC and Clang).
- Device, audio and physical appearance: **NOT RUN** (the handheld was off the network for this round).

## 2026-11-13 — Shared host basis and the expanded candidate (PR #44)

Lands with [PR #44](https://github.com/YoshKoz/ro-miyoo/pull/44); `main` does not contain it before that merge. Its host-test delivery came via PR #41, which was closed in favour of this candidate.

- Added an asset-independent integration suite that drives the real `main`/SDL/UI/core/render/save path with generated fixtures: `bash tools/hostcheck.sh`, `engine/test_host_loop.c` and `engine/test_host_edges.c`. Only input and time are wrapped; after the synthetic start save no player, map, monster or inventory state is patched.
- Added fail-closed evidence gates with their own negative tests (`tools/check_host_loop.py`, `tools/check_host_edges.py`, `tools/test_host_evidence.py`, `tools/test_host_edges_evidence.py`). They reject a nonzero exit status, `BLOCKED`, a text value where a boolean belongs, a wrong schema or environment label, missing and duplicated checks and a truncated trace, and they keep working under `python -O`.
- Added the `standalone-host` workflow: core suite, full route, negative cases and UI edges. Evidence is uploaded even when the job fails.
- Fixed a false-green in the device shop test: Bash `read` strips a trailing field separator, so the `inv=|` expectation lost its marker and a non-empty inventory matched too. The rows now separate fields with `!`, and three host tests exercise the real reader and matcher.
- Repaired the device runner: SSH, driver, game and helper exit statuses are no longer swallowed, artifacts must be fresh and owned, the lock is only released after the process is proven gone, and a turned camera with no ground submissions can no longer pass. See [the hardening plan](docs/device-harness-hardening.md).
- Recorded the measurement for source commit `2537e74` under [the expanded-harness dossier](playtest-results/2026-11-13-expanded-harness/2537e74/RESULTS.md): 181 core checks, 50 harness tests plus fault matrix, 23+15 validator regressions, 22 continuous-route and 3 cold-reload checks, and 271 UI-edge checks over 48 processes per compiler (GCC 15.2.0, Clang 21.1.8).
- Added [the host basis description](docs/archive/standalone-host.md), [the reconciliation handoff](docs/archive/shared-host-reconciliation.md) and [an index of every pull request](docs/archive/pull-requests.md).
- Result labels stay strict: real converted content is NOT RUN (`build.sh content` exits 77 without assets), the asset-bound `ui` suite is NOT RUN here, and the larger device round has only a dry-run plan. No device, ARM, audio or visual claim follows from this candidate.

## 2026-11-13 — Interactive test observations

- Added the later device session to the [integration report](playtest-results/2026-11-12-integration/3caeda0/RESULTS.md): movement calibration, entering the Tool Dealer and returning to Onion.
- Confirmed build `3caeda0` using the installed binary, launcher and device logs.
- Kept M01–M06 incomplete. Unchecked controls, field combat, shop actions, complete save/reload comparison, audio and repeated launches remain listed individually.

## 2026-11-12 — Integrated game and tests

- Added the Prontera, nearby field and shop-interior slice, with map travel, converted scenery, monsters and items.
- Added the inventory and stats menu, NPC shops, buying and selling, map music and sound effects.
- Protected unreadable saves from being overwritten (`97adf68`).
- Added packaged-content and repeated-travel checks, a device checklist, and rotation of earlier session logs.
- Recorded automated results for candidate `3caeda0`: travel, combat and respawning, shops, stats, saving and repeated map loading passed. The 10-minute device run stayed near 59 fps after startup, using about 19.5 MiB of resident memory. Sound was not checked by listening.

## 2026-11-12 — Faster drawing

- Replaced the engine's GLES2 renderer with software drawing into a 16-bit image. SDL presents that image using the Miyoo's 2D blitter.
- Added drawing tests, software benchmarks, cached text and ground drawing, and timing information in the performance log.
- The earlier GL build measured 9.5 fps in the game, 3.16 fps in its sprite benchmark and 58 MB peak resident memory on the device.
- The software build tested for PR #8 averaged 48.1 fps during play, fell to 34 fps in a combat interval, and used 16.9 MB peak resident memory. See [that report](playtest-results/2026-11-12-pr8).
- These are separate builds and workloads. The newer integration result above does not replace the older measurements.

## 2026-11-12 — Stability and packaging

- Fixed invalid frees, leaks during failed loads, inventory stacking and truncated save values.
- Added bounds checks and regression tests for sprite and ground-file loading, plus placeholder graphics when assets are missing.
- Improved failed-startup handling, path movement and build-version reporting.
- Added configurable build paths, device benchmarks, dependency packaging, an Onion app zip and regular performance logs.

## 2026-11-11 — Initial engine and tools

- Added the ARM build setup and SDL libraries, then checked the generated ARM executables.
- Added sprite, animation, collision-map and ground converters, followed by real map and sprite loading.
- Added the first engine, GLES2 renderer, headless tests and Onion package.
- Added build instructions, architecture and review notes, dependency references and the GPL v3.0 license.
