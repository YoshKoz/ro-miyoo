# Werkpakketten — Antigravity (Neon High)

**Eigenaar van dit bestand**: alleen Antigravity — Neon High.
**Werkdirectory**: `/home/g14/projects/ro-miyoo-antigravity` (branch `ai/antigravity`).
**Model & Reasoningprofiel**: `Neon High` (`reasoning=high`).
**Onafhankelijke review**: standaard **AG Opus Medium** (of Codex indien beschikbaar; zonder review blijft status **`REVIEW_PENDING`**).
**Technische startregel**: asset-loze taken (`AG-NH-03`, `AG-NH-04`) vereisen alleen `TECH-BASE` en wachten niet op `candidate-02`.

---

## Overzichtstabel

| ID | Roadmap | Titel | Model / Reasoning | Reviewer | Status | Host | QEMU | Assets | Visueel | Miyoo |
|---|---|---|---|---|---|---|---|---|---|---|
| AG-NH-01 | N2 | Job-body sprites voor alle 39 klassen (`render.c` + converter) | Neon High (`high`) | AG Opus Medium | REVIEW_PENDING | PASS | N/A | PASS | PASS | NOT_RUN |
| AG-NH-02 | W7 | Skill-Tree & Skill-Point allocatie-systeem + knoptoewijzing | Neon High (`high`) | AG Opus High | REVIEW_PENDING | PASS | PASS | N/A | NOT_RUN | NOT_RUN |
| AG-NH-03 | W7 | Ontbrekende iconische pre-renewal class-skills (Traps, Songs, Wall, enz.) | Neon High (`high`) | AG Opus Medium | REVIEW_PENDING | PASS | PASS | N/A | N/A | NOT_RUN |
| AG-NH-04 | W4 | Pre-renewal Monster AI (`mode`-flags) & Boss/MVP-skills | Neon High (`high`) | AG Opus Medium | REVIEW_PENDING | PASS | PASS | NOT_RUN | N/A | NOT_RUN |
| AG-NH-05 | W5/W6 | NPC VM Wave 2 voor nieuw opduikende commando's op Regio 1–6+ | Neon High (`high`) | AG Opus Medium | REVIEW_PENDING | PASS | PASS | PASS | N/A | NOT_RUN |

---

## Volledige Taakkaarten

