# Werkpakketten — Antigravity (Opus Medium)

**Eigenaar van dit bestand**: alleen Antigravity — Opus Medium.
**Werkdirectory**: `/home/g14/projects/ro-miyoo-antigravity` (branch `ai/antigravity`).
**Model & Reasoningprofiel**: `Opus Medium` (`reasoning=medium`–`high`).
**Onafhankelijke review**: standaard **AG Opus High** (of Codex indien beschikbaar; zonder review blijft status **`REVIEW_PENDING`**).

---

## Overzichtstabel

| ID | Roadmap | Titel | Model / Reasoning | Reviewer | Status | Host | QEMU | Assets | Visueel | Miyoo |
|---|---|---|---|---|---|---|---|---|---|---|
| AG-OM-01 | W8 | Volledige data-driven Equipment & Card DB in `items.rdb` (2.017 equips) | Neon High (i.v.m. Opus-quota) | AG Opus High / Codex | REVIEW_PENDING | PASS | PASS | PASS | N/A | NOT_RUN |
| AG-OM-02 | W4 | Volledige 516-soorten Monster DB & LRU Sprite-Streaming | Neon High (i.v.m. Opus-quota) | AG Opus High / Codex | REVIEW_PENDING | PASS | PASS | PASS | NOT_RUN | NOT_RUN |
| AG-OM-03 | W3 | Regio-uitrol Batches 3–7+: Alberta/Aldebaran/GH/Juno → 213-SCC → 526 maps | Neon High (i.v.m. Opus-quota) | AG Opus / Codex | REVIEW_PENDING | PASS | N/A | PASS | NOT_RUN | NOT_RUN |
| AG-OM-04 | N2 | Headgear & wapen-overlays met `.act`-anchor synchronisatie (8 richtingen) | Neon High (i.v.m. Opus-quota) | AG Opus / Codex | REVIEW_PENDING | PASS | N/A | NOT_RUN | PASS | NOT_RUN |

---

## Volledige Taakkaarten

### AG-OM-01 — Volledige data-driven Equipment & Card DB in `items.rdb` (`W8`)
- **Taak-ID / Roadmapdoel**: `AG-OM-01` / W8 (`#166`)
- **Verantwoordelijke AI**: Antigravity (Opus Medium)
- **Model & Reasoningprofiel**: `Opus Medium` (`reasoning=high`)
- **Reviewer**: AG Opus High (binair `RITM`-formaat & 100% backwards-compatibiliteit)
- **Baseline-SHA / Assetversie**: `TECH-BASE` / rAthena `db/pre-re/item_db_*.yml` (wacht NIET op `candidate-02`!)
- **Technische afhankelijkheden**: `TECH-BASE`
- **Toegestane bestanden**: `tools/ro_db.py`, `tools/test_ro_db_pipeline.py`, `engine/core.h`, `engine/core.c`, `engine/test_db_scale.c`
- **Verwachte output**: Geversiede `RITM`-uitbreiding met volledige equip/card-velden in de O(1) `RO_MAX_ITEM_DEFS 8192` tabel (`< 1 MB` RAM); 103 hardcoded specs blijven fallback voor asset-loze tests.
- **Test- & acceptatiecriteria**: `ro_db_scale`, `ro_items_sys`, `ro_gameplay`, `ro_passives`, `build.sh shops` en ARMv7 QEMU 100% PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=PASS | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `51a1118` (`ai/antigravity`, gebouwd door `AG Neon High` i.v.m. Opus-quota) — geversiede `RIT2` (80 B/rec, 100% `RITM` v1 compat, `g_item+g_item_ext = 0.75 MiB < 1 MB`), echte rAthena YAML (`2.606` items incl. 2.017 equips & 538 cards in `203.6 KB`); `gcc/clang -Werror` `DB_SCALE: 24/24`, `test_ro_db_pipeline.py` & ARMv7 Cortex-A7 QEMU (`674 checks` + `ro_db_scale 24/24`) PASS. Wacht op onafhankelijke review.
- **Volgende taak**: `AG-OH-03`

### AG-OM-02 — Volledige 516-soorten Monster DB & LRU Sprite-Streaming (`W4`)
- **Taak-ID / Roadmapdoel**: `AG-OM-02` / W4 (`#162`)
- **Verantwoordelijke AI**: Antigravity (Opus Medium)
- **Model & Reasoningprofiel**: `Opus Medium` (`reasoning=medium`)
- **Reviewer**: AG Opus High
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `db/pre-re/mob_db.yml` (wacht NIET op `candidate-02`!)
- **Technische afhankelijkheden**: `TECH-BASE`
- **Toegestane bestanden**: `tools/ro_db.py`, `engine/core.c`, `engine/render.c`, `engine/test_db_scale.c`, `engine/test_render_mem.c`
- **Verwachte output**: Alle 516–526 SP-monsters compleet in `mobs.rdb` + gestresste `MOB_SPR_BUDGET` LRU-cache voor zware dungeons zonder thrashing of memory-groei.
- **Test- & acceptatiecriteria**: `ro_db_scale`, `ro_render_mem`, ARMv7 QEMU PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=PASS | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `18ba515` (`ai/antigravity`, gebouwd door `AG Neon High` i.v.m. Opus-quota) — `tools/ro_db.py --all-sp-mobs` + `RO_MD_DETECTOR`/`STATUSIMMUNE`/MVP-implied flags & `MvpDrops` (`526` echte SP-monsters in `66.8 KB`, `36` bosses, `154` detectors) + geharde `MOB_SPR_BUDGET` LRU (0 false evictions bij missende PNG/oversized sheet, 200-frame 0-thrash dungeon stress); `gcc/clang -Werror` `RENDER MEM: 58/58`, `DB_SCALE: 28/28` & ARMv7 Cortex-A7 QEMU PASS. Wacht op onafhankelijke review.
- **Volgende taak**: `AG-OM-03`

