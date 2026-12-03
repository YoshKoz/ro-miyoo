# RO-Miyoo — niet-onderbrekende Swift/Qwen-wachtrij v3

Dit pakket **stuurt geen stop-, kill- of cancelsignaal naar de lopende crossbench of bestaande wachtrijen**. Het sluit aan op dezelfde vergrendelingen die door de huidige crossbench v1.1 en oudere follow-up-versies worden gebruikt.

## Volgorde

1. De originele crossbench v1.1 wordt volledig ongemoeid gelaten totdat deze zelf eindigt. Het wachten kost geen GPU/modelcapaciteit.
2. Nadat de originele run zijn `benchmark.lock` heeft vrijgegeven, maakt dit pakket het Markdown-rapport `ro-miyoo-crossbench-original-review-<datum>.md` in Windows Downloads, plus het bijbehorende `...-data.json` en de originele `...-original-results.md` (als aanwezig). Ook bij een incomplete eerste run wordt een gedeeltelijk rapport opgeslagen; de nieuwe test start dan niet.
3. Alleen met een compleet, toegelaten origineel eindresultaat, minstens drie Swift-patches met beide reviews, hetzelfde broncommit en geslaagde lokale tests/preflight begint de opvolgtest: **Swift 1.5 27B in Aider, Qwen2.5-Coder 14B als enige AI-reviewer**, zes nieuwe PKG-007-foutklassen, netwerkloze Podman-verificatie.
4. Het nieuwe werk krijgt **maximaal 45 minuten totaal** (inclusief preflight, Swift, Qwen-review, calibratie, rapportage). Na afloop worden Swift-resultaten en Qwen-calibratie naar Downloads gekopieerd als ze bestaan.

De nieuwe test mikt op 31 minuten programmeerwerk, met een afzonderlijke bovengrens van 38 minuten voor de Swift-run. De resterende tijd is voor rapportage en een beperkte blinde Qwen-reviewcontrole. De gehele nieuwe worker wordt met `timeout 2690s` en een maximaal 10 seconden durend kill-vangnet begrensd. Alleen **de nieuwe worker zelf** valt onder die tijdslimiet. De originele crossbench wordt door dit pakket nooit aangeraakt of afgebroken.

**Belangrijk bij eerdere v1/v2-wachtrij:** als een oudere vervolg-wachtrij al actief of in de wachtstand staat, start v3 **niet**, meldt `ALREADY_QUEUED` en onderbreekt niets. Een eerdere wachtrij kan andere tijdlimieten of reviewers hebben. Stuur dan de wachtrijlog/status; start niet blind meerdere versies. V3 kan een oudere wachtrij niet vervangen zonder die te wijzigen of te beëindigen, en doet dat dus niet.

## Installatie

Download `ro-swift-followup-v3.zip` naar Windows Downloads en voer dit in een **tweede WSL-terminal** uit:

```bash
mkdir -p ~/ro-swift-followup-v3
unzip -n /mnt/c/Users/g14/Downloads/ro-swift-followup-v3.zip -d ~/ro-swift-followup-v3
APP="$HOME/ro-swift-followup-v3/ro-swift-followup-v3"
python3 "$APP/test_local.py" && python3 "$APP/test_followup.py" && \
{
  LOG="/mnt/c/Users/g14/Downloads/ro-swift-queue-v3-$(date +%Y%m%d-%H%M%S).log"
  nohup bash "$APP/queue.sh" >"$LOG" 2>&1 < /dev/null &
  echo "Wachtrij PID=$! log=$LOG"
}
```

De queue bewaart zijn eigen log, met `QUEUED`, `ORIGINAL_REPORT_READY`, `SWIFT_START` en `SWIFT_FOLLOWUP_EXIT`. De wachtrij gebruikt geen SSH, geen GitHub-schrijfopdrachten, geen downloads en geen persoonlijke Ragnarok-clientdata. Een normale `PASS_REVIEWED` is alleen een lokale kandidaatpatch, geen goedkeuring voor main of voor een apparaatstart.

## Status en rapport uploaden

```bash
tail -n 30 "$(ls -t /mnt/c/Users/g14/Downloads/ro-swift-queue-v3-*.log | head -1)"
```

Upload na `ORIGINAL_REPORT_READY` het bestand `ro-miyoo-crossbench-original-review-<datum>.md` hier in het gesprek. **Dit pakket kan geen bestand automatisch in onze chat plaatsen**; het genereert het wél automatisch en start alvast de volgende test. De Swift-log en resultaten blijven apart beschikbaar.

## Veiligheid

- Geen cancelfunctie, geen signalen naar bestaande processen, geen bestaande repo- of SDK-wijzigingen.
- Bij ontbrekende oorspronkelijke eindresultaten, veranderde broncommit, afwezige Podman/models of gevaarlijke restprocessen: rapporteer blokkade; start geen onbetrouwbare opvolgtest.
- De wachtrij wacht onbeperkt op de huidige testlock, maar draait zelf niet onafhankelijk van WSL/Windows; slaapstand of afsluiten kan dit proces onderbreken.
