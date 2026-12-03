# Werkpakketten — Antigravity (Neon Medium)

**Eigenaar van dit bestand**: alleen Antigravity — Neon Medium.
**Werkdirectory**: `/home/g14/projects/ro-miyoo-antigravity` (branch `ai/antigravity`).
**Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`).
**Onafhankelijke review**: standaard **AG Neon High** (of Codex wanneer beschikbaar). Zonder afgeronde review blijft status eerlijk **`REVIEW_PENDING`** — nooit onterecht `DONE`!
**Technische startregel**: asset-loze taken vereisen alleen `TECH-BASE` (gecontroleerde integratie-SHA) en wachten **niet** op `candidate-02` of geparkeerde `CDX-*` taken.

---

## Overzichtstabel

| ID | Roadmap | Titel | Model / Reasoning | Reviewer | Status | Host | QEMU | Assets | Visueel | Miyoo |
|---|---|---|---|---|---|---|---|---|---|---|
| AG-NM-01 | M1 | Complete Prontera E2E gameplaylus-regressietest (met refine & quest) | Neon Medium (`medium`) | AG Neon High (of Codex) | DONE | PASS | N/A | PASS | N/A | NOT_RUN |
| AG-NM-02 | W3/Audio | Volledige BGM-mapping voor 526 maps uit 208 lokale MP3's | Neon Medium (`medium`) | AG Neon High | DONE | PASS | N/A | PASS | N/A | NOT_RUN |
| AG-NM-03 | W8 | Monster Cards uitbreiden van 20 → top 80 pre-renewal kaarten | Neon Medium (`medium`) | AG Neon High | DONE | PASS | PASS | N/A | N/A | NOT_RUN |
| AG-NM-04 | N1/UI | Gameplay HUD/UI: Quest-log (`__quest`), buff-timers & warp-kompas | Neon Medium (`medium`) | AG Neon High | DONE | PASS | PASS | N/A | NOT_RUN | NOT_RUN |
| AG-NM-05 | N2 | Ground-loot echte item-iconen & label bij naderen | Neon Medium (`medium`) | AG Neon High | DONE | PASS | N/A | N/A | NOT_RUN | NOT_RUN |
| AG-NM-06 | W3 | Regio-batches 1 & 2: `GEFFEN_ADD` (+12) & `PAYON_ADD` (+14) conversie | Neon Medium (`medium`) | AG Neon High (vervanger Opus Medium) | DONE | PASS | N/A | PASS | NOT_RUN | NOT_RUN |
| AG-NM-07 | Audio | SFX-dekking uitbreiden (level-up, job, refine, card, warp, skills) | Neon Medium (`medium`) | AG Neon High | DONE | PASS | PASS | N/A | N/A | NOT_RUN |

---

## Volledige Taakkaarten

### AG-NM-01 — Complete Prontera E2E gameplaylus-regressietest (Mijlpaal M1)
- **Taak-ID / Roadmapdoel**: `AG-NM-01` / Mijlpaal M1 — Complete speelbare gameplaylus
- **Verantwoordelijke AI**: Antigravity (Neon Medium)
- **Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`)
- **Reviewer**: AG Neon High (of Codex indien beschikbaar; zonder review → `REVIEW_PENDING`)
- **Baseline-SHA / Assetversie**: `TECH-BASE` / testbaar vanaf `g14-25map-candidate-01-with-bgm`, eindvalidatie op `TECH-ASSETS-02` (`g14-25map-candidate-02`)
- **Technische afhankelijkheden**: `TECH-BASE` (voor eindvalidatie op 0 B01-fouten: `TECH-ASSETS-02`)
- **Toegestane bestanden**: `engine/test_route.c`, `build.sh`
- **Verwachte output**: Volledige aaneengesloten keten op echte assets: **Prontera → `prt_fild08` → monster doden → EXP + loot → terug naar Prontera/`prt_in` → verkopen → equipment + Hollgrehenn refine → echte NPC-quest → v9 save → koude herstart → correct verder spelen**.
- **Test- & acceptatiecriteria**: `gcc/clang -Werror`, `build.sh route` 100% PASS op echte assets (in `/tmp`) + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=PASS | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `b59ef34` (`ai/antigravity`) — M1 E2E loop incl. refine +1, `__quest`, koude v9 reload & vervolg-tick; `gcc/clang -Werror` `ROUTE (fixture): 40/40`, `ROUTE (real-prontera): 35/35` op `candidate-01-with-bgm`. Review `AG Neon High`: APPROVED (optionele her-run op `candidate-02` zodra beschikbaar).
- **Volgende taak**: Gebruik als M1-gate voor alle regio-batches

