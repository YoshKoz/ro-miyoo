# RO-Miyoo lokale uitvoering

Goedgekeurde TECH-BASE: `a65dafc20e09976096d392a17bb382174f067c96`. Brondir `ai/codex`: `e7d3e45` met bestaande ongecommitteerde wijzigingen. Antigravity read-only bekeken op `74b1b39`. De enige geconfigureerde remote is Yoshi upstream. Er is geen ontwikkelremote om te fetchen. ARM/host-fixtures zijn geen fysieke Miyoo-test. Eigenaar van deze scopes: Codex/G14, lokaal en sequentieel.

| Pakket | Scope | Status |
|---|---|---|
| LOC-01 | DB-fixture | PASS. Exacte pilotdiff lokaal gecommit. Python 12/12, strict host en hostcheck PASS, Gemma4 APPROVE. SHA: zie LOC-01/commit.sha. De Antigravity-wijziging raakt alleen latere tests in hetzelfde bestand. |
| LOC-02 | #165, engine/test_jobs.c | PASS. Poging 0 gereproduceerd en functie aangesloten met correcte fixtures. Strict host, hostcheck, ARM/QEMU (441 jobchecks) en Gemma4 APPROVE. SHA: zie LOC-02/commit.sha. |
| LOC-03 | #166, ROMS v9 dump | PASS. v9 NPC-variabelen met type/scope/index en afkapping; FAIL (37 subchecks) → PASS (14 tests), strict host, hostcheck, gegenereerde v9 save en Gemma4 APPROVE. SHA: zie LOC-03/commit.sha. |
| LOC-04 | #161, tools/bgm_coverage.py | PASS. Originele clienttabel, 526 maps, 522 gedekt, 4 ongekoppeld, 125 gebruikte tracks aanwezig, 208 MP3-bestanden gehasht, 0 ambigu. Contract, strict host, hostcheck, Gemma4 APPROVE. SHA: zie LOC-04/commit.sha. |
| LOC-05 | #166, engine/core.c en engine/test_items_systems.c | PASS. Nieuwe grens- en gewichtstests vonden signed overflow: UBSan FAIL → 65/65 ASan/UBSan PASS. Strict host, hostcheck, gerichte ARM/QEMU en Gemma4 APPROVE. SHA: zie LOC-05/commit.sha. |
| LOC-06 | #161, tools/test_region_gate.py | PASS. Vier nieuwe randgevallen, Python 14/14, strict host, hostcheck en Gemma4 APPROVE. SHA: zie LOC-06/commit.sha. |
| LOC-07 | #165, engine/test_passives.c | PASS. NULL/ongeldige jobs, 1/25/50 en begrensde uitvoer. Strict host, hostcheck, 84/84 checks op ARM/QEMU en Gemma4 APPROVE. SHA: zie LOC-07/commit.sha. |
| LOC-08 | #163, npcvm.c, test_npcvm.c, ro_npc.py en test_ro_npc.py | PASS. Compiler 21/21, C-VM baseline FAIL → 66/66 op host en ARM/QEMU. Strict host, hostcheck, ARM-core en Gemma4 APPROVE. SHA: zie LOC-08/commit.sha. |

## Herstel en verificatie

- LOC-02 poging 0 was een volledige Swift-uitvoer (9.176 prompttokens, 1.828 uitvoertokens). -Werror vond de ontbrekende aanroep. Het aansluiten van de originele patch bewees 19 onjuiste verwachtingen. De drie herstelreacties noemden engine/job.c en leverden geen toegepaste patch.
- LOC-03 verloor de vier eerdere Swift-antwoorden aan het contextplafond (done_reason=length). De implementatie volgt de writer en loader uit engine/core.c. Een tweede test maakte een v9-save met werkelijk door de C-engine geschreven NPC-variabelen en las beide waarden terug met de Python-tool.
- De conservatieve byte-raming van de geïnstalleerde gate wees de eerste LOC-02-review af. Review van de compacte invoer slaagde. De grotere diffs gingen rechtstreeks naar Ollama met de bestaande gate voor transport, validatie en bewijsopslag. Elke succesvolle Gemma4-review gebruikte het daadwerkelijk toegepaste diff.
- De Aider-checkpoints en de ongecommitteerde runnerbestanden zijn behouden. De afzonderlijke lokale verificatiecommits en het overzicht hieronder zijn het bewijs voor deze uitgevoerde reeks.

