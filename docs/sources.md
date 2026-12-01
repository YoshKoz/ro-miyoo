# Sources

This page records the sources used for the build, game rules and file formats.
Some format references are still missing; those gaps are listed below.
See [BUILD.md](../BUILD.md) for current setup instructions.

## Current asset provenance (2026-12-01)

The local source GRF was hashed read-only; the existing adjacent checksum
sidecar matched:

- `data.grf` SHA-256:
  `04e7ed042187e35f28d3d8d1d583899e0f59ec738020590130736f6617edcfbc`
- Extractor identity:
  `extract-grf.mjs` SHA-256
  `380d7f002e9fca0ca3f2a95c1a1e967edffb38ca8362bd7428ea9b008a153926`.
  No tagged version was found; use the checksum as its identity until a
  versioned upstream source is established.
- rAthena checkout HEAD:
  `1ca3e7700939ea40120cb51a777f8681ba5e84ae`. Its working tree has local
  modifications, so it is **not** an accepted clean source input.
- Converter identity for the observed outputs: **unknown**. No output set is
  bound to an exact converter commit.

Three local converted-map candidates were inventoried without modifying them:
the active `data/conv/maps` set (14 maps, RDE3), the shared `conv/maps` set
(14 maps, RDE4), and the PR-derived set (25 maps, RDE4). Across overlapping
filenames, their checksums differ; the current accepted asset set is therefore
**BLOCKED**. The map corrections have not been adjudicated by content. The
separate G14 asset set was not accessible for this inventory. See
[`config/assets.lock.json`](../config/assets.lock.json); it must remain blocked
until source cleanliness, converter identity, outputs and corrections are
verified on both machines.

The historical format notes below describe supported formats, not proof that
the current local candidates are complete or mutually compatible.

## Toolchain / SDL2 family (M0)
- Historical Miyoo Mini Plus cross toolchain (GCC 8.3, different archive; current WSL GCC8.2.1 input below):
  prebuilt at `/opt/miyoomini-toolchain/` (tarball
  `C:\Development\Miyoo\toolchain\miyoomini-toolchain.tar.xz`, 278,961,424
  bytes). Compiler: `arm-linux-gnueabihf-gcc (GNU Toolchain for the A-profile
  Architecture 8.3-2019.03 (arm-rel-8.36)) 8.3.0`.
- SDL2 (Miyoo mini video/audio port): https://github.com/steward-fu/sdl2 @
  0631abc8e8916db6f9bc7e2afd0c22913d092a29 (2026-04-19). Mini drivers:
  `src/video/mini/SDL_video_mini.c`, `src/audio/mini/`.
- SDL2_image 2.8.1: https://github.com/libsdl-org/SDL2_image (tag 2.8.1).
  PNG decode via vendored stb_image (`SDL2IMAGE_BACKEND_STB=ON`).
- SDL2_mixer 2.6.3: https://github.com/libsdl-org/SDL2_mixer (tag 2.6.3).
  MP3 via vendored dr_mp3 (`SDL2MIXER_MP3_DRMP3`), OGG Vorbis via vendored
  stb_vorbis (`SDL2MIXER_VORBIS=STB`).
- SDL2_ttf 2.20.2: https://github.com/libsdl-org/SDL2_ttf (tag 2.20.2).
  Freetype (system, from sysroot). harfbuzz OFF.
- json-c 0.15: https://github.com/json-c/json-c (static; required by SDL2).
- MI GFX SDK shared libs: `steward/mini/lib/` (libmi_gfx.so, libmi_sys.so,
  libmi_common.so, libmi_ao.so, libshmvar.so, libssgfx.so).
- EGL/GLES libraries used by the Miyoo SDL build and older GL benchmark: `steward/prebuilt/640x480/`
  (libEGL.so, libGLESv2.so — SwiftShader, 21.7 MB in the original setup).
  The current engine draws in software; these libraries remain build/package dependencies.