### AG-NM-02 — Volledige BGM-mapping voor alle 526 maps
- **Taak-ID / Roadmapdoel**: `AG-NM-02` / W3 Audio
- **Verantwoordelijke AI**: Antigravity (Neon Medium)
- **Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`)
- **Reviewer**: AG Neon High
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `BGM/` (208 lokale MP3's, read-only)
- **Technische afhankelijkheden**: `TECH-BASE` (optioneel gevoed door `LOC-04`; wacht NIET op `candidate-02`)
- **Toegestane bestanden**: `tools/ro_assets.sh`, `tools/ro_world.py`, bijbehorende unit-test
- **Verwachte output**: Automatische dedupliceerde BGM-koppeling via `mp3nametable.txt` / `.rinfo` voor elke regio-batch.
- **Test- & acceptatiecriteria**: Converter-unittests PASS; 100% dekking op 25-map set + exact rapport voor 526 maps + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=PASS | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `ad5f541` (`ai/antigravity`) — `parse_mp3nametable`, `bgm_report`, fallbacks & case-insensitive deduplicatie in `ro_assets.sh`; `test_ro_world.py` 10/10 PASS; echte `--bgm-report` op 567 SP-maps tegen 208 lokale MP3's: `567/567 mapped, 126 unieke MP3's, 0 unmapped, 0 missing`. Review `AG Neon High`: APPROVED.
- **Volgende taak**: `AG-NM-06`

### AG-NM-03 — Top 80 pre-renewal Monster Cards
- **Taak-ID / Roadmapdoel**: `AG-NM-03` / W8 (`#166`)
- **Verantwoordelijke AI**: Antigravity (Neon Medium)
- **Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`)
- **Reviewer**: AG Neon High
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A` (geen asset-afhankelijkheid!)
- **Technische afhankelijkheden**: `TECH-BASE`
- **Toegestane bestanden**: `engine/core.h`, `engine/core.c`, `engine/test_items_systems.c`
- **Verwachte output**: Uitbreiding van 20 naar 80 klassieke pre-renewal kaarten met 100% v9 save/reload-behoud.
- **Test- & acceptatiecriteria**: `gcc/clang -Werror`, `ro_items_sys`, ARMv7 QEMU PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `4b7a186` + review-fix `13d94de` (`ai/antigravity`) — data-gedreven `CARD_TABLE[80]` (54 exacte rAthena ID's + 6 botsingsveilige + 20 legacy, 0 dubbele `mob_id`'s, 100% v9 save-compat); `gcc/clang -Werror` `ITEMS_SYS: 46/46` + ARMv7 Cortex-A7 QEMU `ro_items_sys` `46/46` PASS. Review `AG Neon High`: APPROVED.
- **Volgende taak**: `AG-OM-01`

### AG-NM-04 — Gameplay HUD/UI polish (Quest-log, Buff-timers, Warp-kompas)
- **Taak-ID / Roadmapdoel**: `AG-NM-04` / N1 & W6 UI
- **Verantwoordelijke AI**: Antigravity (Neon Medium)
- **Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`)
- **Reviewer**: AG Neon High
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A` (geen asset-afhankelijkheid!)
- **Technische afhankelijkheden**: `TECH-BASE`
- **Toegestane bestanden**: `engine/ui.h`, `engine/ui.c`, `engine/test_ui_windows.c`
- **Verwachte output**: Overzichtelijke weergave van `__quest` VM-quests, resterende buff-timers in HUD, en subtiele warp-richting op grote fields (0 heap-allocaties in render-loop!).
- **Test- & acceptatiecriteria**: `ro_uiwin` + `tools/hostcheck.sh` + ARMv7 QEMU PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `eb8ad72` + `c8159d2` + review-fix `13d94de` (`ai/antigravity`) — `Quests`-tab (`__quest`, vóór `Skills`), HUD buff-timers & warp-kompas met exacte `ro_text_width()`-pills (0 heap-allocs); `gcc/clang -Werror` `UI: 37/37`, `SKILLS: 256/256`, `tools/hostcheck.sh` + ARMv7 Cortex-A7 QEMU `ro_uiwin` `37/37` PASS. Review `AG Neon High`: APPROVED.
- **Volgende taak**: `AG-NM-05`