## Lokale oplevering

Werkboom `/home/g14/projects/ro-miyoo-loc-verified`, branch `ai/loc-verified`, eindcommit `be56bda4eb0a3fca6a2ca86032ca4cedef9f8135`.

| Pakket | Verificatiecommit | Oplevercommit | Gewijzigde bestanden |
|---|---|---|---|
| LOC-01 | `ed6dec1e498e8bdf358858ceef131c5a4ba4cd80` | `ed6dec1e498e8bdf358858ceef131c5a4ba4cd80` | `tools/test_ro_db_pipeline.py` |
| LOC-02 | `337ea0f8371185ac150158d3cb17ce39d548d13f` | `17aed617020d879e8de174827870269e368ef615` | `engine/test_jobs.c` |
| LOC-03 | `aa12ab987335152696678043e18ff471edebc376` | `14a85006614cef92797ebbff7789fcd2980c148a` | `tools/ro_save_dump.py tools/test_save_dump.py` |
| LOC-04 | `30ffce0bad1e937ef3a12465855f89a71a90f148` | `f180947ce4afcb115e4f12a07816f38cce076788` | `tools/bgm_coverage.py` |
| LOC-05 | `3b309f3b8591294b68207d288c1ae814c9fb3b12` | `aa01f5f833bc9b0470b41f5230e4c632259a0f45` | `engine/core.c engine/test_items_systems.c` |
| LOC-06 | `c3ae30f3d8dd1db107aef6a1cf434719820115ec` | `ef132e755a7d42b614f280ddb53ecd952afbdf34` | `tools/test_region_gate.py` |
| LOC-07 | `901374b0e526d9c30d1cb2bb953fb5c2fa18d1f6` | `e8353e59d30eee6ffe46bdc2160c67661aab77e6` | `engine/test_passives.c` |
| LOC-08 | `1c85117c81add5252d3bc3b2bc3752a340cc83f8` | `43917d534cc708c71cc1358d9175c98a9c671317` | `engine/npcvm.c engine/test_npcvm.c tools/ro_npc.py tools/test_ro_npc.py` |

De bestanden van elk pakket komen byte voor byte overeen met de afzonderlijk gereviewde commit. Checkpoint, commando’s, exitcodes en modelbewijs staan per pakket in de bijbehorende LOC-map.

## LOC-04 bronpreflight

- Client-BGM uit `/mnt/c/Users/g14/Documents/GitHub/BGM`. Manifest van alle 208 MP3-bestanden in `LOC-04/bgm-sha256.txt`, manifest-SHA-256 `007e135e69a77a7d25f74a3f8a34bb2cd6a089137a120713db76fdd847692369`.
- Alleen `data/mp3nametable.txt` uit `/mnt/c/Users/g14/Documents/GitHub/data.grf` opnieuw uitgepakt in de bewijsdirectory. De uitgepakte tabel kwam exact overeen met beide gearchiveerde tabellen. Tabel-SHA-256 `556439ef129163b3bae24166299e8e629aee240cf6752c234cbea2dc17f32f51`, GRF-SHA-256 `04e7ed042187e35f28d3d8d1d583899e0f59ec738020590130736f6617edcfbc`.
- `catalog/world.json` SHA-256 `0cd0f666c23c28e5785f1056fdfd89f86651fec56f5238921dc5bb2608a1fc8d`. Vier maps zonder ingang in de clienttabel: `force_4-1`, `force_5-1`, `job_sword1` en `que_san04`.

## Overdracht

