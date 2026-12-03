# RO-Miyoo Lead 5 — modelselectie (Swift eerst, Inkling daarna)

**Doel:** kies de bruikbaarste Lead AI op de G14 RTX 5080, zonder beide modellen dezelfde inferentie-instellingen op te leggen.

## Wat is dit wel/niet?

Vijf **nieuwe, vaste, meerbestandsregressies in echte RO-Miyoo-code**. Elke opdracht start vanuit de **exactzelfde oorspronkelijke Git-commit** `5ef21efac7679952c05834e5ed1ca60d00135220` en injecteert **twee opzettelijke fouten in twee samenhangende bronbestanden**. De AI moet *beide bestanden* corrigeren. Deze fouten zijn **bewust geïnjecteerd voor een benchmark**, dus geen claims over nieuwe bugs in `main` en **geen patches om automatisch te uploaden**.

Elke test begint met tien preflightcontroles: oorspronkelijke ongewijzigde code moet per taak slagen (5×) en opzettelijk defecte code moet falen (5×). Als een mutatie of oracle niet klopt, wordt de run `BLOCKED` en niet als modelprestatie geteld.

Vijf thema's:

1. Releasebeveiliging: ZIP met privé-savebackups en gevaarlijke archive-paden (`package_zip.py`, `release_guard.py`).
2. Lokale clientbestanden: duplicaten in SHA-256-manifesten, dry-run en echte staging (`check_local_client_inputs.py`, `stage_local_client_inputs.py`).
3. Wereldcatalogus: NPC-script-verwijdering bij imports en dubbele warpbestemmingen (`ro_world.py`, `mapcheck.py`).
4. Fysiek bewijs: expliciete bevestiging en precies één succesvolle exit (`check_physical_evidence.py`, `device_evidence.py`).
5. Opstartveiligheid: alleen `DEVICE_READY` wanneer identiteit, runtime en startup alle drie geldig zijn (`startgate.py`, `startup_gate.py`).

### Score

Een officieel **PASS** vereist dat het origineel de verborgen oracle haalt, het gemuteerde origineel wordt afgekeurd, het model **precies beide toegestane bestanden** wijzigt, de onafhankelijke oracle daarna slaagt en de volledige bestaande repositorysuite onder ASan/UBSan slaagt. Bij onbetrouwbare ASan-runtime wordt UBSan apart gemeld, **nooit** als officieel ASan-PASS. Per taak wordt de tijd gemeten. In alle gevallen: één poging per model per taak. Geen automatische herstelpogingen met oracle-feedback. Geen premium API, GitHub-push, commit of merge.

Het bestaande proces gebruikt Aider via een lokale `llama-server` op `127.0.0.1:8091`. Aider krijgt **alleen** de twee bronbestanden, `AGENTS.md` en een taakbeschrijving; de mutatieregels en onafhankelijke oracle-bestanden worden niet aan het model aangeboden. Verificatie draait met rootless, offline Podman (`ro-g14-verifier:step1`). De AI/Aider zelf is nog niet volledig gesandboxed; voor PR's blijft review vereist. Volledige diffs t.o.v. de echte, ongewijzigde bron staan lokaal in `candidate-vs-original.patch` voor een latere **blinde, onafhankelijke code-review**. Die review is **NIET** inbegrepen en telt niet als uitgevoerd.

## Stap 1 — Swift draaien (server staat nu al aan)

Download het ZIP-pakket naar `C:\Users\G14-user1\Downloads\` en pak uit in WSL:

```bash
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-lead5-v1.zip -d "$HOME"
bash ~/miyoo-lead5-v1/check-server.sh swift
bash ~/miyoo-lead5-v1/start.sh swift
```

Laat de llama.cpp Swift-server in zijn eigen terminal open. Je krijgt `RUN_STARTED`, `RUN_LOG` en `PID`. Volg de `RUN_LOG` met `tail -f`; `Ctrl+C` stopt alleen de logweergave. **Start `start.sh` niet opnieuw** tijdens een actieve run. Elke taak mag maximaal 25 minuten duren (behalve de eigen suite-/preflightchecks). Er is geen netwerk- of hardwaretest van de Miyoo zelf.

## Stap 2 — Inkling daarna

Als Swift `FINAL_RESULTS=.../RESULTS.md` toont: in de llama.cpp-serverterminal **Ctrl+C** om Swift te stoppen. Start **dezelfde llama.cpp-build** met Inkling:

```bash
bash ~/miyoo-lead5-v1/start-inkling-server.sh
```

Laat die terminal open. In de tweede WSL-terminal:

```bash
bash ~/miyoo-lead5-v1/check-server.sh inkling
bash ~/miyoo-lead5-v1/start.sh inkling
```

Inkling blijft op het eerder gebruikte 16K CUDA-profiel, `reasoning low`. Swift behoudt het geoptimaliseerde `swift-opt`-profiel met MTP/Q8/reasoning medium. De benchmarkprompts en oracles zijn voor beide identiek.

## Resultaten vergelijken

Als beide klaar zijn:

```bash
python3 ~/miyoo-lead5-v1/compare.py
```

De volledige rapporten staan onder `~/miyoo-lead5-runs/swift-*/RESULTS.md` en `~/miyoo-lead5-runs/inkling-*/RESULTS.md`. De gemeten taakduur bevat ook Aider- en testwerk, niet enkel GPU-tokensnelheid.

### Foutafhandeling

- `TRUSTED_ORACLE_PREFLIGHT=PASS (10/10)` bevestigt alleen de nieuwe tests, nog geen AI-winst.
- `INVALID_REFERENCE_ORACLE` of `INVALID_SEEDED_BASELINE` betekent **onbetrouwbare benchmark**, geen falend model.
- `SCOPE_VIOLATION`/`ORACLE_FAIL`/`REGRESSION_FAIL` is een expliciet niet-geslaagd kandidaatresultaat.
- `PASS_UBSAN_ONLY` is géén officieel volledig geslaagd geval.
- Geen ruwe projectlogbestanden of privé-broncode automatisch uploaden.

**Voordat deze benchmark voor score wordt gebruikt**: laat de runner op je eigen repo de 10/10 trusted oracle-preflight halen. Anders moet eerst het testpakket gecorrigeerd worden; verander nooit stilzwijgend de regels halverwege de Swift-versus-Inkling-vergelijking.

## Onafhankelijke blinde code-review na beide runs

De uitvoer bevat per taak een `candidate-vs-original.patch`. Om de codekwaliteit door Yoshi of een andere onafhankelijke reviewer zonder modelnaam-vooroordeel te laten beoordelen:

```bash
python3 ~/miyoo-lead5-v1/make-blind-review.py
```

Dit maakt een **lokaal** `blind-review-*.zip` met A/B-code-diffs en een beoordelingsrubriek. De geheime A/B-modelmapping staat in een **apart**, alleen voor jezelf leesbaar bestand. Deel dat bestand **niet** met de reviewer vóór zijn beoordeling. Er wordt niets automatisch verstuurd. De diff bevat mogelijk code uit de privé-repository; deel het ZIP uitsluitend met bevoegde projectleden.

De onafhankelijke review is **NIET RUN** totdat iemand de code echt heeft beoordeeld. Een score 5/5 van de automatische oracles is geen garantie op de beste architectuur of veiligheid.
