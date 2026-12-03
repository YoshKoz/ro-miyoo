## Correctie v1.1 — Aider configuratie en fail-fast

De vorige v1 benchmark leverde 306 maal `aider: error` op omdat `--config /dev/null` geen geldige YAML mapping is. **Deze v1.1 gebruikt een apart `{}` YAML-bestand** (read-only in de container), en beëindigt een sessie onmiddellijk bij een gedeelde Aider-CLI/configuratiefout. Modelnamen en prompttypes zijn onveranderd.

**Eerst één kruispilot, geen twee uur:**

```bash
bash ~/ro-crossbench-app-v11/ro-miyoo-crossbench-v1.1/run.sh --pilot
```

De pilot voert slechts de eerste echte PKG-007-regressie uit, eenmaal per coder, met twee reviewers voor geverifieerde patches. Bij een model- of testfout wordt de volgende coder wel gestart. `PILOT_PIPELINE_OK` betekent dat minstens een kandidaat de onafhankelijke verifier én twee echte reviewerbeurten heeft bereikt, niet dat die patch noodzakelijk goedgekeurd is. De pilot vereist bovendien dat Aider met **alle drie** programmeermodellen normaal is afgerond. Anders eindigt de pilot met exitcode 18 en start geen lange test. Dit bewaart de oude bench-state.

**Alleen na een overtuigende pilot:**

```bash
bash ~/ro-crossbench-app-v11/ro-miyoo-crossbench-v1.1/run.sh
```

De volledige run gebruikt dezelfde veilige deadline van 120–240 minuten; model-/testfouten worden gelogd, maar een herhaalbare CLI-opstartfout wordt nu niet genegeerd. Er blijft een poginglimiet van 300. Een minimale duur is daarom een streefwaarde, geen garantie bij echte blokkades.

# RO-Miyoo — twee tot vier uur lokale multi-agentvergelijking (v1.1)

**Doel:** echte PKG-007-startupfouten in `tools/startup_gate.py` repareren op de G14, met **drie Aider-programmeurmodellen**, **twee onafhankelijke AI-reviews per kandidaat**, en een gescheiden, offline Podman-verifier. Geen GitHub-acties en geen fysieke Miyoo-start.

## Kruisbeoordeling

| Aider-programmeur | Reviewer A | Reviewer B |
|---|---|---|
| `qwen2.5-coder:14b` | Swift 1.5 27B IQ3_S | `gemma4:e4b` |
| Swift 1.5 27B IQ3_S | `qwen2.5-coder:14b` | `gemma4:e4b` |
| `deepseek-coder-v2:16b` | `qwen2.5-coder:14b` | Swift 1.5 27B IQ3_S |

**Beide reviewers zijn aparte, verse Ollama-chatbeurten zonder bewerkingstools.** Ze draaien dus níét in Aider. Alleen de programmeurs werken via Aider. De reviewmodellen ontvangen uitsluitend de taak, de vooraf geschreven regressietest en de code-diff; nooit private spelassets, credentials of de hele checkout. Gemma blijft in twee combinaties de referentie.

## Wat is de echte opdracht?

Zes vooraf gedefinieerde foutklassen in de *echte, gecommitte* RO-Miyoo-startup-parser:

1. Tegenstrijdige `probe current`-regels.
2. Tegenstrijdige SDL-versieregels.
3. Tegenstrijdige meldingen van eerste probe-frame.
4. Tegenstrijdige `probe ok`-meldingen.
5. Tegenstrijdige indexvermeldingen in de videodriverlijst.
6. Tegenstrijdige `first frame`-regels in de game-startlog.

Iedere kandidaat begint vanaf **dezelfde broncommit en dezelfde falende regressie**. De controller bewijst eerst RED tegen de ongewijzigde productcode. Daarna mag Aider **uitsluitend `tools/startup_gate.py`** wijzigen. De bestaande tests plus de nieuwe regressie draaien in een afzonderlijke rootless Podman-container zowel met `python3` als met `python3 -O`. Bij twee expliciete review-ACCEPT's heet het resultaat `PASS_REVIEWED`. Alle andere uitkomsten worden geregistreerd maar niet automatisch overgenomen.

**Echte broncode, niet dezelfde als echte Ragnarok-clientbestanden.** De broncode uit jouw repository is echt en de reparaties zijn inhoudelijk relevant. De regressies gebruiken gecontroleerde tekstfragmenten die door die echte parser worden verwerkt. Dit is geen fysieke Miyoo- of echte client-/kaartdataacceptatie. De actuele `docs/toolchain-startup-recovery.md` verbiedt momenteel gameplay, shops, mapuitbreidingen en device-tests zonder afzonderlijke toestemming. `data.grf`, `data/raw/`, assets, persoonlijke saves en device-SSH worden daarom niet aangeraakt of naar AI gestuurd.

## Vereisten op de G14

- Ubuntu in WSL2, met `podman`, `git`, `flock`, Python 3, `nvidia-smi`, en lokale Ollama op `127.0.0.1:11434`.
- Reeds gebouwde rootless images `ro-g14-aider:step1` en `ro-g14-verifier:step1`.
- Reeds bestaande checkout `~/projects/ro-miyoo-roadmap` (de scripts **lezen alleen gecommitte HEAD**, ook bij dirty worktree).
- Alle vier Ollama-tags exact lokaal geïnstalleerd: `qwen2.5-coder:14b`, `deepseek-coder-v2:16b`, `gemma4:e4b`, en standaard `hf.co/ukisai/Swift-1.5-Qwen3.8-27B-GSQ-RCO-GGUF:IQ3_S`.
- Voldoende lokale opslagruimte. Swift IQ3_S heeft ongeveer **11,77 GB modelgewichten**, bovenop context en runtimebuffer. Een 16GB GPU is **geen garantie** dat Swift zonder CPU-offload werkt.
- Netvoeding en een Windows-energiebeleid dat gedurende de test niet in slaapstand gaat; geen enkele controller kan door een volledige WSL-/Windows-uitval heen draaien.

