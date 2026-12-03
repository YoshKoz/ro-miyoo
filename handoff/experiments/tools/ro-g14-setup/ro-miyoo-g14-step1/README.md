# G14 / RO-Miyoo — Stap 1: veilige basisproef (28 november 2026)

**Doel:** twee werkelijk gescheiden runtime-containers voor Aider en verificatie, plus lokale Ollama via een beperkte Unix-socketgateway. Alleen een smoke-test en de bestaande tests in een wegwerpkopie. **Dit is géén autonome ontwikkelsupervisor, geen PKG-007 fix, geen claim van bewezen G14-compatibiliteit.**

> Let op: `BUILD.md` op `main` beschrijft inmiddels een reeds geïnstalleerde WSL-SDK in `~/toolchains/ro-miyoo/20261120`. De actieve `docs/toolchain-startup-recovery.md` beperkt de werkfase. Bewijs de huidige stand en herinstalleer niets blind. Geen Miyoo/LAN/SSH/push/merge.

## Gebruik in WSL (niet in Windows PowerShell)

Pak deze ZIP uit naar een eigen directory, bijvoorbeeld `~/ro-g14-setup`, zonder bestanden van je bestaande project te overschrijven. De scripts gaan standaard uit van `~/projects/ro-miyoo-roadmap` als je repo en `~/toolchains/ro-miyoo/20261120` als SDK. Pas alleen indien nodig `RO_REPO` en `RO_SDK` aan.

### 1. Read-only preflight — 15–30 seconden

```bash
cd ~/ro-g14-setup
./preflight.sh
```

Deze stap inspecteert Git, Ollama, modelnamen, GPU, rootless Podman en bestaand SDK-envbestand. **Als Podman ontbreekt:** deze setup installeert niet zelfstandig packages. Podman rootless + `uidmap` moeten eerst bewust geïnstalleerd/gecontroleerd worden. Rootful Podman is expliciet NO-GO.

Als `qwen2.5-coder:14b` ontbreekt, kan de eigenaar bewust `ollama pull qwen2.5-coder:14b` uitvoeren (**ca. 9 GB download**, tijd afhankelijk van verbinding). De bestaande Ollama-server niet afbreken om omgevingsvariabelen te veranderen. Q8 KV-cache en Flash Attention zijn serverinstellingen; controleer de serviceconfiguratie voordat je iets herstart. Aider stuurt `num_ctx: 16384` per request mee.

### 2. Twee geïsoleerde images bouwen — circa 5–20 minuten bij eerste installatie

```bash
./build-images.sh
```

Tijdens deze build downloaden Podman-images hun pakketten (dit is *geen* onbemande runtime). Beide runtime-containers krijgen later `--network=none`. Aider is gepind op `aider-chat==0.86.2`; bewaar image-ID's uit de uitvoer. De base-images en apt-dependencies zijn voor de **pilot** nog niet op digest vastgezet: pin die vóór langdurig gebruik.

### 3. Gateway op de WSL-host (terminal A, blijft voor deze proef draaien)

```bash
./start-gateway.sh
```

De gateway heeft een socket onder `~/ro-g14-step1/run/ollama.sock` en gebruikt uitsluitend `127.0.0.1:11434` op de WSL-host. Whitelist: `GET /api/tags`, `POST /api/chat`, `POST /api/show`. `pull`, `create`, `delete` en andere endpoints: HTTP 403. De gateway logt geen prompts. Modelgegevens gaan niet over internet; de API communiceert met de lokale Ollama-server. Voor een op Windows draaiende Ollama moet `curl http://127.0.0.1:11434/api/tags` vanuit WSL eerst werken; anders STOP, niet automatisch host/LAN-interfaces openzetten.

### 4. Beide containers met netwerkbeperkingen testen — 30–90 seconden

Open WSL terminal B:

```bash
cd ~/ro-g14-setup
./smoke.sh
```

**Positief:** Unix-socket krijgt modelnamen. **Negatief:** `POST /api/pull` geeft 403; Aider-container ziet geen `/mnt/c` of SSH-home en kan niet naar extern IP; verifier-container heeft geen model-socket of host-home. Als een negatieve test faalt, **STOP**. 

Dit bewijst nog niet alle rechten op testbestanden: die mogen pas in een volgende *echte* patchfase via een strikter `allowed_paths`-mountbeleid worden afgeschermd.

### 5. Bestaande projectbaseline/SDK binnen de verifier — ca. 2–10 minuten

