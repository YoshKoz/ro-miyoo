# RO-Miyoo OpenCode Chain v1 — G14, WSL2

**Status: pilotpakket (statisch getest; niet uitgevoerd op de G14).** Standaard drie microtaken; maximaal 20 taken en vier uur actieve uitvoertijd. Er is **geen** automatische GitHub-actie, geen commit en geen wijziging aan `~/ro-ai-work`.

## Omgeving

- **Host:** G14 / WSL2 Ubuntu, Python 3, Ollama lokaal op `127.0.0.1:11434`, rootless Podman.
- **AI-worker:** Podman-image `localhost/ro-g14-opencode:chain1` (apart te bouwen met npm), `--network=none`, read-only rootfs, 8 GiB cgroup-geheugenlimiet. Alleen een kopie van geselecteerde projectbestanden, een taakconfig en een Unix-socket zijn gemount. Geen Git-metadata of GitHub-credentials. OpenCode krijgt expliciet geen shell-, netwerk- of subagentrechten.
- **Gateway:** Hostproces via Unix-domain socket dat alleen `/v1/chat/completions` voor `qwen2.5-coder:14b` en `/v1/models` doorlaat. De AI-container spreekt `localhost` via `socat` naar die socket, niet met internet.
- **Verifier:** Apart rootless Podman-image `localhost/ro-g14-verifier:step1`, offline, 4 GiB limiet, geen LLM-socket. Verifiëren van elke nieuwe test met `python3` en `python3 -O` in een aparte kopie. Verifier mag in zijn tijdelijke kopie schrijven, niet in de checkpoints.
- **Controller:** host-side Python standaardbibliotheek. Voert zelf geen projectcode uit. Checkpoints, logs en kandidaten uitsluitend onder `~/ro-opencode-chain-state`.

**Aandachtspunt model:** De actuele OpenCode/Ollama-documentatie adviseert een contextvenster van minstens 64k tokens. De compacte configuratie gebruikt 32k als geheugencompromis op 16 GiB GPU-VRAM; sommige OpenCode-versies/modellen zullen daarmee falen. De controller rapporteert dat als een mislukte taak en claimt geen succes. Je hebt een Ollama-model met tool-calling nodig. Er wordt nooit automatisch een nieuw model gedownload of naar een cloudmodel overgeschakeld.

## Vereisten vóór de eerste run

1. `~/ro-ai-work` bevat de huidige lokale RO-Miyoo-code, inclusief `tools/test_mapcheck.py` en `tools/test_region_gate.py`.
2. Podman rootless werkt en het eerder gebouwde image `localhost/ro-g14-verifier:step1` is aanwezig.
3. Ollama draait en `qwen2.5-coder:14b` is al lokaal geïnstalleerd.
4. Het image `localhost/ro-g14-opencode:chain1` wordt tijdens setup eenmalig gebouwd. **Alleen het bouwen van dit image gebruikt internet om OpenCode en dependencies te downloaden.** De AI-runs zijn offline behalve de local-only gateway.
5. De taaklijst `tasks.json` bevat *voorstellen voor Python-testuitbreiding*, geen toestemming om andere roadmap- of gameplaycode te wijzigen. Het pakket stuurt niets naar GitHub. Laat de eigenaar expliciet beoordelen of eventuele tests naar een PR mogen.

## Start — 3 taken

Sla `ro-opencode-chain-v1.zip` op onder Windows Downloads en voer in WSL uit:

```bash
mkdir -p ~/ro-opencode-chain-v1
unzip -oq /mnt/c/Users/g14/Downloads/ro-opencode-chain-v1.zip -d ~/ro-opencode-chain-v1
bash ~/ro-opencode-chain-v1/ro-opencode-chain-v1/install-and-pilot.sh
```

De wrapper opent na afloop het Windows-logboek, als Windows-integratie beschikbaar is.

## Resultaat en hervatten

- Eén **overzichtslog** in `C:\Users\G14-user1\Downloads\ro-opencode-chain-YYYYMMDD-HHMMSS.log`, plus gedetailleerde lokale per-task logs in `~/ro-opencode-chain-state/attempts/Txx/`.
- Status: `python3 ~/ro-opencode-chain-v1/ro-opencode-chain-v1/chain.py --status`.
- Na onderbreking (en alleen als er geen controller actief is): `bash ~/ro-opencode-chain-v1/ro-opencode-chain-v1/pilot.sh --resume`.
- Na review de overige taken afwerken: `bash ~/ro-opencode-chain-v1/ro-opencode-chain-v1/pilot.sh --resume --full`.
- Een onderbroken taak wordt **niet automatisch opnieuw uitgevoerd**; hij wordt als `INTERRUPTED` geregistreerd en de kandidaat blijft in quarantaine. Andere taken mogen doorgaan. Infra- en cgroup-fouten zetten `halted=true` en vereisen eerst handmatig onderzoek.
- De controller weigert automatisch een bestaande state te overschrijven. Bewaar die state altijd vóór een nieuwe proef; voor een nieuwe verse reeks verplaats je handmatig de hele map `~/ro-opencode-chain-state` naar een archieflocatie.

## Acceptatie per taak

De controller eist: exact één gewijzigd bestand; exact één nieuwe benoemde unittest; onveranderde AST van bestaande testmethoden; minstens één assert; verificatie door een onafhankelijke container met gewone Python en `-O`; geen onverwachte symlinks, speciale bestanden, of andere bestanden. Alleen dan ontstaat een nieuw checkpoint. Een `FAIL` wordt geïsoleerd en de keten gaat naar de volgende taak. Geen greenwashing van sanitizer-, infrastructuur- of isolatiefouten.

## Veiligheids- en functionele grenzen

- `--network=none`, beperkte mount en OpenCode-permissies zijn meerdere verdedigingslagen, **geen formeel bewezen volledige sandbox**. De controller op WSL draait met hostrechten, maar de modelruntime niet. Draai zonder gevoelige SSH-/GitHub-tokens in de snapshot.
- De snapshots sluiten `.git`, `.opencode`, secrets, `assets`, `build` en grote bestanden uit. Door uitgesloten assets kan een test die die nodig heeft falen; dat is geen reden om die assets automatisch beschikbaar te stellen.
- Testuitvoer is begrensd, taken maximaal 180 seconden. Er is geen achtergrondservice: bij `Ctrl+C` of stroomuitval moet `--resume` worden gestart.
- OpenCode kan bij de 32k-contextlimiet of ontbreken van tool-calling weigeren te editen. Dit is een nuttige compatibiliteitsbevinding. De controller schakelt niet stiekem naar Aider of de cloud over.
- Dit is **test-only**. Voor echte PKG-007-featurefixes is een aparte taakmanifest- en patchvalidator nodig; het pakket doet dat niet.