- Derived target backend names of the pinned port: video `Mini` (`src/video/mini/SDL_video_mini.c`),
  audio `Miyoo Mini` (`src/audio/mini/SDL_audio_mini.c`). SDL2 matches a requested driver case-insensitively but
  requires the same length, so `SDL_AUDIODRIVER=mini` does not select the Miyoo audio driver. Read the opened driver
  back (`SDL_GetCurrentVideoDriver()`) instead of trusting an environment variable or a shipped file.
- Build inputs are pinned in `toolchain/pins.sh` and checked before every build; the generated `SDL_config.h` must
  enable `SDL_VIDEO_DRIVER_MINI`/`SDL_AUDIO_DRIVER_MINI` and no fallback driver, or the build refuses. A
  `.a` archive sha256 is **not** a reproducibility test for this family (per-member mtimes): compare the extracted
  members or the linked ELF. Evidence: the PKG-007 host build.

## Current WSL SDK installation (20 November 2026)

- Official upstream instructions at steward-fu/sdl2 commit
  `0631abc8e8916db6f9bc7e2afd0c22913d092a29` name
  https://github.com/steward-fu/website/releases/download/miyoo-mini/mini_toolchain-v1.0.tar.gz.
  GitHub asset ID 213339579, 750803758 bytes, observed SHA-256
  `8addff71be4b015a4e1aef51e43635e50978d558a1675f5b1664124e8437d071`.
  No publisher digest/signature exists in this asset's metadata; this is a
  project pin of the officially retrieved bytes, not independent authentication.
- Actual compiler: GCC **8.2.1 20180802**, arm-rel-8.23. Backend SHA-256
  `e88f7befa1849b8636281fd986eb472365bc7af863f01154f30b2e75c16dd25b`.
  This is the compiler family from the accepted PKG-007 Linux build, not the
  separate historical GCC8.3/278MB archive above.
- User prefix `/home/g14-user1/toolchains/ro-miyoo/20261120`; active paths are
  exported by its env.sh, with final SDL build in sdlc-final. Known absolute SDK
  links are relocated internally; explicit compiler/sysroot/BFD wrappers avoid
  vendor /opt assumptions. Original SDK download and diagnostic variants retained.
- SDL source/json-c commits and three tarball hashes remain unchanged from
  toolchain/pins.sh. Full lock, deterministic bootstrap and offline refusal tests
  are toolchain/miyoo-sdk-lock.json, setup-wsl.sh/setup_wsl.py and test_setup_wsl.py.
  Build-specific manifest and raw logs belong in the PKG-034 evidence dossier.

## Game rules / formulas (pre-renewal, ported 2026-11-12)
rAthena (GPL-3) @ `1ca3e77009` (master, 2026-11-10), pre-renewal paths. Each row is implemented in `engine/core.c`
and pinned by `engine/test_gameplay.c` (`rules_tests`, expected values computed by hand from these sources).

