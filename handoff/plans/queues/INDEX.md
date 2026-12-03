# RO-Miyoo — Definitieve Gedeelde AI-Roadmap & Werkpakkettenbord (v2.2, 2026-12-01)

<!-- G14-AIDER-20261202-START -->

### Actuele G14-lane (vanaf 2 december 2026)

- Gecontroleerde gezamenlijke AG/G14 startcommit: `0902d20d6bd977d5455e17b4702507cc636d6972`.
- [Nieuwe G14 Aider-wachtrij](queue-g14-aider-20261202.md): vijf kleine lokale opdrachten, Aider/Swift -> tests -> Gemma4 -> afzonderlijke lokale commit.
- CDX-05 is voorlopig getest (15 Green Plants), CDX-06 host/QEMU 56/56, CDX-07 telemetriecode klaar, fysieke Miyoo nog NOT_RUN.
- Oudere `PARKED`-regels zijn historisch; de nieuwe status volgt uit de nieuwe lane en receipts.

<!-- G14-AIDER-20261202-END -->


**Locatie**: `/home/g14/ro-miyoo-shared/workpackages/`
**Actuele subsysteem-inventarisatie**: [`STATUS-MATRIX.md`](STATUS-MATRIX.md)
**Einddoel**: Volledig speelbare, bugvrije offline pre-renewal Ragnarok Online op de Miyoo Mini Plus (526 singleplayer-kaarten, 39 klassen, 516 monsters, juiste skills/equips/quests, `~60 FPS`, veilige RAM-limiet op fysieke hardware bewezen).

---

## 1. Technische Randvoorwaarden i.p.v. Kunstmatige Codex-Blokkades

De **7 `CDX-*` werkpakketten blijven bestaan** in [`queue-codex.md`](queue-codex.md) met status **`PARKED`** omdat Codex voorlopig primair wordt ingezet om de lokale AI-uitvoerketen (`Swift + Gemma4`) betrouwbaar te maken.

**Belangrijke regel**: `LOC-*` en `AG-*` taken wachten **NIET** blind op `CDX-* = DONE`, maar uitsluitend op hun **werkelijk noodzakelijke technische voorwaarden**:

| Code | Werkelijke technische voorwaarde | Hoe voldaan |
|---|---|---|
| `TECH-BASE` | Gecontroleerde gedeelde integratie-SHA beschikbaar (combinatie van `8111cac` + `0bde33a`, 0 bestands-overlap) | Antigravity mag de integratiebasis voorbereiden en verifiëren; **daadwerkelijke promotie naar `ro-miyoo-local/main` vereist akkoord van de eigenaar**. |
| `TECH-ASSETS-02` | Geverifieerde 25-map assetversie `g14-25map-candidate-02` beschikbaar (0 B01-fouten) | Alleen vereist voor taken die tegen echte herbouwde 25-map assets testen/valideren. **Asset-loze code-/testtaken hoeven hier NIET op te wachten!** **OPEN: de uitvoerende eigenaar voor de rebuild expliciet aanwijzen; `CDX-02` is PARKED, dus deze voorwaarde wordt niet vanzelf voldaan.** |
| `TECH-CODE(<WP>)` | Benodigde codewijziging uit een eerder werkpakket is geïntegreerd | Bijv. `TECH-CODE(AG-OH-03)` (Save v10) voor `AG-NH-02`, `TECH-CODE(AG-NH-01)` voor `AG-OM-04`. |
| `TECH-LOCAL-GATE` | Volledige lokale uitvoerketen aantoonbaar bewezen op **`LOC-01`** | Verplicht vóór vrijgave van geautomatiseerde/nachtelijke reeksen (`LOC-02..LOC-08`). |
| `TECH-HW-LOGS` | Echte RAM-, swap-, page-cache- & FPS-metingen op fysieke Miyoo Mini Plus onder RedOnion | Verplicht vóór verhoging van de 48 MiB ontwerpgrens (`AG-OH-02`) en voor eind-acceptatie (`AG-OH-04`). |

---

## 2. Statusmodel & Onafhankelijke Reviewregels (Geen valse `DONE`!)

Elke taak maakt strikt onderscheid tussen uitvoering, test, review en afronding:

