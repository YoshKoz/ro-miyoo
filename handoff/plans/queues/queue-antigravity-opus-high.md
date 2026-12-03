# Werkpakketten — Antigravity (Opus High)

**Eigenaar van dit bestand**: alleen Antigravity — Opus High.
**Werkdirectory**: `/home/g14/projects/ro-miyoo-antigravity` (branch `ai/antigravity`).
**Model & Reasoningprofiel**: `Opus High` (`reasoning=high` / `extra-high` uitsluitend waar de complexiteit het echt vereist).
**Onafhankelijke review**: **Codex / Menselijke eigenaar** (of tijdelijk **`REVIEW_PENDING`** zolang Codex geparkeerd staat — nooit onterecht `DONE`!).

---

## Overzichtstabel

| ID | Roadmap | Titel | Model / Reasoning | Reviewer | Status | Host | QEMU | Assets | Visueel | Miyoo |
|---|---|---|---|---|---|---|---|---|---|---|
| AG-OH-01 | W2 | Decor-opslag doorbraak: 707 MiB/26k files (25 maps) → compact pakket | Neon High (i.v.m. Opus-quota) | AG Opus + Eigenaar/Codex | REVIEW_PENDING | PASS | PASS | PASS | NOT_RUN | NOT_RUN |
| AG-OH-02 | W2/W9 | Miyoo/RedOnion RAM-beslispunt (48 vs 56/64 MiB) & Cortex-A7 perf | Opus High (`high`) | Eigenaar + Codex | TODO | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |
| AG-OH-03 | W7/W8 | Savegame v10 architectuur (100% v4–v9 compat) & integratie-voorbereiding | Neon High (i.v.m. Opus-quota) | AG Opus + Eigenaar | REVIEW_PENDING | PASS | PASS | N/A | N/A | NOT_RUN |
| AG-OH-04 | W9 | Eind-acceptatie & "Game Klaar" Release Gate (526 maps op Miyoo) | Opus High (`high`) | Eigenaar + Codex | TODO | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN | NOT_RUN |

---

## Volledige Taakkaarten

### AG-OH-01 — Decor-opslag doorbraak (`W2` — hoogste technische prioriteit voor 526 maps!)
- **Taak-ID / Roadmapdoel**: `AG-OH-01` / W2 (`#160`)
- **Verantwoordelijke AI**: Antigravity (Opus High)
- **Model & Reasoningprofiel**: `Opus High` (`reasoning=extra-high`)
- **Reviewer**: AG Opus Medium (technisch) + Eigenaar/Codex voor formaat-akkoord (tot akkoord → `REVIEW_PENDING`)
- **Baseline-SHA / Assetversie**: `TECH-BASE` / testbaar tegen `g14-25map-candidate-01-with-bgm` (706,83 MiB decor, 26.051 bestanden)
- **Technische afhankelijkheden**: `TECH-BASE` (wacht NIET op `candidate-02`!)
- **Toegestane bestanden**: `tools/ro_decor.py`, `engine/assets.c`, `engine/render.c`, `engine/test_decor_views.c`, `engine/test_render_mem.c`
- **Verwachte output**: Gedeeld/gebundeld gecomprimeerd decor-pakketformaat (met globale deduplicatie) binnen **6 MiB `DECOR_BUDGET`** en backwards-compatibiliteit.
- **Test- & acceptatiecriteria**: Minimaal **5×–10× krimp** op 25 maps (prognose 526 maps `< 2,5 GB` en `< 5.000` bestanden); `ro_decor_views`, `ro_render_mem`, `hostcheck` en ARMv7 QEMU 100% PASS.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=PASS | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `1cf5491` (`ai/antigravity`, gebouwd door `AG Neon High` i.v.m. Opus-quota) — `RPK1` (`decor/shared.rpak`) + `RDPX` (`decor/<map>.rdpx`) met globale dedup + `BC1-split+zlib` (pure C99 integer decode, 100% losse PNG fallback, binnen 6 MiB `DECOR_BUDGET`); echte 25-map `candidate-01`: `26.051 -> 26` bestanden (`1.002x`), `706.83 MiB -> 126.49 MiB` (`5.59x`, prognose 526 maps `527` files / `~1.1-1.8 GB`); `14.345/14.345` live C-decoded views op 6 zwaarste maps (`bad: 0`), `gcc/clang -Werror` `RENDER MEM: 65/65`, `decor cache: 784/784`, `tools/hostcheck.sh` & ARMv7 Cortex-A7 QEMU (`674 checks` + `ARM_RPK1_BC1 PASS`) PASS. Wacht op onafhankelijke review & formaat-akkoord.
- **Volgende taak**: `AG-NM-06`, `AG-OM-03`