### AG-NM-05 — Ground-loot echte item-iconen & label (`N2` deel 1)
- **Taak-ID / Roadmapdoel**: `AG-NM-05` / N2 (`ROADMAP.md`)
- **Verantwoordelijke AI**: Antigravity (Neon Medium)
- **Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`)
- **Reviewer**: AG Neon High
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `assets/icons/` (aanwezig in `candidate-01-with-bgm` en `candidate-02`)
- **Technische afhankelijkheden**: `TECH-BASE`
- **Toegestane bestanden**: `engine/render.c`, `engine/test_render_mem.c`
- **Verwachte output**: Gevallen loot tekent echte `assets/icons/` iconen via `ICON_CACHE` LRU + itemnaam bij naderen.
- **Test- & acceptatiecriteria**: `ro_render_mem` + `tools/hostcheck.sh` PASS binnen bestaand geheugenbudget + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=N/A | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `91844ca` + review-fix `13d94de` (`ai/antigravity`) — ground-loot tekent echte 24x24 iconen via `ICON_CACHE` LRU + itemnaam met `ro_text_width()` en schermrand-clamping (<=3 tiles, 0 extra budget); `gcc/clang -Werror` + ASan `RENDER MEM: 55/55`, `tools/hostcheck.sh` PASS. Review `AG Neon High`: APPROVED.
- **Volgende taak**: `AG-NH-01`

### AG-NM-06 — Regio-batches 1 & 2 (`GEFFEN_ADD` +12 & `PAYON_ADD` +14)
- **Taak-ID / Roadmapdoel**: `AG-NM-06` / W3 (`#161`)
- **Verantwoordelijke AI**: Antigravity (Neon Medium)
- **Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`)
- **Reviewer**: AG Opus Medium
- **Baseline-SHA / Assetversie**: `TECH-BASE` + `TECH-CODE(AG-OH-01)` (sterk aanbevolen voor opslag) / nieuwe `/tmp`-conversie via `tools/ro_regions.py` (`geffen`=37, `payon`=51)
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-ASSETS-02`, aanbevolen `TECH-CODE(AG-OH-01)`
- **Toegestane bestanden**: `tools/ro_db.py`, `tools/ro_npc.py`, `tools/ro_assets.sh`, `tools/test_ro_npc.py`
- **Verwachte output**: Converter-fixes voor Geffen/Payon + volledige validatie (16 yaws, warps+terugwegen, spawns, NPC's, M1-regressie).
- **Test- & acceptatiecriteria**: `mapcheck`, `world_graph`, `region_gate`, `route` en `content` PASS op beide batches + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=PASS | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `c46a429` (`ai/antigravity`) — echte `/tmp`-conversie + gate-validatie op `GEFFEN` (37 maps: 72 mobs, 401 NPC's) & `PAYON` (39 maps: 78 mobs, 431 NPC's); `ro_regions --verify`, `mapcheck` (0 errors), `world_graph --strict` (37/37 & 39/39), `region_gate` (5/5 PASS) en M1 `ro_route --real` (35/35) PASS. Decor-PNG's bewust overgeslagen in `/tmp` in afwachting van `AG-OH-01`. Onafhankelijke review `AG Neon High` (i.v.m. Opus-quota, met akkoord eigenaar): APPROVED (`bash -n tools/ro_assets.sh`, alle 8 regio-lijsten, `test_region_gate.py` 10/10 PASS).
- **Volgende taak**: `AG-NH-05`, `AG-OM-03`

### AG-NM-07 — SFX-dekking uitbreiden
- **Taak-ID / Roadmapdoel**: `AG-NM-07` / Audio polish
- **Verantwoordelijke AI**: Antigravity (Neon Medium)
- **Model & Reasoningprofiel**: `Neon Medium` (`reasoning=medium`)
- **Reviewer**: AG Neon High
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `assets/wav` (92 bestanden, al aanwezig!)
- **Technische afhankelijkheden**: `TECH-BASE` (wacht NIET op `candidate-02`)
- **Toegestane bestanden**: `engine/core.h`, `engine/core.c`, `engine/audio.c`
- **Verwachte output**: Authentieke `.wav`-effecten gekoppeld aan level-up, job-change, refine, card compound, warp en skill-casts (0 allocs in audio-callback).
- **Test- & acceptatiecriteria**: `gcc/clang -Werror`, `hostcheck` PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `954f54d` + review-fix `13d94de` (`ai/antigravity`) — aparte `RO_SFX_*` events incl. pickup & skill cast/buff hooks in `core.c` + `audio.c`-mapping + fallback (0 allocs in audio-callback, `SFX_CACHE=48`); `gcc/clang -Werror` + `tools/hostcheck.sh` + ARMv7 Cortex-A7 QEMU `build.sh armtest` (`674 checks / 6 suites`) PASS. Review `AG Neon High`: APPROVED.
- **Volgende taak**: `AG-OH-04`