```bash
./verifier-baseline.sh
```

Dit maakt `~/ro-g14-step1/verify-baseline` als onafhankelijke **git-clone** (geen symlink naar originele `.git`), verwijdert daar de remote en voert `bash build.sh test` uit **in de verifier-container**. Als `~/toolchains/ro-miyoo/20261120/env.sh` bestaat, wordt de bestaande SDK read-only gemount en met `toolchain/setup_wsl.py verify` gecontroleerd. De SDK wordt niet aangepast. De verifier heeft geen netwerk/Windows-home/credentials. **Een falende SDK-mount of toolchain-afhankelijkheid is STOP/NOT_RUN, geen aanleiding om de SDK te overschrijven.**

### 6. Aider/Ollama end-to-end lezen zonder wijziging — ca. 2–8 minuten

```bash
./aider-smoke.sh
ollama ps
nvidia-smi --query-gpu=name,memory.used,memory.free,temperature.gpu --format=csv
```

Dit maakt `~/ro-g14-step1/aider-smoke` als losse clone, verwijdert de remote, start de Aider-container met het Unix-socketrelay en vraagt het model de huidige PKG-007-gate samen te vatten. **De opdracht schrijft niets aan broncode**; wijzigingen aan tracked files zijn direct een FAIL. Controleer `ollama ps` op volledige GPU-residentie en op 16K context. Als het model laadt met CPU-offload, of de relay niet werkt, **STOP**. De Aider-container krijgt uitsluitend de wegwerpclone RW, nooit de originele checkout.

### Windows slaapstand — alleen uitlezen in PowerShell

```powershell
powercfg /GETACTIVESCHEME
powercfg /QUERY SCHEME_CURRENT SUB_SLEEP STANDBYIDLE
```

Verander niets automatisch. Bij een latere begeleide duurtest: netstroom, thermiek en Windows-energiebesparing expliciet bewaken. `systemd --user` voorkomt geen Windows-slaapstand.

## Wat is het bewijs van Stap 1?

- `[ ]` Een volledig rootless Podman-run, `--network=none`, beide images gebouwd.
- `[ ]` Ollama is alleen via gefilterde Unix-socket bereikbaar vanuit de Aider-container; mutatie-endpoints geven 403.
- `[ ]` Verifier-container kan geen Ollama-socket, Windows-bestanden of SSH-sleutels zien.
- `[ ]` Onafhankelijke clone en bestaande tests slagen; SDK input-verify PASS óf expliciet NOT_RUN met foutoorzaak.
- `[ ]` Aider kan **zonder bronwijziging** de actuele gate lezen met `qwen2.5-coder:14b` en `ollama ps` toont echte GPU/contextgegevens.

**Daarna pas PKG-007:** concrete eerste actuele SDK-/startup-afwijking uit log reproduceren, allowed_paths beperken, patchen in worker, nieuw gecontroleerd patchresultaat in aparte verifier-clone, én pas dan lokale commit. Geen device-test zonder expliciete aanwijzing.

## Veiligheid en grenzen

- Scripts wijzigen het bestaande Git-project niet en maken geen GitHub-PR.
- Images mogen bij **build** internet gebruiken om dependencies te installeren. De runtime-container heeft geen internet.
- De gateway zelf draait op de host en heeft alleen een vaste lokale upstream; de socket heeft directory-/filemachtigingen 0700/0600. De gateway is minimaal en synthetisch getest, **nog niet** onafhankelijk beveiligingsgeaudit.
- De AI-wegwerpclone bevat alleen de **getrackte** Git-bestanden; controleer vooraf dat daar geen vertrouwelijke content in zit. De Git-historie kan oudere blobs bevatten — geen cloudmodel gebruiken.
- Bewaar output van preflight, smoke, verificatie en Aider-smoke voor diagnose. Laat langlopende gateway achterwege zodra de proef is afgelopen (`Ctrl+C` in terminal A).
- Verwijder niet zomaar bestaande dirs; scripts weigeren bestaande clone-paden om foutieve destructieve herstarts te voorkomen.

## Verificatie van deze bundel vóór overdracht

`bash -n` op alle shellscripts: PASS; `python -m py_compile` op Pythonbestanden: PASS; **5/5 synthetische Unix-gatewaytests: PASS**. Echte Podman-, Ollama-, SDK-, GPU- en Aider-end-to-endproeven moeten op jouw G14 worden uitgevoerd; hier was Podman niet beschikbaar.
