# RO-Miyoo G14 — Stap 1 v2.1, uitvoerbare pilot

**Status:** gegenereerde en statisch geteste scripts; **geen Podman- of Ollama-proef op jouw G14 door de maker uitgevoerd**. Bedoeld als begeleide proef, **niet** als nachtelijk productieframework.

## Waar draait dit?

- **Windows 11:** VS Code/WSL-integratie, GPU-driver, logbestanden onder `C:\Users\G14-user1\Downloads`.
- **WSL2 Ubuntu:** Ollama met NVIDIA RTX 5080, rootless Podman, de lokale gateway en de orkestratie van deze proef.
- **Container Aider:** `ro-g14-aider:step1`, `--network=none`, toegang tot de lokale Ollama via alleen een gefilterde Unix-socket, **geen `.git` directory**.
- **Container Verifier:** `ro-g14-verifier:step1`, `--network=none`, geen model-API, broncheckout en SDK read-only waar mogelijk; mag alleen in een wegwerpkopie bouwen en testen.
- **Bestaande repository/SDK:** `/home/g14/projects/ro-miyoo-roadmap` en `/home/g14/toolchains/ro-miyoo/20261120`. Geen writes door de containers naar beide oorspronkelijke paden.

## Eén commando vanuit WSL

1. Download `ro-g14-step1-v2.zip` naar `C:\Users\G14-user1\Downloads`.
2. Plak dit volledige commando in Ubuntu WSL:

```bash
mkdir -p ~/ro-g14-setup && \
unzip -oq /mnt/c/Users/g14/Downloads/ro-g14-step1-v2.zip -d ~/ro-g14-setup && \
bash ~/ro-g14-setup/ro-g14-step1-v2/run-all.sh
```

De bestaande versie-1-pilot wordt niet gewijzigd. Deze versie stopt bij de eerste mislukte veiligheids-, container- of SDK-check. Je nieuwe `.log` verschijnt in Windows Downloads en wordt via Verkenner/Kladblok geopend. Sleep dit bestand terug naar ChatGPT.

## Wat de runner uitvoert

1. Verifieert oude supervisorprocessen gestopt, Git repo aanwezig, gate document aanwezig en SDK `env.sh` gevonden.
2. Verifieert rootless Podman, `pasta`, cgroup v2 en later **daadwerkelijke** `memory.max` *in* beide containers.
3. Draait vijf gateway-unit-tests; bouwt de Aider- en verifier-images alleen als die nog niet bestaan.
4. Start de gefilterde Ollama Unix-socket gateway; weigert onder andere modeldownloads via die socket.
5. Test `--network=none`, geen hostpad, geen route/internet, geheugenlimieten, gateway aan Aiderzijde, geen gateway aan verifierzijde.
6. Draait `bash build.sh test` plus SDK-inputvalidatie in de verifier-container. Debian versus Ubuntu/SDK-layout of ontbrekende SDK-links kan deze stap blokkeren — **nooit** met een host-test omzeilen.
7. Downloadt Qwen2.5-Coder 14B via de **host** als deze ontbreekt (ongeveer 9 GB; overslaan mogelijk door `RO_SKIP_MODEL_DOWNLOAD=1`).
8. Vraagt Aider om de toegestane PKG-007-scope samen te vatten; `snapshot.py` verifieert dat geen enkel bestand, permissie, symlink of speciaal bestand is gewijzigd.
9. Logt GPU/Ollama-diagnose en laat Windows het log openen.

## Cruciale beveiligingsverbeteringen t.o.v. de eerste pilot

- Geen geneste single-quotes in bash; `podman run -i ... --entrypoint /bin/bash ... -s <<'INSIDE'`.
- **Geen `.git`-map in de AI-werkdirectory**; `aider --no-git` en geen host-Git-opdracht op een door AI bewerkte map.
- `snapshot.py` berekent buiten de container de bestandsinventaris met hashes, typen en permissies; symlinks/speciale bestanden worden geweigerd. Geen shell-`diff` op onbetrouwbare output.
- Geheugenlimieten 4 GB (smoke Aider), 6 GB (Aider met model), 8 GB (verifier) en cgroup `memory.max` worden in de container gecontroleerd.
- SDK ontbreekt = `NOT_RUN/BLOCKED`, nooit een groene algemene PASS.
- `--network=none`, `--read-only`, `no-new-privileges`, gebruikersnamespace, geen `~/.ssh`, geen Windows mount, geen credentials of device-acties.

## Wat dit **niet** bewijst

- Geen echte PKG-007-bugfix, geen package-build en geen apparaatstarttest.
- `--network=none` beperkt uitgaande netwerken, maar een Unix-socket naar Ollama blijft een bewust beperkte hostverbinding; de gateway is geen volledig geaudit securityproduct.
- `bash build.sh test` in een container is testbewijs, geen bewijs van een veilige of correcte patch.
- `ollama ps` ná Aider kan context/VRAM missen omdat het model al is uitgeladen. Voor de volgende test moet GPU-residentie tijdens actieve inference worden gemeten.
- De AI krijgt voor deze rookproef geen werkende Git-repo-map en geen repository-map. Voor echte multi-file C99-fixes komt een aparte, strikt geverifieerde patch-overdracht en contextselectie.

## Toekomstige stap (nog niet automatisch ingeschakeld)

**PKG-007**: eerst met de eigenaar bevestigen dat de actuele SDK-/startup-gate hostactiviteiten toelaat. Vervolgens concrete reproduceerbare fout uit huidige logs, work copy zonder Git-metadata, testcontainers, alleen gewone bestanden met toegestane paden veilig overdragen naar een nieuwe verifier-clone, red-to-green, lokale branch + handmatige review. Tot die tijd geen commits en geen GitHub-push.

## Actieve projectregels

`docs/toolchain-startup-recovery.md` is leidend: geen device/SSH zonder eigenaarstoestemming en geen gameplay/asset-roadmapwerk naast startup recovery. `AGENTS.md` en `BUILD.md` vereisen host/device-onderscheid, privacyschone artefacten en geen client-assets in Git/cloud.
