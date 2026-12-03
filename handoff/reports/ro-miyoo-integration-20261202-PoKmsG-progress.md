# RO-Miyoo lokale integratie

Werkboom: /home/g14/projects/ro-miyoo-integration-20261202  
Branch: integration/loc-ag-20261202  
LOC-oplevering: be56bda4eb0a3fca6a2ca86032ca4cedef9f8135  
TECH-BASE: a65dafc20e09976096d392a17bb382174f067c96  
Antigravity snapshot: 823adbf44120941c0d4e725ec45d84d5b5e6e68e  
Scope: uitsluitend integratiewerkboom en nieuw lokaal testbewijs. De andere werkbomen zijn behouden.

## Bronnen en keuzes

De gezamenlijke Antigravity-basis is 1f8b682. AG-NM-01–07 en AG-NH-01–05 zijn al aanwezig. De integratie neemt 13d94de, 51a1118, 18ba515, 74b1b39, 1cf5491, 5da1408 en 8f81f37 mee. De laatste twee Antigravity-commits herimplementeren LOC-werk, zie de vergelijking hieronder.

De acht afzonderlijke LOC-diffs zijn byte voor byte vergeleken met Gemma4-bewijs en de opleverbestanden op ai/loc-verified. De oorspronkelijke regressies en nieuwe checks worden onafhankelijk nagelopen. Git-gebruikersnaam en no-reply-adres zijn bevestigd aan de hand van de lokaal gekoppelde GitHub-account-ID en bestaande commit 1f8b682. De repo-lokale configuratie is vanaf deze integratie gecorrigeerd.

## Acceptatie van de LOC-commits

| Taak | Oplevercommit | Inhoud en gecontroleerd bewijs |
|---|---|---|
| LOC-01 | ed6dec1 | Eén fixturelimiet. Oude fout op mob 2014 vastgelegd. 13/13 pipelinechecks na toevoeging van Antigravity’s RIT2-test. |
| LOC-02 | 17aed61 | Exacte level- en statgrenzen, aangeroepen vanuit main. 441/441 op host en ARM. |
| LOC-03 | 14a8500 | NPC-variabelen met type, scope en index. Geldige en afgeknotte v9-saves, 14 tests. Ook een echt door de C-engine geschreven v9-bestand gelezen. |
| LOC-04 | f180947 | Read-only contract, echte clienttabel, 208 gehashte MP3-bestanden. Na het delen van het selectieprofiel blijft elke mapuitkomst gelijk. |
| LOC-05 | aa01f5f | Gevalideerde testgrenzen voor ID, potions, gewicht en stack. UBSan-baseline toont signed integer overflow. 65/65 op host. |
| LOC-06 | ef132e7 | Vier aanvullende randgevallen voor warpgebied, startgebied en afgeknotte bestanden. 14/14. |
| LOC-07 | e8353e5 | NULL, ongeldige jobs, schaling en buffergrenzen. 84/84 op host en ARM. |
| LOC-08 | 43917d5 | Compiler en echte C-VM, met aparte regressies voor beide overlaprichtingen, scopes, indices en uitputting. 21 compilerchecks en 66/66 VM-checks op host en ARM. |

De Gemma4-verdicts en oorspronkelijk geteste diffs zijn gecontroleerd tegen alle acht individuele Git-objecten. De oorspronkelijke bestandsinhoud is behouden, met een gecontroleerde samenvoeging van tests in de DB-fixture en het gedeelde selectieprofiel voor de audio-audit.

## Geïntegreerde Antigravity-series

| Commit | Werkpakket | Opgenomen inhoud |
|---|---|---|
| 13d94de | AG-NM-03/04/05/07 review | Kaart-ID’s, calls voor pickup/skill-SFX en HUD/lootweergave. |
| 51a1118 | AG-OM-01 | RIT2-uitrusting en kaarten, inclusief v1-fallback en DB-test. |
| 18ba515 | AG-OM-02 | Singleplayer-mobselectie en begrensde spritecache. |
| 74b1b39 | AG-OM-04 | Uitrustingssprites met .act-ankers en tests voor acht richtingen. |
| 1cf5491 | AG-OH-01 | RPK1/RDPX-packer, decoder en PNG-fallback. |
| 5da1408 | AG-OM-03 | Alberta-, all_sp-profielen en resnametable-aliassen. |
| 8f81f37 | AG-OH-03 | Uitbreidbare opt-in v10-save en v2–v9-lezer. De normale writer blijft v9. |

188a49e overlapt LOC-02/03/05/06/07. De bestaande LOC-grenstests behouden de preciezere verwachtingen, de overflow-reproducer en de correcte v9-scope-ID’s. 823adbf overlapt LOC-08. De bestaande versie behoudt sparse bereiken, typevalidatie en atomaire capaciteitsafhandeling. Deze twee commits zijn daarom als dubbel werk beoordeeld.

## Herstelde integratieproblemen

