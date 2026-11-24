# VIS-033 — hostimplementatie en afzonderlijke fysieke kandidaat

Geteste broncommit: `3fc6955fd3ca1158ede10d8b7dc0d8693ba35eb6`.
Basis/main tijdens uitvoering en vóór publicatie: `d14090ab0b700e4ace33267959113bb5ae8f7a5a`.
Eigenaar: codex-vis033-20261120, branch feat/vis033-camera-decor, [PR #107](https://github.com/YoshKoz/ro-miyoo/pull/107).
Latere wijzigingen in dit PR zijn documentatie/bewijs; productiebronhashes staan in final/source-sha256.json.

## Resultaat en uitgevoerde controles

- **PASS:** GCC/Clang -Werror standaardsuites, directe hostcheck, echte content199/199, shops en UI32/32.
- **PASS, afzonderlijke scope:** acht synthetische goldenbeelden per compiler, geen baselinewijziging. Beide raw-only runs hebben exit2 wegens precies de twee ontbrekende echte-contentgevallen; hun status is EXPECTED_NONZERO, geen volledige UI-PASS. De echte UI-run hierboven slaagt apart.
- **PASS:** tien decorconversietests normaal en -O. Matrixtests omvatten invoerweigering en echte cachetest, normaal/-O. 784 white-box cachechecks: 256 rotaties in beide richtingen, warmhergebruik, hard-budgetverdringing, ontbrekende view, verkeerde PNGmaat, free/reload. Alle ASan/UBSan-eindruns gebruiken detect_leaks=0; geen leak-PASS.
- **PASS:** SDKverify, strikte ARM-gamebuild en 540 echte enginechecks onder QEMU Cortex-A7. Dit is geen SDL/backend-/apparaatuitvoering.
- **PASS:** packageclosure en byte-/UTF-8-identiteit via de werkelijk gebonden playtestkit; kandidaat bevat geen persoonlijke saves. Kitvalidator blijft bewust BLOCKED op daadwerkelijke fysieke observaties. kit-binding-final.stdout bewaart alle pendinggevallen.
- De eindrunner bevat 20 commandogroepen: 18 exit0 en twee afzonderlijke verwachte raw-golden-exit2. Kitbinding is aanvullend apart uitgevoerd met argv/cwd/start/eind/exit in kit-execution.json. Aanvullende bord-/ShellCheck-/documentcontroles staan in auxiliary.json.

## Bron, beelden en cache

14 kaarten geconverteerd; alle decorbestanden zijn door de echte C-parser geaccepteerd binnen hun eigen RMAP-grenzen (conversion/actual-map-bounds.json). Alle **9202 verwezen PNGs** hebben de juiste metadata en slagen voor Pillow verify. PNG-data alleen: **475842220 bytes** voor de veertien kaarten samen. Het installatie-ZIP is circa 534MiB. Historische prefix/excludefilters blijven intact; dit bewijst geen volledige visuele dekking van alle bronmodellen of alle 14 kaarten.

Vijf named checkpoints (checkpoints.json), elk acht yawhoeken, met echte nieuwe save-API-fixture + roundtrip. **40 vóór, 40 na en 40 legacycontroleframes** werkelijk vastgelegd. Alle 40 legacyframes blijven bytegelijk met de nieuwe renderer en oude assets; 38 van 40 beelden veranderen met de nieuwe assets. Contactbladen van alle vijf locaties en cardinale hoeken handmatig bekeken: gevel-/trap-/muuraanblikken volgen de camera; dit is gerichte hostbeoordeling, geen fysieke eigenaaracceptatie. Geen decor-missing/size-mismatch in de nieuwe 40 captures. Oorspronkelijke frames/contactbladen blijven privé.

Per checkpoint drie rotatiecycli (120 nieuwe camerastanden, elk koude/eerste + warme tweede frame): **0 extra decorloads op iedere tweede ongewijzigde frame**. Hoogste resident RDE4 RGB565 in deze gevallen: **2984626 bytes**. Host-warmmedianen circa 0,44–0,64ms en coldmax circa 21ms zijn x86-hostmetingen, geen Miyoo-FPS-garantie. Harde 6MiB-grens betreft uitsluitend resident decor-RGB565, niet metadata, PNGdecode of totale RSS. De originele synthetische kleurgeometrie/as-/ankerproeven blijven assetvrij.

988 oorspronkelijke clientbroninputs opnieuw gehasht: ongewijzigd. De bestaande 4d9a-kandidaat blijft bytegelijk, inclusief ZIP en binary (preservation.json). Geen engine/core.c, jobs, saveformaat, main.c, ui.c, test_ui_golden.h, AI-config, originele Windows-/primaire WSLrepo of apparaat gewijzigd. PR105/106 blijven afzonderlijk; geen gecombineerde testclaim voor hun nog niet gemergede wijzigingen.

## Herhalen en overdracht

Lees eerst actuele main docs/SAMENWERKING.md. Gebruik bestaande NumPy/Pillow-omgeving en host SDL2/TTF. `bash build.sh test` bevat nu de cachecheck indien de bestaande dependencies beschikbaar zijn; `bash build.sh decor-check` voert die expliciet uit. Normale/-O scripts en exacte argv/env/cwd/tijden/exits staan in final/executions.json. support/ bevat de gebruikte uitvoerrecepten met lokale paden; gebruik daarvoor een eigen nieuwe private outputmap, geen bestaand bewijs overschrijven. tools/decor_view_matrix.py weigert bestaande outputmappen.

Ontwerp: [vis033-decision](../../../docs/archive/vis033-decision.md). Plan: [VIS-033](../../../docs/archive/VIS-033-WERKPAKKET.md). Eigen private kandidaat/kit: `/home/g14-user1/vis033-private/20261120/candidate-handoff-final/`; ZIP in de eigen werkmap build/. Voorbereide downloadbundel: Windows-workspace outputs/vis033/download/. **Nieuwe GitHub-upload BLOCKED:** automatische review wees de extra referentiebeelden/checkpoint-saves af wegens ontbrekende afzonderlijke expliciete toestemming. Nog geen nieuwe release gepubliceerd. De eerdere private release blijft beschikbaar en intact.

Device-AI/Yoshi: eigen expliciet benoemde kandidaat/app, alle vijf checkpoints×acht hoeken, 7→0/0→7, snel draaien/reizen, deur-/trap-/speler-/NPC-/portalocclusie, echte koude/warme framekosten en totale peak RSS/HWM. Let op verminderde rasterresolutie bij zeer grote modellen. Gewild zwart buiten de interieurvloer is geen automatisch defect. Voer ook de bestaande fysieke kitgevallen uit en bevestig observaties als Yoshi; geen automatische PASS. Nieuwe kandidaat heeft standaard Onion-icoon (optionele icon.png ontbrak), wat de speelbaarheid niet bewijst of verhindert.

**NOT RUN:** werkelijke Miyoo-start/FPS/RAM/audio/fysieke acceptatie en volledige visuele beoordeling van alle 14 kaarten. VIS-033 blijft open op het apparaatbewijs; hostbron kan afzonderlijk worden gereviewd/geïntegreerd.
