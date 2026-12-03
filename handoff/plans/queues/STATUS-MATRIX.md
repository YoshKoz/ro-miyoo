# RO-Miyoo — 6-Laags Subsysteem-Inventarisatie (Actuele Stand 2026-12-01)

**Geverifieerd op**:
- `ro-miyoo-antigravity` (`ai/antigravity` @ `8111cac`)
- `ro-miyoo-codex` (`ai/codex` @ `0bde33a`, + ongecommitte `M AGENTS.md`)
- `ro-miyoo-local` (`main` @ `9502d00`, merge-base)
- Gedeelde immutable assetset: `/home/g14/ro-miyoo-shared/versions/g14-25map-candidate-01-with-bgm/assets`

> **Regel**: Geen enkele AI mag een "geïmplementeerd" of "host PASS"-item als "bewezen op Miyoo" rapporteren. Controleer deze matrix vóór je nieuw werk start om dubbel werk (zoals bestaande `tools/ro_regions.py` of `tools/ro_local_ai_review_gate.py`) te voorkomen.

---

## 1. Kaartenaantallen eenduidig verklaard

| Aantal | Exacte betekenis | Bron |
|---:|---|---|
| **1.265** | Alle kaarten genoemd in rAthena `conf/maps_athena.conf` | `catalog/world.json` |
| **578** | Kaarten met echte content (warps/spawns/shops/NPC's) in pre-renewal rAthena | `catalog/world.json` (`totals.maps_content`) |
| **526** | **Singleplayer einddoel** = `578 - 52` multiplayer-kaarten (WoE `_cas*`, `nguild_*`, `pvp_*`, `gld_dun*`, `arena_room`, `prt_are_in`, `n_castle`) | `tools/progress_card.py` (`MULTI`), `tools/ro_regions.py` |
| **213** | Sterk verbonden Prontera-SCC over 13 steden via statische warps (0 eenrichtings-traps) | `tools/ro_regions.py` (`prontera_world_scc`) |
| **25** | Daadwerkelijk geconverteerd & aanwezig in gedeelde kandidaatset `g14-25map-candidate-01-with-bgm` | `assets/maps/*.rmap` |

---

## 2. 6-Laags Matrix per Subsysteem

| Subsysteem | 1. Brondata (pre-re rAthena / GRF) | 2. Geconverteerd & beschikbaar (G14) | 3. Geïmplementeerd in engine | 4. Functioneel getest (Host + ARMv7 QEMU) | 5. Getest met echte assets (25-map set) | 6. Gevalideerd op fysieke Miyoo Mini Plus |
|---|---|---|---|---|---|---|
| **Kaarten & Warps** | 526 SP-maps, ~2.681 SP-warps (`catalog/world.json`) | 25 maps (`rmap/rinfo/rgnd/rdec/rnpc`), 220 interne + 31 externe warps | 1-map streaming, warp-laadpad, 16-staps camera, `tools/ro_regions.py` | **PASS** (`ro_test`, `ro_regress`, `test_ro_regions.py`, QEMU) | **PASS** op 25 maps (`mapcheck`, `world_graph`, `region_gate`, `route` 31/31) | **NOT_RUN** op huidige code (hist. 3-map run 2026-11-13) |
| **Decor & Opslag (W2)** | Alle RSM-meshes in `data.grf` | 25 maps = **706,83 MiB** in **26.051 losse bestanden** (91% van 777,8 MiB) | RDE4 8/16-view render + 6 MiB `DECOR_BUDGET` LRU | **PASS** (`test_decor_views`, `test_render_mem`) | **PASS** op 25 maps; **op 526 maps onhoudbaar (~15 GB / >500k files)** | **NOT_RUN** |
| **Jobs (39 klassen)** | 39 SP pre-re jobs (`ro_jobs.h`) | N.v.t. (regels in C) | **39/39** jobs: HP/SP/job-bonussen, advancement, rebirth (+25% HP/SP), passives | **PASS** (`ro_jobs` 152, `ro_rule_bounds` 5.715, `ro_passives` 38, QEMU) | **DEELS** (Swordman/Jobhall getest; niet alle 39 via echte map-quests) | **NOT_RUN** |
| **Actieve Skills** | 453 entries in `skill_tree.yml` (incl. passives/party/WoE) | N.v.t. | **64** `RO_SKILL_*` (`62 ro_cast_*`), **geen skill-point tree UI** (auto-scaling op JLv) | **PASS** (`ro_skills` 203/203) | **DEELS** (combat/bash/route getest; niet alle 64 op echte mobs) | **NOT_RUN** |
| **Passieve Skills** | Alle 39 klassen passives | N.v.t. | **Volledig** over alle 39 jobfamilies (`8111cac`): masteries, racial, Faith, Dodge, Learning Potion, Discount/Overcharge | **PASS** (`ro_passives` 38/38 host + ARMv7 QEMU) | **DEELS** (Shop-prijzen & combat geverifieerd in unit/UI-tests; E2E nog open) | **NOT_RUN** |
| **Monsters & AI** | 516–526 SP-soorten (1.004 in `mob_db.yml`) | 57 soorten in `mobs.rdb`, 51 `.rspr` sprites in 25-map set | Engine schaalt tot 1.024 (`test_db_scale`), basis-AI + MVP-combat; mob-skills beperkt | **PASS** (`ro_monsters`, `ro_mvp_combat`, `ro_db_scale`) | **DEELS** (25-map spawns geladen; nog geen volledige `MOB-01` audit) | **NOT_RUN** |
| **Items, Equips, Cards, Pets** | 6.169 pre-re items (2.017 equip, 1.905 usable, 2.247 etc) | 377 items in `items.rdb`, 374 iconen | Engine schaalt tot 8.192; **maar slechts 103 hardcoded `EQUIP_SPECS`**, 20 cards, 8 pets, crafting, refine | **PASS** (`ro_items_sys` 38/38, `ro_db_scale`, `ro_gameplay`) | **DEELS** (Tool Dealer / route / shops PASS; geen data-driven equips) | **NOT_RUN** |
| **NPC Scripts & Quests** | 8.615 SP-NPC's (2.777 quests) over 526 maps | 25 `.rnpc` bestanden (313 script-NPC's op 17 maps) | **112 VM-commando's** (`25029d1`) + `RO_OP_UNSUP`-dispatch | **PASS** (`test_ro_npc.py` 18/18, `ro_npcvm`) | **N01 PASS (311/313 uitgelopen, 2 `mercenary_get_faith`, 0 stuck)**; **9 B01-fails** in oude `candidate-01` | **NOT_RUN** |
| **Speler- & Loot-Sprites** | 39 job-lichamen + headgear + loot in `data.grf` | Alleen `novice_m_body` + `novice_m_head` + paletten | `render.c:99` laadt **alleen Novice body/head**; nog geen job-bodies / ground-loot iconen | **PASS** (`ro_render_mem` 45/45, `hostcheck`) | **DEELS** (25/25 maps renderen als Novice) | **NOT_RUN** |
| **Audio (BGM & SFX)** | ~150+ unieke BGM-tracks + WAV SFX | **15** BGM's in 25-map set (van **208** lokale MP3's in `BGM/`), **92** `.wav` | `audio.c` (110 LOC), BGM-wissel per map + basis SFX | **PASS** (compile/init host) | **DEELS** (15 BGM's aanwezig, nog niet gemapt voor alle 526 maps) | **NOT_RUN** |
| **Savegame (v9)** | N.v.t. | N.v.t. | v9 atomische save (v4–v9 compatibel, NPC-vars, refine, cards, pets, storage) | **PASS** (`ro_test`, `ro_regress` incl. 4.000 fuzz-saves, QEMU) | **PASS** (`route` & `shops` cold save/reload) | **NOT_RUN** |
| **Lokale AI Review Gate** | N.v.t. | Swift 1.5 27B IQ3_S-MTP + Gemma4 e4b lokaal op G14 | `tools/ro_local_ai_review_gate.py` actief op `ai/codex` (`0bde33a`) | **PASS** (`test_ro_local_ai_review_gate.py` op `ai/codex`) | N.v.t. | N.v.t. |
