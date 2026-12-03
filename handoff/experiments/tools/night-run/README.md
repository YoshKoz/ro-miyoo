# RO Miyoo nachtsupervisor

Deze service is bedoeld voor `~/projects/ro-miyoo-night-20261130` op branch `ai/g14-night-20261130`. Hij hergebruikt de geïnstalleerde Atlas v4-startscripts, llama.cpp-aanroepen, negatieve reviewcontrole en Podman-verifier. De bestaande Atlas-routes voor commits en pushes worden niet aangeroepen. Bronwerk vindt plaats in geïsoleerde snapshots van de afgesproken werkmap. Geverifieerde patches blijven als `candidate.patch` bij hun checkpoint staan.

## Start vanuit een normale WSL-terminal

```bash
cd ~/projects/ro-miyoo-night-20261130
bash tools/night-run/start.sh --preflight
bash tools/night-run/start.sh --probe-codex
bash tools/night-run/install.sh --start
```

De preflight controleert de exacte geïnstalleerde Swift- en Inkling-tags bij Ollama, het Swift MTP-bestand, het Inkling-blobpad, de Atlas-scripts, llama.cpp en de bestaande verifier-image `ro-g14-verifier:step1`. De service haalt geen modellen of containerimages op. Voor de Codex-proef moet de geïnstalleerde CLI buiten de huidige sandbox een werkende authenticatie hebben. De proef slaagt alleen bij een voltooide CLI-turn met `RO_MIYOO_DIAGNOSTIC_OK`.

Vóór 07:10 is de eerste taak `startup-swift-inkling`. De supervisor injecteert een fout in een geïsoleerde kopie van `tools/atlas_graph.py`, bevestigt RED met de repositorytest, laat Swift de fout herstellen en vraagt Inkling om zowel een defecte controlepatch als de kandidaat onafhankelijk te beoordelen. De tweede taak `startup-next-task` voert de bestaande mapcheck-regressietest uit, ook wanneer de eerste taak wordt geblokkeerd. Als de 07:30-grens al voorbij is, kan dezelfde echte lokale cyclus vooraf apart worden uitgevoerd met `bash tools/night-run/start.sh --smoke-only`. Die proef gebruikt de afzonderlijke map `service/smoke/`.

## Status, herstel en veilige stop

```bash
systemctl --user show ro-miyoo-night.service -p ActiveState -p SubState -p MainPID -p NRestarts
journalctl --user -u ro-miyoo-night.service -n 50 --no-pager
cat build/night-20261130/service/heartbeat.json
cat build/night-20261130/service/TASK_QUEUE.json
cat build/night-20261130/service/MODEL_USAGE.json
systemctl --user stop ro-miyoo-night.service
```

Controleer vanuit een tweede, normale WSL-terminal of `heartbeat.json` blijft vernieuwen nadat de launcher is afgesloten. Voer de gecontroleerde watchdogproef uit wanneer `task` in de heartbeat leeg is.

```bash
systemctl --user show ro-miyoo-night.service -p MainPID -p NRestarts
systemctl --user kill --kill-whom=main --signal=STOP ro-miyoo-night.service
sleep 60
systemctl --user show ro-miyoo-night.service -p MainPID -p NRestarts -p ActiveState
cat build/night-20261130/service/heartbeat.json
journalctl --user -u ro-miyoo-night.service -n 30 --no-pager
```

Een watchdogproef slaagt als systemd de gemiste watchdogmelding registreert, de PID verandert, `NRestarts` oploopt, de heartbeat hervat en de afgeronde taken in de queue behouden blijven. De service gebruikt een 45-secondenwatchdog en groepeert subprocessen in dezelfde service voor opruiming bij stop of herstart. Een gestarte taak met onbekend resultaat krijgt na herstel `BLOCKED`, met behoud van uitvoer. De volgende taak kan doorlopen. WSL of Windows onderbreekt de service bij een VM- of systeemstop. Deze configuratie wijzigt de Windows-slaapstand niet.

Na bewezen herstel van een CLI- of accountblokkade kan de fase-3-proef opnieuw worden vrijgegeven. De nachtelijke escalatieteller en taakcheckpoints blijven bewaard.

```bash
systemctl --user stop ro-miyoo-night.service
bash tools/night-run/start.sh --probe-codex
bash tools/night-run/start.sh --resume-codex
systemctl --user start ro-miyoo-night.service
```

Gebruik `systemctl --user disable --now ro-miyoo-night.service` om ook de automatische start uit te schakelen.

## Taken en ochtendoverdracht

De service vult de ingebouwde opstartwachtrij aan met `build/night-20261130/service/queue.json` wanneer dat bestand aanwezig is. Het bestand is een JSON-array, met stabiele unieke taak-ID's. Voor een programmeertaak geef je `phase` (`local` of `codex`), `issue`, `files` (maximaal twee bestaande bronbestanden), `test` (een bestaande Python-repositorytest), `goal`, `red_marker` (de herkenbare falende test), en `coordination_checked: true` op. Voor een lokale taak kan `escalate: true` een incidentele diagnose toestaan. De supervisor controleert actuele issue-status en assignees en laat de kaart- en Atlas-issues bij hun eigen werkstroom. Adviezen, issuebeschrijvingen en modeltekst worden nooit als shellopdracht uitgevoerd.

De supervisor begint geen lokale taak vanaf 07:10. Vanaf 07:30 Europe/Amsterdam hoort de checkpointgestuurde CLI-proef `RO_MIYOO_PHASE3_OK` te geven. Bij succes verwerkt de service eerst de geschikte `codex`-taken in de queue. Daarna selecteert hij uit `OPEN_ISSUES.json`. Issues met een assignee, aanwijzingen voor actief werk of een overeenkomende remote branche worden overgeslagen. De planner kan alleen een afgebakende taak aanbieden met bestaande bronbestanden en een bestaande repositorytest. Het voorstel gaat naar `planned.json` en pas na een aangetoonde RED-fout begint het programmeerwerk in een aparte snapshot. Er is geen totaalmaximum op zulke fase-3-taken.

Service- en taakstatus staan in `state.json`, met afzonderlijke logs in `runs/`. Nachtelijke CLI-diagnoses gebruiken maximaal vier persistente reserveringen, maximaal één per issue en maximaal tien minuten per reservering. De fase-3-tijdgrens is vast voor deze specifieke nacht.

## Getest vanuit Codex

De lokale contracttests gebruiken echte fixturetests en een afzonderlijk nep-CLI-proces voor de tijdgrens, checkpointoverdracht, subprocess-timeout, herstel en voortgang na falen. De live systemd-gebruikersbus, beide modellen, daadwerkelijke CLI-authenticatie en een gestarte watchdog zijn in de Codex-sandbox geblokkeerd. De externe controles hierboven leveren dat bewijs.