- Drie gerichte v10-baselinefouten verdwenen na het herstellen van kaartverlies, het herstellen van HP-caps na alle bonussen en het overnemen van pet- en vaardigheidsgegevens in het v9-compatibele pad.
- Het all_sp-profiel faalde buiten de repository. De catalogus wordt nu via het scriptpad gevonden en selectieproblemen stoppen de conversie voordat bestanden worden gemaakt.
- PACK_DECOR=1 genereerde de pack al, maar de staging kopieerde die niet. Een schone staging bevat nu één archief met 25 indices. Bij een ontbrekende index of een onverenigbaar bestaand archief stopt staging met een fout.
- Swift beoordeelde de v10-kaartsynchronisatie. Gemma4 keurde de toegepaste save-, regio- en packstaging-fixes goed. De prompts, volledige antwoorden en GPU-metingen staan lokaal bij dit rapport.

## Assetidentiteit en uitkomst

- Stagebron `/home/g14/ro-miyoo-shared/versions/g14-25map-candidate-01-with-bgm/assets`. Alle 27.711 bestanden komen overeen met manifest SHA-256 `9355b0084142bd86ea562eb13c32864cdaefa0c61a66462b3588761eb6c237a9`. De kandidaat is lokaal gekopieerd voor QA.
- PASS mapcheck en region_gate op alle 25 mapparen. PASS shops en echte Prontera-route, 35/35. De onafhankelijke BGM-audit telt 522/526 maps, 125 gebruikte tracks en 0 ontbrekende gekoppelde tracks.
- PASS 25-map decorpack. 706,83 MiB verdeeld over 26.051 losse views naar 126,49 MiB in 26 bestanden. 26.051/26.051 views gedecodeerd binnen de C-cachegrens. 32 hostbeelden in acht camerastanden op twee checkpoints, met zowel losse als verpakte decor.
- PASS nieuwe RIT2 op echte rAthena-bron 1ca3e7700939ea40120cb51a777f8681ba5e84ae. 3.176 items en 526 mobrecords gegenereerd. Het C-runtimeprobe controleerde de mobtelling, wapenaanval, headgear-view en kaarttype. De 25-map NPC-conversie compileerde 315 scripts. De 27 weggelaten vermeldingen zijn GM-schakelaars of guildvlaggen. Ongeïmplementeerde commando’s staan in npc-25.json.

## Resterende blokkades

- Het volledige contenttestresultaat op deze 25-mapkandidaat is FAIL 591/600. Dezelfde negen B01-fouten zijn gereproduceerd op de LOC-basis met dezelfde assets. Prontera, prt_in, prt_fild02, Izlude, prt_church en prt_castle hebben geblokkeerde NPC-standplaatsen of onbereikbare NPC’s. De geïntegreerde code introduceert hier geen nieuwe fout.
- Voor 526-map gameplay ontbreekt een volledige gevalideerde runtime-assetset. De gevalideerde catalogus- en mobselectie dekken 526 entries, de echte route-, map- en renderproeven dekken de 25-mapkandidaat.
- Fysieke Miyoo-validatie, RAM-budget en framerate op het apparaat: NOT_RUN.

## Eindcommit en definitieve toetsing

Commit `f8361bb5b4571e69f6be8a99417867de0af7aa2c`. Geteste Git-boom `a9fccd838338edd79610e9e94b141ced9a1ce2ef`.

- PASS `CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test` met ASan/UBSan. Zie committed-host.log.
- PASS `CC=gcc bash tools/hostcheck.sh`, inclusief SDL- en negatieve regressies. Zie committed-hostcheck.log.
- PASS `ARM_CORE_ONLY=1 bash build.sh armtest` met G14 SDK 20261120 en Cortex-A7/QEMU. 1.025 checks in zes suites. Zie committed-arm.log.
- PASS afzonderlijke volledige C-NPC-VM 66/66 op host onder ASan/UBSan en 66/66 op Cortex-A7/QEMU.
- PASS strikte world_graph op de 25 omgezette kaarten. 25/25 bereikbaar, 220 interne warps en 31 warps naar buiten de stage.
- FAIL `bash build.sh content` op exact deze commit, 591/600. Verschilanalyse met de LOC-baseline toont woordelijk dezelfde negen verwachte B01-fouten. committed-npc-placements.log bevat map en cel van alle 25 geblokkeerde NPC-standplaatsen, waarvan 13 zonder bereikbare buurcel.
- Echte uitrustingsoverlays ontbreken in deze assetkandidaat. De acht richtingen, ankeruitlijning, Z-volgorde en cache zijn gecontroleerd met C-renderfixtures. Fysieke Miyoo blijft NOT_RUN.
- Repository-lokale Git-identiteit is jaaperror met het geverifieerde GitHub no-reply-adres. Bestaande commits, TECH-BASE, ai/codex, ai/loc-verified, Antigravity en main behouden hun eerdere SHAs.