### AG-OH-02 — Miyoo/RedOnion Geheugenbudget Meet- & Beslispunt (48 vs 56/64 MiB) + Cortex-A7 Perf
- **Taak-ID / Roadmapdoel**: `AG-OH-02` / W2 (`#160`)
- **Verantwoordelijke AI**: Antigravity (Opus High)
- **Model & Reasoningprofiel**: `Opus High` (`reasoning=high`)
- **Reviewer**: Menselijke eigenaar (+ Codex indien actief)
- **Baseline-SHA / Assetversie**: `TECH-BASE` + `TECH-CODE(AG-OH-01)` + echte Miyoo-telemetrie (`TECH-HW-LOGS`)
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-CODE(AG-OH-01)`, `TECH-HW-LOGS`
- **Toegestane bestanden**: `engine/render.c`, `engine/soft_gfx.c`, `engine/assets.c`, `docs/perf-budget.md`
- **Verwachte output**:
  1. Meet- & beslisrapport op fysieke Miyoo Mini Plus (128 MiB fysiek RAM onder RedOnion): `VmRSS`, `VmHWM`, swap, page-cache, FPS en map-laadtijd.
  2. Onderbouwd besluit: **48 MiB** behouden óf **uitsluitend op hardwaredata** ophogen naar **56 / 64 MiB** — nooit gameplay/visuals wegsnijden voor een onbewezen grens.
  3. Gerichte Cortex-A7 / NEON / I/O-optimalisaties voor bewezen hotspots.
- **Test- & acceptatiecriteria**: Pixel-exacte `ro_soft` (host + ARMv7 QEMU) + aantoonbare voor/na-cijfers op fysieke Miyoo Mini Plus.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: `AG-OH-04`

### AG-OH-03 — Savegame v10 Architectuur & Integratie-voorbereiding
- **Taak-ID / Roadmapdoel**: `AG-OH-03` / W7 (`#165`) & W8 (`#166`)
- **Verantwoordelijke AI**: Antigravity (Opus High)
- **Model & Reasoningprofiel**: `Opus High` (`reasoning=high`)
- **Reviewer**: AG Opus Medium + Menselijke eigenaar (promotie naar `main` alleen met akkoord eigenaar!)
- **Baseline-SHA / Assetversie**: `TECH-BASE` + `TECH-CODE(AG-OM-01)` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-CODE(AG-OM-01)`
- **Toegestane bestanden**: `engine/core.h`, `engine/core.c`, `engine/test_headless.c`, `engine/test_regress.c`, `tools/ro_save_dump.py`
- **Verwachte output**: Uitbreidbaar v10-saveformaat (100% compatibel met v4–v9!) voor skill-tree levels (`AG-NH-02`), multi-slot cards en hogere storage/inventory-grenzen, incl. 4.000 bit-flip fuzz-tests.
- **Test- & acceptatiecriteria**: Alle v4–v10 save-regressies + fuzz-tests + `test_save_dump.py` + ARMv7 QEMU 100% PASS.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `8f81f37` (`ai/antigravity`, gebouwd door `AG Neon High` i.v.m. Opus-quota) — uitbreidbare TLV-gechunkte v10-savearchitectuur (`ro_save_v10` + `ro_load` v2..v10 met chunks `RO_S10_TAG_SKILLS`, `RO_S10_TAG_CARDS[4]`, `RO_S10_TAG_PET` en forward-compat skip voor onbekende tags); default `RO_SAVE_VERSION=9` bewust gehandhaafd zodat `tools/ro_save_dump.py` (`LOC-03`) 0 overlap heeft en `test_save_dump.py` 100% groen blijft tot eigenaar v10-promotie goedkeurt; `gcc/clang -Werror` `ro_test`, `ro_regress` (+4.000 v10 bit-flip fuzz-iteraties) & ARMv7 Cortex-A7 QEMU (`685 checks / 6 suites`) PASS. Wacht op onafhankelijke review & eigenaar-akkoord.
- **Volgende taak**: `AG-NH-02`

### AG-OH-04 — Eind-acceptatie & "Game Klaar" Release Gate (`W9`)
- **Taak-ID / Roadmapdoel**: `AG-OH-04` / W9 (`#167`)
- **Verantwoordelijke AI**: Antigravity (Opus High)
- **Model & Reasoningprofiel**: `Opus High` (`reasoning=high`)
- **Reviewer**: Menselijke eigenaar (+ Codex)
- **Baseline-SHA / Assetversie**: eindkandidaat met alle 526 singleplayer-maps
- **Technische afhankelijkheden**: `TECH-CODE(AG-OM-03)`, `TECH-CODE(AG-OH-02)`, `TECH-CODE(AG-NH-02)`, `TECH-CODE(AG-NH-03)`, `TECH-CODE(AG-NH-04)`, `TECH-CODE(AG-NH-05)`, `TECH-HW-LOGS`
- **Toegestane bestanden**: eind-verificatierapport + alleen laatste bugfixes
- **Verwachte output**: Volledige eindcheck van alle 6 "klaar"-criteria + fysieke Miyoo Mini Plus hardware-signoff.
- **Test- & acceptatiecriteria**: Alle 5 bewijskolommen (`Host`, `QEMU`, `Assets`, `Visueel`, `Miyoo`) aantoonbaar `PASS`.
- **Bewijs & blokkades**: `Host=NOT_RUN | QEMU=NOT_RUN | Assets=NOT_RUN | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `-`
- **Volgende taak**: Einddoel bereikt!