| Status | Exacte betekenis |
|---|---|
| `TODO` | Klaar om opgepakt te worden zodra aan de technische voorwaarden is voldaan |
| `IN_PROGRESS` | Actief in uitvoering (lokaal op G14: maximaal **1** `LOC-*` taak tegelijk!) |
| `TESTED` | Technisch uitgevoerd en vereiste geautomatiseerde tests (`Host`/`QEMU`/`Assets`) gedraaid |
| `REVIEW_PENDING` | Technisch uitgevoerd & getest, maar wacht op onafhankelijke review — **nooit ten onrechte `DONE` melden!** |
| `DONE` | Technisch uitgevoerd, tests PASS, onafhankelijke review goedgekeurd én lokaal gecheckpoint/geïntegreerd |
| `BLOCKED` | Geblokkeerd op technische fout/afhankelijkheid (reden + diagnose verplicht) |
| `PARKED` | Bewust geparkeerd (de 7 `CDX-*` taken zolang Codex de lokale keten inricht) |

### Reviewbeleid voor Antigravity (zodat AG niet stilvalt op Codex)
- Antigravity-taken gebruiken primair een **onafhankelijk AG-model met een ander/passend reasoningprofiel** uit de matrix (bv. Neon Medium → gereviewd door **AG Neon High** of **AG Opus Medium**; Neon High → **AG Opus Medium**; Opus Medium → **AG Opus High**; Opus High → **Codex / Menselijke eigenaar**).
- Wanneer geen onafhankelijke reviewer direct draait, blijft de taak eerlijk op **`REVIEW_PENDING`** staan — verplichte reviews worden **nooit** overgeslagen.

### Gescheiden Bewijskolommen (Verplicht per taak)
Elke taak registreert apart: **`Host` | `QEMU` (ARMv7 Cortex-A7) | `Assets` (echte data) | `Visueel` | `Miyoo` (fysiek apparaat)**. Een `Host=PASS` is nooit een `Miyoo=PASS`.

---

## 3. AI-, Model- & Reasoningmatrix (Alle 35 werkpakketten & eigenaren behouden)

| Bestand | Eigenaar / Lane | Standaardmodel & Instellingen | Reasoningprofiel | Standaard Reviewer | WP's |
|---|---|---|---|---|---:|
| [`queue-local-ai.md`](queue-local-ai.md) | **G14 Lokale AI** *(keten beheerd door Codex)* | **Swift 1.5 27B IQ3_S-MTP** (`think=false`, `temp=0`, `num_ctx=4096/8192`, `draft_num_predict=3`; ~59–62 tok/s op G14 RTX 5080) | `none` (`think=false`, deterministisch) | **Gemma4 e4b** (onafhankelijke patch-review) + keten-testgate | 8 |
| [`queue-codex.md`](queue-codex.md) | **Codex** *(alle 7 taken voorlopig `PARKED`)* | Codex (`ro-miyoo-codex`) | `medium` / `high` | Antigravity + Eigenaar | 7 (`PARKED`) |
| [`queue-antigravity-neon-medium.md`](queue-antigravity-neon-medium.md) | **Antigravity — Neon Medium** | Neon Medium (`ro-miyoo-antigravity`) | `medium` | **AG Neon High** (of Codex indien beschikbaar) | 7 |
| [`queue-antigravity-neon-high.md`](queue-antigravity-neon-high.md) | **Antigravity — Neon High** | Neon High (`ro-miyoo-antigravity`) | `high` | **AG Opus Medium** (of Codex indien beschikbaar) | 5 |
| [`queue-antigravity-opus-medium.md`](queue-antigravity-opus-medium.md) | **Antigravity — Opus Medium** | Opus Medium (`ro-miyoo-antigravity`) | `medium`–`high` | **AG Opus High** (of Codex indien beschikbaar) | 4 |
| [`queue-antigravity-opus-high.md`](queue-antigravity-opus-high.md) | **Antigravity — Opus High** | Opus High (`ro-miyoo-antigravity`) | `high` / `extra-high` *(alleen waar technisch vereist)* | **Codex / Menselijke eigenaar** *(tot review: `REVIEW_PENDING`)* | 4 |
| **TOTAAL** | | | | | **35** |

---

## 4. Lokale Uitvoerketen vs. Dashboard (Kritieke Scheiding!)

### A. `LOCAL_AI_REVIEW_COMPLETE` is GEEN `TASK_DONE`!
In de huidige `tools/ro_local_ai_review_gate.py` bewijst `LOCAL_AI_REVIEW_COMPLETE` **uitsluitend** dat Swift en Gemma4 hun tekstantwoorden hebben voltooid. Het garandeert momenteel **niet**:
- dat een echte patch veilig binnen `Toegestane bestanden` is toegepast,
- dat Gemma4 de **daadwerkelijke** toegepaste wijziging/diff heeft goedgekeurd,
- dat de code schoon compileert,
- dat een bugfix-reproducer aantoonbaar van **FAIL → PASS** is gegaan; bij test-only werk dat nieuwe relevante dekking is bewezen zonder kunstmatige baseline-FAIL,
- dat een gecontroleerde lokale commit/checkpoint is vastgelegd.

