# RO-Miyoo OpenCode Chain v1.2 — gecontroleerde T01-pilot

Deze versie is een gerichte vervanger van v1.1. **Geen herinstallatie, geen modeldownload, geen GitHub-acties, geen git-commits.** De originele `~/ro-ai-work` is alleen bron voor een snapshot zonder `.git` en wordt niet gewijzigd. De oude `~/ro-opencode-chain-state` en archieven worden niet verplaatst of overschreven. De nieuwe state is `~/ro-opencode-chain-state-v12`.

## Waarom v1.2

1. `podman ps` in de startwrapper is begrensd tot 10 seconden; geen eindeloos wachten voor T01.
2. Controller gebruikt `fcntl.flock` zodat een oud lockbestand geen false positive geeft; één actieve controller blijft wel exclusief.
3. Standaard **exact één taak T01**, niet T01–T03 en nooit automatisch 20. Buitengrens 240 seconden, model maximaal 180 seconden; de container krijgt 8 GiB cgroup-geheugenlimiet.
4. OpenCode JSON-events en diagnoses worden bewaard in `~/ro-opencode-chain-state-v12/attempts/T01/agent.log` en `diagnosis.json` wanneer er geen edits zijn.
5. Alleen de exact toegestane toevoeging in `tools/test_mapcheck.py` kan worden geaccepteerd. Python-testcontroles vinden plaats in afzonderlijke offline Podman-verifiercontainers (normaal en `python3 -O`).
6. SIGTERM en Ctrl+C triggeren best-effort cleanup; een onresponsieve Podman-daemon kan in geen enkele scriptoplossing absoluut gegarandeerd worden opgeruimd.

## Uitvoeren

Download zip naar Windows Downloads en plak in Ubuntu WSL:

```bash
mkdir -p ~/ro-opencode-chain-v1.2 && \
unzip -oq /mnt/c/Users/g14/Downloads/ro-opencode-chain-v1.2.zip -d ~/ro-opencode-chain-v1.2 && \
bash ~/ro-opencode-chain-v1.2/ro-opencode-chain-v1.2/one-task.sh
```

Geen `setup.sh` nodig indien Podman images `localhost/ro-g14-opencode:chain1` en `localhost/ro-g14-verifier:step1` nog bestaan.

De controller schrijft **één Windows-log** (`ro-opencode-chain-YYYYMMDD-HHMMSS.log`), plus de per-taakdiagnose en het lokale launch-log onder `~/ro-opencode-chain-state-v12`.

## Resultaat en hervatten

`bash ~/ro-opencode-chain-v1.2/ro-opencode-chain-v1.2/status.sh`

Als T01 `PASS` is, behoud je het checkpoint. `FAIL` of `NO_EDIT` betekent dat er nog geen goede bijdrage is geproduceerd. Herstart niet blind. Vraag eerst om analyse van `agent.log` en `diagnosis.json`; OpenCode-exitcode 0 is geen bewijs van een edit. Bij onderbreking wordt `RUNNING` bij een later expliciet resume `INTERRUPTED` en het kandidaatwerk blijft bewaard. Een geslaagde taak wordt niet stilletjes opnieuw uitgevoerd.

Een eventuele vieruursrun (`--full`) moet pas na een geslaagde T01 en een tweede korte pilot handmatig geactiveerd worden. Het pakket voert geen automatische GitHub-wijzigingen uit.

## Grenzen

Deze versie is lokaal statisch getest: Python-syntax en de ingebouwde validatorzelftest. **Niet op de G14 uitgevoerd**. Bestaande ASan-instabiliteit in `build.sh test` is niet opgelost en wordt niet genegeerd; deze T01-pilot test uitsluitend Python.
