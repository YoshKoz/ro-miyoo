# RO-Miyoo OpenCode Chain v1.1 — edit-diagnose en retry

Dit pakket vervangt v1 nadat drie runs exit=0 zonder edits opleverden. De runner heeft een permissie-wijziging: `edit` staat toe in de **wegwerpcontainerwerkmap**, maar de controller accepteert daarna uitsluitend precies één toegestaan gewijzigd testbestand en exact één nieuwe unittest. De container heeft geen `.git`, geen netwerk, geen shellrechten en geen GitHub-credentials. De originele `~/ro-ai-work` wordt niet aangepast.

De CLI draait met `--format json` zodat het agentlog aangeeft of er toolaanroepen of weigeringen waren. Een nul-wijziging wordt `NO_EDIT`, niet `PASS`. De eerdere mislukte statusmap wordt door het afzonderlijke `retry-pilot.sh` **gearchiveerd** (nooit verwijderd).

## Installatie (eenmalig)

Download ZIP naar `C:\Users\G14-user1\Downloads`:

```bash
mkdir -p ~/ro-opencode-chain-v1.1
unzip -oq /mnt/c/Users/g14/Downloads/ro-opencode-chain-v1.1.zip -d ~/ro-opencode-chain-v1.1
python3 ~/ro-opencode-chain-v1.1/ro-opencode-chain-v1.1/chain.py --selftest
```

## 3-takenpilot opnieuw uitvoeren, vorige resultaten bewaren

```bash
bash ~/ro-opencode-chain-v1.1/ro-opencode-chain-v1.1/retry-pilot.sh
```

Deze wrapper controleert of er nog een controllerlock of actieve `chain-*` container is, verplaatst `~/ro-opencode-chain-state` naar een unieke archiefmap en voert alleen de drie eerste taken opnieuw uit. Hij bouwt geen image, downloadt geen modellen, en doet geen commits of pushes. Hij opent zo mogelijk de nieuwste Windows-log.

**Stop als je niet zeker weet dat er geen oude controller meer actief is.** `retry-pilot.sh` weigert bij een lock of actieve chain-container. Als een model na de permissiecorrectie nog steeds geen tool-edit doet, inspecteer `~/ro-opencode-chain-state/attempts/T01/agent.log` op `error`, `denied`, `tool`, `permission`, of model-incompatibiliteit. Niets in dit pakket geeft toestemming voor het automatisch uitvoeren van de overige 17 taken.

## Grenzen

Het verlenen van bewerkingsrechten binnen de tijdelijke snapshot is een pragmatische reparatie, **geen bewijs van de oorzaak** van de eerdere nul-wijziging. Een verkeerd model/provider tool-call formaat kan hetzelfde symptoom geven. Daarom bevat deze versie gedetailleerdere agent-logs en stopt de pilot zichtbaar wanneer niets is veranderd.