| What | Source |
|---|---|
| Base exp per level (Novice, 1..99) | `db/pre-re/job_exp.yml`, `BaseExp` of the first block (Novice shares it with the other first classes) |
| Max HP: `(35 + floor(5*lv)) * (1 + VIT/100)` | `src/map/pc.cpp` `JobDatabase::calc_basehp` (Novice defaults HpIncrease 500, HpFactor 0 from the header of `db/pre-re/job_stats.yml`); `src/map/status.cpp` `status_calc_maxhp_pc` |
| Max SP: `(10 + lv) * (1 + INT/100)` | `calc_basesp`, `status_calc_maxsp_pc` (SpIncrease 100) |
| batk: `STR + (STR/10)^2 + DEX/5 + LUK/5` | `src/map/status.cpp` `status_base_atk` (non-RENEWAL branch, BL_PC) |
| hit = lv + DEX, flee = lv + AGI, soft DEF = VIT, crit = 10 + LUK*10/3, perfect flee = LUK + 10 | `status_calc_misc`, `#else` (pre-renewal) branch |
| Hit rate `80 + hit - flee`, clamp 5..100; a crit always hits; crit chance = cri - target LUK*2 (per 1000) | `src/map/battle.cpp` `is_attack_hitting`, `is_attack_critical`, `min_hitrate`/`max_hitrate` in the config table |
| Weapon damage: min = `DEX*(80+20*weapon_lv)/100` capped at max, crit = max | `battle.cpp` `battle_calc_base_damage` (PC branch) |
| Defence: `dmg*(100-DEF)/100 - vit_def`; player vit_def `0.3V + rnd(0, V^2/150 - 0.3V - 1) + 0.5V`, mob vit_def `V + rnd % (V/20)^2` | `battle.cpp` `battle_calc_defense` (non-RENEWAL) |
| Only players crit / have batk / perfect flee | `conf/battle/battle.conf`: `enable_critical: 17`, `enable_baseatk: 0x9`, `enable_perfect_flee: 1` |
| Knife: ATK 17, weapon level 1, dagger (no size penalty) | `db/pre-re/item_db_equip.yml` id 1201; `db/pre-re/size_fix.yml` has no Dagger row (all 100) |
| Poring / Fabre / Lunatic stats | `db/pre-re/mob_db.yml` ids 1002 (Poring), 1007 (Fabre), 1063 (Lunatic) (Level, Hp, Attack, Attack2, Defense, Agi/Vit/Dex/Luk, BaseExp) |
| Monster stats, speeds, ranges, drop tables (all mobs of the converted maps) | `db/pre-re/mob_db.yml` via `tools/ro_db.py` -> `mobs.rdb` (Level, Hp, Attack/Attack2, Defense, MagicDefense, stats, BaseExp/JobExp, WalkSpeed, AttackDelay, AttackRange, SkillRange, ChaseRange, Drops) |
| Monster AI: `Ai` code -> mode bits; only `Aggressive` (0x4) mobs start a fight, others chase after a hit; no `CanMove` (0x1) = stationary (Pupa), no `CanAttack` (0x80) = never attacks | `src/map/mob.hpp` `MONSTER_TYPE_xx`, `src/common/mmo.hpp` `e_mode` |
| Drops: each table entry rolls `Rate`/10000 on death; no zeny drops | `mob_db.yml` `Drops`; rAthena `mob_dead` (official rates, no battle_config modifiers) |
| Items: names, `Type`, `Buy`, `Weight`, heal ranges from `itemheal rand(a,b),c` | `db/pre-re/item_db_usable.yml`, `item_db_etc.yml`, `item_db_equip.yml` |
| Spawns (prt_fild08: Poring 70, Lunatic 40, Pupa 20, Drops 10) and respawn delays (minimum 5 s here) | `npc/pre-re/mobs/fields/prontera.txt` |
| Warps prontera (156,22) <-> prt_fild08 (170,378), `x +- xs, y +- ys` areas | `npc/warps/cities/prontera.txt`, `npc/pre-re/warps/fields/prontera_fild.txt` |
| Start and respawn point `prontera,156,191` & Kafra respawn service (`ro_kafra_use`) | `conf/char_athena.conf` `start_point` default; `npc/kafras/functions_kafras.txt` |
| Map BGM | client `data/mp3nametable.txt` (`<map>.rsw#bgm\\NN.mp3#`) |
| Job HP/SP tables across all 21 pre-renewal jobs (`Novice`, 6 first classes, 6 `2-1` classes, 7 `2-2` classes, `Super Novice`) | `db/pre-re/job_stats.yml` (`HpFactor`, `HpIncrease`, `SpIncrease`, `MaxWeight`) & `src/map/pc.cpp` `JobDatabase::calc_basehp` / `calc_basesp` (`engine/ro_jobs.c`) |
| Cumulative Job Level stat bonuses (`JLv 1..50`, `JLv 1..99` for `Super Novice`) across all 21 pre-renewal jobs | `db/pre-re/job_stats.yml` `BonusStats` (`engine/ro_jobs.c` `ro_job_bonus_stats`, applied in `ro_recalc_stats`) |
| Job EXP tables (Novice `JLv 1..10`, First Class `JLv 1..50`, Second Class `JLv 1..50`) & Job Change gates (`JLv 10` / `JLv 40` / `Lv 45` for `Super Novice`) | `db/pre-re/job_exp.yml` (`ro_job_exp_next`, `ro_job_can_advance`, `ro_job_change`) |
| MATK (`INT + (INT/7)^2 .. INT + (INT/5)^2`, `+15%` with Rod/Staff) & soft MDEF (`INT + VIT/2`) | `src/map/status.cpp` `status_base_matk_min` / `status_base_matk_max`, `status_calc_misc` (`ro_recalc_stats`) |
| 10×10 Level-1 Elemental Attribute Table (`Neutral`, `Water`, `Earth`, `Fire`, `Wind`, `Poison`, `Holy`, `Shadow`, `Ghost`, `Undead`), Monster Elements & Races | `db/pre-re/attr_fix.yml` (`Level: 1`), `db/pre-re/mob_db.yml` `Element` & `Race` (`ro_ele_mod`, `ro_mon_element`, `ro_mon_race`) |
| Class skills (`Bash` (`8/15 SP`, `130..400%` ATK, `+5..+50` HIT; a class without the skill keeps the legacy `160%`/`+25` baseline, which is Lv 2/Lv 5, so advancement starts at Lv 5 and never lowers it), `Sword Mastery` (`+4..+40`, the skill's own maximum, kept across a job change), `Magnum Break`, `Endure`, `Two-Hand Quicken`, `Bowling Bash`, `Pierce`, `Auto Guard`, `Holy Cross`, `Fire/Cold/Lightning Bolt`, `Jupitel Thunder`, `Storm Gust`, `Heal`, `Blessing`, `Increase AGI`, `Kyrie Eleison`, `Magnificat`, `Asura Strike`, `Double Strafe`, `Blitz Beat`, `Double Attack`, `Improve Dodge`, `Envenom`, `Sonic Blow`, `Backstab`, `Discount`, `Overcharge`, `Mammonite`, `Adrenaline Rush`) | `db/pre-re/skill_db.yml`, `src/map/skill.cpp`, `src/map/battle.cpp`, `src/map/status.cpp` |
| Equipment slots (`Weapon`, `Armor`, `Shield`, `Headgear`, `Garment`, `Footgear`, `Accessory`), accessory stat bonuses (`+2` stat / `+10 MaxSP`), job equip masks & 2H-weapon vs. Shield mutual exclusion | `db/pre-re/item_db_equip.yml` (`Jobs`, `Locations`, `WeaponLevel`, `Attack`, `Defense`, `Weight`, `Script`) (`EQUIP_SPECS`, `ro_item_stat_bonus` in `engine/core.c`) |
| Weapon size modifiers (`Small` / `Medium` / `Large` across all 15 weapon classes: Dagger, 1H/2H Sword, 1H/2H Spear, Axe, Rod, Bow, Katar, Mace, Book, Knuckle, Instrument, Whip) | `db/pre-re/size_fix.yml` & `db/pre-re/mob_db.yml` `Size` (`ro_mon_size`, `ro_weapon_size_mod` in `engine/core.c`) |
| Equipment Refinement (`+1..+10` weapon ATK `+2/+3/+5/+7`, over-upgrade bonus above `+7/+6/+5/+4`, armor DEF `(refine*2+1)/3`, Hollgrehenn success table) | `db/pre-re/refine.yml`, `npc/merchants/refine.txt` (`ro_refine_weapon_atk`, `ro_refine_overupgrade_max`, `ro_refine_armor_def`, `ro_refine_success_rate`, `ro_refine_equip`) |
| Monster Card Compounding (`Poring`, `Fabre`, `Pupa`, `Lunatic`, `Rocker`, `Spore`, `Thief Bug`, `Andre`, `Hydra`, `Skeleton Worker` cards) | `db/pre-re/item_db_etc.yml` (`ro_compound_card`, `ro_mon_card_id`, `ro_recalc_stats`, `ro_player_hit`) |
| Usable items (`Fly Wing`, `Butterfly Wing`, `Concentration`/`Awakening`/`Berserk` Potions, `Blue`/`Green` Potions, `Royal Jelly`, `Yggdrasil Berry`/`Seed`), Status Ailments (`Poison`, `Stun`, `Blind`, `Curse`) & Sitting (`2x` regen speed) | `db/pre-re/item_db_usable.yml`, `src/map/status.cpp` (`ro_use_item`, `ro_toggle_sit`, `ro_tick`) |
| Kafra Storage (`32` weight-free slots), Kafra Teleport Service, Looter Monster AI (`RO_MD_LOOTER`), and MVP Boss EXP bonus (`+50%`) | `npc/kafras/functions_kafras.txt`, `src/map/mob.cpp` (`ro_storage_put`, `ro_storage_take`, `ro_kafra_warp`, `ro_mon_is_boss`) |
| Carrying capacity (`MaxWeight = BaseJobWeight + STR * 300` in `0.1` units) & `>= 50%` regen pause / `>= 90%` attack & pickup block | `db/pre-re/job_stats.yml` `MaxWeight`, `src/map/status.cpp` `status_calc_weight` (`ro_job_max_weight`, `ro_player_weight`, `ro_tick`) |

Not ported: elemental levels 2..4 (`attr_fix.yml` levels above 1), monster active cast skills, assist mobs. Starting stats
(10 each) and the A* chase are this game's, not RO's. The mob "Luk"-based crit in the old code is gone: RO mobs do not crit.

## Missing format references
The converters support GRF v0x200/0x300 and SPR/ACT, RSW/GND/GAT files, but this
page does not yet record a complete reference for each format. Some converter
comments refer to roBrowser. Exact source links and revisions still need to be added.

## Map decor (tools/ro_decor.py)
- RSM (GRSM v1.4) layout, as parsed by `tools/ro_decor.py`: header (anim length, shade type, alpha byte, 16 reserved),
  40-byte texture names, then per node: names, texture ids, 3x3 offset matrix + offset, pos, rotation axis/angle,
  scale, vertices, texcoords (colour u32 + u, v), faces (3 vertex ids, 3 texcoord ids, texture id, two-sided,
  smooth group), then rotation keyframes (position keyframes only from RSM 1.5, as in roBrowser's Model.js; reading
  them for 1.4 misaligned every multi-node model). Checked by parsing the 7 nature models of prt_fild08 to their last
  byte, and the multi-node buildings of prontera (clock tower, tool shop, trading post).
- RSW v2.1 model records of the 0x300 client are 252 bytes: type i, name[40], anim type i, speed f, block i,
  file[80], node[80], pos/rot/scale 3f each. The public spec says 40-byte names; this client does not.
  Found by dumping a record; 570 models parse and match the manifest. Not independently confirmed beyond this map.
- RSW -> GAT cell: `gat_x = gnd_w + x/5`, `gat_y = gnd_h - z/5`. Verified: of the 8 sign/axis-order variants only this
  one puts tree centres on dark lightmap cells (mean luminance 165 vs 226 map-wide).

## Host closure scope — 20 November 2026 (CBT-009)

The pinned references above remain the source ledger; this pass does not claim a fresh independent upstream audit. Current coverage: EXP/HP/SP/ATK/HIT/FLEE/DEF/crit and damage in `test_gameplay.c:rules_tests`; class HP/SP/bonuses in `test_jobs.c`; skill/equipment/size/ASPD/weight and 2-2 paths in gameplay/regression suites; leveling and Novice→Knight/save soak in gameplay; death/respawn and travel in `test_content.c`; caps and 21-job endpoint/buff matrix in new `test_rule_bounds.c` (504 states, 3,087 checks). Zero/maximum legal gameplay inputs are covered, not arbitrary hostile INT_MAX attributes outside the validated save domain.

Explicit deviations/deferred scope: no death EXP penalty in this offline game (content A03 tests preservation); only level-1 elemental table; no monster active-cast/assist system; starting stats and pathfinding are this game's; current skills auto-scale rather than a player-allocated skill tree. These are not silently described as full rAthena parity. Physical balance/feel remains owner testing.