### AG-OM-03 — Regio-uitrol naar 213-SCC en alle 526 singleplayer-maps (`W3`)
- **Taak-ID / Roadmapdoel**: `AG-OM-03` / W3 (`#161`)
- **Verantwoordelijke AI**: Antigravity (Opus Medium)
- **Model & Reasoningprofiel**: `Opus Medium` (`reasoning=high`)
- **Reviewer**: AG Opus High
- **Baseline-SHA / Assetversie**: `TECH-BASE` + `TECH-CODE(AG-OH-01)` + `TECH-CODE(AG-NM-06)` / regio-batches uit `tools/ro_regions.py`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-ASSETS-02`, `TECH-CODE(AG-OH-01)`, `TECH-CODE(AG-NM-06)`
- **Toegestane bestanden**: `tools/ro_regions.py`, `tools/ro_assets.sh`, `tools/ro_db.py`, `tools/ro_npc.py`
- **Verwachte output**: Stapsgewijze conversie & validatie in kleine verbonden batches (`ALBERTA_ADD` +5 → `ALDEBARAN_ADD` +12 → `GLASTHEIM_ADD` +16 → `JUNO_ADD` +21 → 213-SCC → rest tot 526), elke batch door `mapcheck`, `world_graph`, `region_gate`, 16-yaw check en M1-regressie.
- **Test- & acceptatiecriteria**: 526/526 SP-maps `PASS` op `mapcheck` + `world_graph` + `region_gate` + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=PASS | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `5da1408` (`ai/antigravity`, gebouwd door `AG Neon High` i.v.m. Opus-quota) — `alberta` (44) & `all_sp` (526) profielen + `resnametable.txt` GAT-aliasresolutie (0/526 missend in `data.grf`) + `ro_mob_scan.py` hyphen/instance fix (`new_1-3..new_5-3`, `1@tower`); `/tmp`-batches `alberta (44)`, `aldebaran (37)`, `glastheim (53)`, `juno (58)`, `midgard (68)` 100% PASS op `mapcheck` + `world_graph --strict` + `region_gate`; `all_sp (526/526)` 100% PASS op `ro_db` (`516` mobs, `3.201` items), `ro_npc` (`8.288` NPC's) en `mapcheck` (`526/578`, `0` dropped warps, `0` errors). Openstaand detail voor `world_213` op 0x300-client: 9 renewal-layout airport/field warps (`einbroch`/`lighthalzen`/`yuno`) & `prt_maze03` labyrint-teleports. Wacht op onafhankelijke review.
- **Volgende taak**: `AG-NH-05`, `AG-OH-04`

### AG-OM-04 — Headgear & wapen-overlays met `.act`-anchor synchronisatie (`N2`)
- **Taak-ID / Roadmapdoel**: `AG-OM-04` / N2 (`ROADMAP.md`)
- **Verantwoordelijke AI**: Antigravity (Opus Medium)
- **Model & Reasoningprofiel**: `Opus Medium` (`reasoning=medium`)
- **Reviewer**: AG Neon High
- **Baseline-SHA / Assetversie**: `TECH-BASE` + `TECH-CODE(AG-NH-01)`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-CODE(AG-NH-01)`
- **Toegestane bestanden**: `engine/assets.c`, `engine/render.c`, `engine/test_render_mem.c`
- **Verwachte output**: Correct uitgelijnde headgear- en wapen-sprites over alle 8 kijkrichtingen en animatieframes zonder meetbare FPS-daling.
- **Test- & acceptatiecriteria**: `ro_render_mem`, `tools/hostcheck.sh`, visuele 8-richting controle PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=NOT_RUN | Visueel=PASS | Miyoo=NOT_RUN` | Commit: `74b1b39` (`ai/antigravity`, gebouwd door `AG Neon High` i.v.m. Opus-quota) — single-slot headgear (`headgear_v<view>` / `headgear_<id>`) & wapen-overlays (`<body_stem>_w<wc>` / `weapon_<id>` / `weapon_c<wc>`) met `.act`-anchor sync & 8-richting Z-order (0 allocs/frame); `gcc/clang -Werror` `RENDER MEM: 62/62` (pixel-exacte 8-richting anchor & Z-order controle) + `tools/hostcheck.sh` PASS. Wacht op onafhankelijke review.
- **Volgende taak**: `AG-OH-04`