Codex voegt deze ontbrekende stappen beperkt en controleerbaar toe aan de bestaande lokale workflow. **De nachtelijke runner mag pas worden vrijgegeven nadat deze volledige cyclus end-to-end is bewezen met `LOC-01`.**

### B. `board_status.py` is alleen een Dashboard — GEEN Uitvoeringscontroller
- `board_status.py` leest uitsluitend de Markdown-tabellen voor een snel overzicht. Het verifieert **geen** testlogs, Git-SHA's of technische voorwaarden.
- De **afzonderlijke lokale uitvoerketen** (ingericht door Codex) moet zelfstandig:
  1. Een `READY`-taak kiezen op basis van echte technische voorwaarden.
  2. Strikt **één** Swift/Gemma-taak tegelijk uitvoeren op de G14 GPU.
  3. Een maximale looptijd (timeout) en maximaal **3 herstelpogingen** afdwingen.
  4. Werkboom-schoonheid en toegestane schrijfbestanden controleren.
  5. Compilatie en regressietests uitvoeren (bij bugfix: `FAIL → PASS`; bij test-only: aantoonbare nieuwe dekking en groene relevante tests), plus onafhankelijke Gemma4-review op de toegepaste diff.
  6. Testbewijs en een gecontroleerd lokaal checkpoint/commit bewaren (**nooit** automatisch pushen of mergen!).
  7. Na een onherstelbare fout de taak op `BLOCKED` zetten (met diagnose) en veilig doorgaan met een andere onafhankelijke `READY`-taak.
  8. Na een onderbreking zonder dubbel werk kunnen hervatten.
- **Geen onbeheerde nachtelijke run** totdat al deze eigenschappen getest en bewezen zijn met `LOC-01`.

---

## 5. Kritiek Pad, Mijlpalen & Regio-Batches (`tools/ro_regions.py`)

1. **Integratiebasis (`TECH-BASE`)**: Antigravity bereidt de geverifieerde integratiebasis (`8111cac` + `0bde33a`, 0 overlap) voor; promotie naar `ro-miyoo-local/main` na akkoord eigenaar.
2. **Lokale Keten Bewijzen (`TECH-LOCAL-GATE`)**: Codex maakt de volledige lokale uitvoerketen rond `tools/ro_local_ai_review_gate.py` af en bewijst die end-to-end op **`LOC-01`** → pas daarna vrijgave voor sequentiële uitvoering van `LOC-02..LOC-08`.
3. **Mijlpaal M1 — Complete Speelbare Gameplaylus**: `AG-NM-01` bewijst de volledige keten (`Prontera → prt_fild08 → combat → EXP+loot → stad → verkoop → equip/Hollgrehenn refine → echte quest → v9 save → koude herstart → verder spelen`) op echte assets → vaste regressie-gate voor elke volgende regio.
4. **Mijlpaal M2 — Geheugenbudget Meet- & Beslispunt + Kern-doorbraken**:
   - **Geheugenbudget (`AG-OH-02`)**: behoud **48 MiB** als ontwerpgrens; meet echte RAM, swap, page-cache & FPS op fysieke Miyoo Mini Plus onder RedOnion (`TECH-HW-LOGS`); verhoog alleen naar 56 of 64 MiB op basis van hardwaremetingen (nooit gameplay/visuals wegsnijden voor een onbewezen grens).
   - **Decor-opslag (`AG-OH-01`)**, **Data-driven `items.rdb` (`AG-OM-01`)**, **39 Job-sprites (`AG-NH-01`)**, **Save v10 (`AG-OH-03`) → Skill-tree (`AG-NH-02`)**, **Kern-skills (`AG-NH-03`)**, **Monster AI (`AG-NH-04`)**.
5. **Mijlpaal M3 — Kleine Verbonden Regio-Batches naar 526 Singleplayer-Maps** (`tools/ro_regions.py`, 0 one-way traps):
   `PRONTERA (25)` → `GEFFEN_ADD (+12)` → `PAYON_ADD (+14)` → `ALBERTA_ADD (+5)` → `ALDEBARAN_ADD (+12)` → `GLASTHEIM_ADD (+16)` → `JUNO_ADD (+21)` → `213-SCC` → rest tot `526` (`AG-NM-06`, `AG-OM-03`, `AG-NH-05`) → eind-acceptatie `AG-OH-04`.