### AG-NH-01 — Job-body sprites voor alle 39 klassen (`N2` deel 2)
- **Taak-ID / Roadmapdoel**: `AG-NH-01` / N2 (`ROADMAP.md`)
- **Verantwoordelijke AI**: Antigravity (Neon High)
- **Model & Reasoningprofiel**: `Neon High` (`reasoning=high`)
- **Reviewer**: AG Opus Medium
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `data.grf` (read-only) + tijdelijke conversie
- **Technische afhankelijkheden**: `TECH-BASE` (wacht niet op `candidate-02` voor engine-implementatie)
- **Toegestane bestanden**: `engine/render.c`, `tools/ro_assets.sh`, `engine/test_render_mem.c`
- **Verwachte output**: Vervang hardcoded `novice_m_body` (`render.c:99`) door dynamisch 1-actief-lichaam per `RoJobId` (met fallback naar parent-job/Novice, 0 RAM-groei) + converter-extractie van alle 39 pre-re job-bodies.
- **Test- & acceptatiecriteria**: `ro_render_mem`, `tools/hostcheck.sh`, visuele steekproef op Prontera met Knight/Wizard/Assassin/Priest + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=N/A | Assets=PASS | Visueel=PASS | Miyoo=NOT_RUN` | Commit: `e3ea033` (`ai/antigravity`) — dynamische 1-actief-lichaam swap voor alle 39 pre-re klassen (`0 MiB` RAM-groei, `base_job -> novice_m_body` fallback, palet-invalidatie); `gcc/clang -Werror build.sh test` (`RENDER MEM: 54/54`), `tools/hostcheck.sh` PASS; 39/39 echte GRF job-bodies geconverteerd in `/tmp`; visuele Prontera-steekproef met 4 unieke sprites (`knight=0eb14f5a`, `wizard=1d3a301f`, `assassin=60658235`, `priest=43a06ce8`, peak VmHWM ~31.5 MB) gecontroleerd. Wacht op onafhankelijke review door `AG Opus Medium` (of Codex).
- **Volgende taak**: `AG-OM-04`

### AG-NH-02 — Skill-Tree & Skill-Point allocatie-systeem (`W7` kern)
- **Taak-ID / Roadmapdoel**: `AG-NH-02` / W7 (`#165`)
- **Verantwoordelijke AI**: Antigravity (Neon High)
- **Model & Reasoningprofiel**: `Neon High` (`reasoning=high`)
- **Reviewer**: AG Opus High (save-integriteit)
- **Baseline-SHA / Assetversie**: `TECH-BASE` + `TECH-CODE(AG-OH-03)` / `N/A`
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-CODE(AG-OH-03)` (Save v10)
- **Toegestane bestanden**: `engine/core.h`, `engine/core.c`, `engine/ui.c`, `engine/test_skills.c`
- **Verwachte output**: Spelers verdienen echte Skill Points per Job Level, verdelen deze in de `Skills`-tab met pre-renewal prerequisites, en wijzen gekozen actieve skills toe aan spelknoppen.
- **Test- & acceptatiecriteria**: Bestaande 203+ skill-checks én v4–v10 save-tests + ARMv7 QEMU 100% PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=NOT_RUN | Miyoo=NOT_RUN` | Commit: `1f8b682` (`ai/antigravity`) — Skill Points op Job Level-up, pre-renewal prerequisites (`ro_skill_prereq`, `ro_skill_can_allocate`, `ro_skill_allocate`), UI Skills-tab bind/upgrade met `A` & 100% v9 save-compatibele persistentie via `__sk_pts`/`__sk_lv` (klaar voor latere v10-promotie in `AG-OH-03`); `gcc/clang -Werror build.sh test` (`SKILLS: 256/256`, `UI: 37/37`), `tools/hostcheck.sh`, `ARM_CORE_ONLY=1 build.sh armtest` (`674 checks / 6 suites`) + ARMv7 Cortex-A7 QEMU `ro_skills` (`256/256`) PASS. Wacht op onafhankelijke review door `AG Opus High` (save-integriteit).
- **Volgende taak**: `AG-NH-03`

### AG-NH-03 — Ontbrekende iconische pre-renewal class-skills (`W7` completering)
- **Taak-ID / Roadmapdoel**: `AG-NH-03` / W7 (`#165`)
- **Verantwoordelijke AI**: Antigravity (Neon High)
- **Model & Reasoningprofiel**: `Neon High` (`reasoning=high`)
- **Reviewer**: AG Opus Medium
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A` (geen asset-afhankelijkheid!)
- **Technische afhankelijkheden**: `TECH-BASE`
- **Toegestane bestanden**: `engine/core.h`, `engine/core.c`, `engine/test_skills.c`
- **Verwachte output**: Kern-skills toevoegen: Frost Diver, Fire Wall, Safety Wall, Quagmire (Mage/Wiz), Ankle Snare / Land Mine / Improve Concentration (Hunter), Angelus / Sanctuary / Impositio Manus / Aspersio (Priest), Cloaking / Enchant Poison / Steal (Assassin/Rogue), Bragi / Idun / Service for You (Bard/Dancer), Endows / Dispell / Steel Body / Snap / Reflect Shield (Sage/Monk/Crusader).
- **Test- & acceptatiecriteria**: `gcc/clang -Werror`, uitgebreide `ro_skills`, ARMv7 QEMU PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=N/A | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `9212ae4` (`ai/antigravity`) — 20 nieuwe pre-renewal skills (`64 -> 84` X-skills); `gcc/clang -Werror build.sh test` (`SKILLS: 246/246`), `tools/hostcheck.sh`, `ARM_CORE_ONLY=1 build.sh armtest` (`674 checks / 6 suites`) + ARMv7 Cortex-A7 QEMU `ro_skills` (`246/246`) PASS. Wacht op onafhankelijke review door `AG Opus Medium` (of Codex).
- **Volgende taak**: `AG-OH-04`

### AG-NH-04 — Pre-renewal Monster AI (`mode`-flags) & Boss/MVP-skills (`W4`)
- **Taak-ID / Roadmapdoel**: `AG-NH-04` / W4 (`#162`)
- **Verantwoordelijke AI**: Antigravity (Neon High)
- **Model & Reasoningprofiel**: `Neon High` (`reasoning=high`)
- **Reviewer**: AG Opus Medium
- **Baseline-SHA / Assetversie**: `TECH-BASE` / `N/A` (geen asset-afhankelijkheid!)
- **Technische afhankelijkheden**: `TECH-BASE`
- **Toegestane bestanden**: `engine/core.h`, `engine/core.c`, `engine/test_monsters.c`, `engine/test_mvp_combat.c`
- **Verwachte output**: Gebruik `mobs.rdb` `mode`-flags (aggressive, assist, cast-sensor, looter, boss/knockback-immune) + MVP/boss-vaardigheden (slave-summons, elemental AoE, status-infliction, low-HP heal/buff).
- **Test- & acceptatiecriteria**: `ro_monsters` + `ro_mvp_combat` + ARMv7 QEMU PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=NOT_RUN | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `7b540b5` (`ai/antigravity`) — volledige `RO_MD_*` mode-flags (`CastSensorIdle/Chase`, `NoCast`, `Angry`, `TargetWeak`, `Detector`, `StatusImmune`, `KnockBackImmune`, actieve `Looter`), MVP Power Up/AGI Up (<35% HP, Dispell-baar), MVP Ranged Elemental Strike (5..8 cellen) & Lv20+ non-boss elemental AI; `gcc/clang -Werror build.sh test` (`MONSTERS: 39/39`, `MVP_COMBAT: 28/28`), `tools/hostcheck.sh`, `ARM_CORE_ONLY=1 build.sh armtest` (`674 checks / 6 suites`) + ARMv7 Cortex-A7 QEMU `ro_monsters` (`39/39`) & `ro_mvp_combat` (`28/28`) PASS. Wacht op onafhankelijke review door `AG Opus Medium` (of Codex).
- **Volgende taak**: `AG-OM-02`