### Installatie, preflight, start

Download `ro-miyoo-crossbench-v1.zip` naar Windows Downloads en plak in WSL:

```bash
mkdir -p ~/ro-crossbench-app && \
unzip -oq /mnt/c/Users/g14/Downloads/ro-miyoo-crossbench-v1.zip -d ~/ro-crossbench-app && \
bash ~/ro-crossbench-app/ro-miyoo-crossbench-v1/run.sh --preflight
```

Deze preflight start **geen AI-run**. Als een model ontbreekt meldt hij `BLOCKED_MODELS` en welke tag nog nodig is. Er wordt nooit automatisch gedownload of vervangen. Voor een door de gebruiker geautoriseerde nieuwe download kun je handmatig bijvoorbeeld `ollama pull deepseek-coder-v2:16b` en/of `ollama pull hf.co/ukisai/Swift-1.5-Qwen3.8-27B-GSQ-RCO-GGUF:IQ3_S` uitvoeren. Lees voor Swift de licentie en controleer de bron: <https://huggingface.co/ukisai/Swift-1.5-Qwen3.8-27B-GSQ-RCO-GGUF>. Toegang en ondersteuning kunnen verschillen. Als je Swift als eigen GGUF-tag registreerde, zet `RO_SWIFT_MODEL` op de **exacte tag uit `ollama list`**; hetzelfde kan voor Qwen/DeepSeek/Gemma met respectievelijk `RO_QWEN_MODEL`, `RO_DEEPSEEK_MODEL` en `RO_GEMMA_MODEL`.

**Wanneer alle vier de rollen aanwezig zijn:**

```bash
bash ~/ro-crossbench-app/ro-miyoo-crossbench-v1/run.sh
```

Standaard probeert hij **minimaal 120 minuten**, nooit langer dan **240 minuten**, met maximaal 180 seconden per Aider-beurt en een harde deadline per review en verifier. De controller behandelt gewone model- of testfouten als afzonderlijke kandidaatstatus; elke volgende, onafhankelijke kandidaat begint weer schoon. Als het werk sneller klaar is, draait hij een **gemarkeerde herhaalronde voor reproduceerbaarheid**, geen kunstmatige loop die beweert nieuwe features te bouwen. Bij 300 pogingen of bij ontbrekende bruikbare taken kan de run eerder eindigen met een eerlijke BLOCKED/STOP-status; een werkende host en toegang tot de modellen zijn voorwaarden voor de minimale duur.

### Hervatten na normale onderbreking

```bash
bash ~/ro-crossbench-app/ro-miyoo-crossbench-v1/run.sh \
  --resume "$(cat ~/ro-miyoo-crossbench/latest.txt)"
```

De controller gebruikt een SQLite-journal; een onderbroken kandidaat wordt **niet automatisch half afgewerkt**. Bestaande resultaten blijven onaangeroerd. `flock` voorkomt twee gelijktijdige benchmarkcontrollers. Een actieve, achtergebleven gateway of niet opgeruimde container veroorzaakt een veilige blokkade.

## Bewijs en uitkomst

- Eén **overzichtslog** in `C:\Users\G14-user1\Downloads\ro-miyoo-crossbench-*.log` (autostart in Notepad na afloop indien beschikbaar).
- Voor iedere poging: `attempts/<ronde>-<taak>-<model>/result.json`, eventuele `candidate.patch` en reviewerresultaten.
- `logs/` met model- en verifieruitvoer, afgekapt op **1 MiB per fase**.
- `model-provenance.json` met Ollama-modelhashes, kwantisatie en grootte, en de bewaarde broncommit.
- `RESULTS.md` met per model het aantal **echte geverifieerde kandidaten**, twee onafhankelijke reviews en totale tijd.
- Geen automatische commit, push, merge, PR of GitHub-actie.

Een `PASS_REVIEWED` betekent uitsluitend dat deze lokale patch de betrokken hostregressies en twee AI-reviews doorstond. Het bewijst **niet** dat het hele PKG-007-SDK-herstel klaar is, dat alle host-C99-tests slagen, of dat de Miyoo succesvol opstart. Menselijke review en de overige PKG-007-buildcriteria blijven vereist.

## Wat 'doorwerken bij iedere fout' wel en niet betekent

**Doorgaan:** modeltimeout, lege of vreemde diff, geweigerde review, falende regressie, begrensde uitvoer. Alles krijgt een eigen foutstatus; latere onafhankelijke taken blijven gepland.

**Veilig stoppen:** ontbrekende modellen/SDK-policy, corrupt journal, niet-afgedwongen cgroup-limiet, een Podman-container die niet opruimbaar is, onverwachte bestandssoorten, verlies van isolatie, of volledige uitval van WSL/Ollama/Windows. Dat zijn geen gewone programmeerfouten. Een garantie dat een laptop *nooit* vastloopt of slaapt is technisch niet mogelijk.

## Ingebouwde controles

```bash
python3 ~/ro-crossbench-app/ro-miyoo-crossbench-v1/runner.py --selftest
python3 ~/ro-crossbench-app/ro-miyoo-crossbench-v1/test_local.py
```

De syntaxis en lokale fout-/integriteitstests zijn bij het maken van dit pakket gecontroleerd. De echte Podman-, Ollama-, Aider- en twee-uursrun is **niet** hier uitgevoerd; die moet op jouw G14 blijken.