- Latere Antigravity-HEAD `1cf5491e50374627ff5d9445510ca0449d46ff7d` is read-only geraadpleegd. De twee gedeelde bestanden hebben verschillende wijzigingshunks. De leveringsbranch blijft op de goedgekeurde TECH-BASE.
- Recompileer eerder gebouwde RNPC-bestanden die `copyarray` bevatten om de nieuwe arrayreferenties in de bytecode op te nemen. De gepinde rAthena-bron bevat geen aanroepen onder `npc/pre-re`. De VM-controles voeren gegenereerde scripts uit op host en ARM.
- Fysieke Miyoo, geïnstalleerde real-map gameplay, visuele controle en deviceprestaties staan op NOT_RUN voor deze reeks. De audio-audit controleert bestanden en clientkoppelingen. Er is geen externe afhankelijkheid voor het afronden van de acht kaarten.

## Resultaten op de gecombineerde commit

- PASS `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test`. ASan en UBSan actief. 441/441 jobchecks, 65/65 itemchecks, 84/84 passive-checks, 21/21 compilerchecks en 66/66 NPC-VM-checks. De cachetest die zonder helper werd overgeslagen, slaagde later in dezelfde run met de helper.
- PASS `CC=gcc bash tools/hostcheck.sh`. SDL-hostintegratie en negatieve controles geslaagd.
- PASS `ARM_CORE_ONLY=1 bash build.sh armtest` met G14 SDK 20261120. 1.009 ARMv7/QEMU-kernchecks.
- PASS afzonderlijke ARMv7/QEMU NPC-VM-test, 66/66 checks.
- PASS `python3 tools/test_ro_db_pipeline.py -v` (12/12) en `python3 tools/test_region_gate.py -v` (14/14).
- PASS BGM-audit op de gecombineerde commit. Zelfde 522/526 dekking, 125 gebruikte tracks aanwezig en 0 ambigue koppelingen.
- PASS tests voor de bestaande runner en gate in de Codex-werkboom (9 en 8 tests).

## Hercontrole op 2 december 2026

HEAD van de oplevering `be56bda4eb0a3fca6a2ca86032ca4cedef9f8135`. TECH-BASE `a65dafc20e09976096d392a17bb382174f067c96`. Werkboom van de hercontrole `/home/g14/.local/state/ro-miyoo-aider/codex-execution-VvFupC/recheck-0dCqsI/work`.

- LOC-02 FAIL gereproduceerd met de ongewijzigde Aider-patch en `-Werror=unused-function`. De gecommitte reparatie activeert de functie en slaagt met 441/441 onder UBSan.
- PASS `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test`, `CC=gcc bash tools/hostcheck.sh` en `ARM_CORE_ONLY=1 bash build.sh armtest` met G14 SDK 20261120. ARM-kernsuite 1.009 checks.
- PASS gerichte ARMv7/QEMU-regressies voor items (65/65) en NPC-VM (66/66). PASS afzonderlijke Python-tests voor DB-pipeline (12), save-dump (14), region gate (14) en NPC-compiler (21).
- PASS LOC-04 BGM-audit 522/526, 125 gebruikte tracks. Alle 208 MP3-hashes kwamen overeen met het bronmanifest. De catalogus en clienttabel zijn dezelfde als bij de oplevering.
- De gereviewde diffs van alle acht afzonderlijke commits komen byte voor byte overeen met het modelbewijs. De opleverbestanden hebben dezelfde inhoud.
- De oude Aider-statussen en wachtrij zijn gearchiveerd onder `before-reconciliation` in de hercontroledirectory. De pogingen en foutlogs staan nog op hun oorspronkelijke locaties. Het dashboard toont acht afgeronde kaarten en nul blokkades.
- De launcher toont LOC-01 afzonderlijk als PILOT_PASS. De pilotfix staat op de opleveringsbranch. De ingestelde TECH-BASE blijft de oorspronkelijk goedgekeurde basiscommit.
- Fysieke Miyoo-tests blijven NOT_RUN.

Hercontrolelogs en statusuitvoer staan in `/home/g14/.local/state/ro-miyoo-aider/codex-execution-VvFupC/recheck-0dCqsI`.