### AG-NH-05 — NPC VM Wave 2 voor nieuw opduikende commando's op Regio 1–6+ (`W5`/`W6`)
- **Taak-ID / Roadmapdoel**: `AG-NH-05` / W5 (`#163`) & W6 (`#164`)
- **Verantwoordelijke AI**: Antigravity (Neon High) — individuele simpele commando's opsplitsen naar `LOC-*` voor Swift!
- **Model & Reasoningprofiel**: `Neon High` (`reasoning=high`)
- **Reviewer**: AG Opus Medium
- **Baseline-SHA / Assetversie**: `TECH-BASE` + `TECH-CODE(AG-NM-06)` / geconverteerde regio-batches
- **Technische afhankelijkheden**: `TECH-BASE`, `TECH-CODE(AG-NM-06)`
- **Toegestane bestanden**: `engine/npcvm.c`, `tools/ro_npc.py`, `engine/test_npcvm.c`, `tools/test_ro_npc.py`
- **Verwachte output**: Complexe nieuwe pre-renewal commando's zodat `>98%` van alle singleplayer-NPC's en `100%` van alle job/toegang-quests uitlopen.
- **Test- & acceptatiecriteria**: `test_ro_npc.py`, `ro_npcvm`, `build.sh content` op nieuwe regio-batches PASS + onafhankelijke review.
- **Bewijs & blokkades**: `Host=PASS | QEMU=PASS | Assets=PASS | Visueel=N/A | Miyoo=NOT_RUN` | Commit: `28b3f4e` (`ai/antigravity`) — 46 Wave 2 VM-commando's + compiler-fixes (monster-sprite NPC's, case-insensitive labels, `set/getvariableofnpc`, `getarraysize(getd)`, `set()`-expr, `inarray`, renewal-stub); `gcc/clang -Werror build.sh test` (`test_ro_npc.py: 19/19`, `ro_npcvm: 55/55`), `tools/hostcheck.sh`, `ARM_CORE_ONLY=1 build.sh armtest` (`674 checks / 6 suites`) + ARMv7 Cortex-A7 QEMU `ro_npcvm` (`55/55`) PASS; 400-map pre-renewal rAthena audit: `8594 -> 8852` NPC's (+258), 324 SP-maps `5549/5550` excl. guild-flag/GM (`99.98%`), `0` non-gf/GM skips op alle 7 regio's (Prontera t/m Midgard). Wacht op onafhankelijke review door `AG Opus Medium` (of Codex).
- **Volgende taak**: `AG-OH-04`
