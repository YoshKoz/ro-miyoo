# G14 autonome bouwrun #213 — region gate foutafhandeling

**Issue:** https://github.com/YoshKoz/ro-miyoo/issues/213  
**Parent:** #161 — veilige, volledig gekoppelde Ragnarok-wereld op Miyoo Mini Plus.  
**Workflow:** lokale Swift (coder) → offline Podman (onafhankelijke regressies, hele host-suite en read-only privé-kaartdata) → lokale Inkling (reviewer) → gewone non-force push naar `main`. **Geen nieuwe PR; geen automatische Codex-aanroep.**

## Wat de AI moet bouwen

De bestaande `tools/region_gate.py` geeft bij onleesbare geconverteerde `.rmap`/`.rinfo` of bij beschadigde/onleesbare **bestaande** `catalog/world.json` soms een ongecontroleerde exception. Daardoor ontbreekt het gestructureerde foutverslag. Swift wijzigt alleen `tools/region_gate.py` zodat:

- I/O-fouten van de kaarten worden opgenomen als `files=FAIL`.
- Ongeldige JSON/I/O-fouten van de catalogus als `catalog=FAIL` zichtbaar worden in het gewone JSON-rapport en een exitcode 1 opleveren.
- Ontbrekende catalogus de bestaande status `NOT RUN` (77) houdt.
- Goede kaartbestanden en bestaande warp-, return- en regio-controles exact gelijk blijven.

De onafhankelijke 11 tests (synthetische data) en de éne regel testregistratie in `build.sh` zijn **vertrouwd en niet door Swift bewerkbaar**. De runner controleert SHA-256 voordat hij commit.

## Start op je bestaande G14 (Windows + WSL)

1. Download `miyoo-w3-213-agent-v1.zip` en plaats het in `C:\Users\G14-user1\Downloads`.
2. In WSL:

```bash
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-w3-213-agent-v1.zip -d "$HOME"
bash "$HOME/miyoo-w3-213-agent-v1/run.sh"
```

De launcher geeft `W3_213_LOG=...` en een PID. Monitor met `tail -f <logbestand>`. De voortgang is alleen op de G14; ChatGPT heeft geen toegang tot die lokale processen.

Optioneel kan eerst `bash "$HOME/miyoo-w3-213-agent-v1/run.sh" --dry-run` worden uitgevoerd. Dit controleert de veilige lokale RED-baseline met Podman en raakt geen GitHub-code aan.

## Veiligheid en grenzen

- De werkmap `~/projects/ro-miyoo-w3-208` wordt alleen gebruikt om `origin/main` op te halen en een **nieuwe detached test-worktree** te maken; lokale branches blijven ongewijzigd.
- Een lockfile voorkomt gelijktijdige #213-runs. De lokaal draaiende llama.cpp-server gebruikt poort 8091 en beëindigt nooit een onbekend extern proces.
- Rootless Podman heeft **geen netwerk**, draait non-root, krijgt broncode en optionele lokale RO-kaarten via alleen-lezen mounts en schrijft testresultaten uitsluitend in tijdelijke opslag.
- De coder (Aider/Swift) draait in WSL met de bestaande gebruikersrechten, niet in een harde OS-sandbox. Daarom zijn er strikte bestand- en patchcontroles en blijven modelprompts volledig synthetisch.
- De privé-kaarten `prontera`, `prt_fild08`, `prt_in` worden alleen-lezen geparsed; geen private bytes, GRF-gegevens, sprites, saves of credentials komen in de commit of externe AI-aanvragen terecht.
- Code wordt alleen gecommit na een bevestigde **RED → GREEN** overgang, volledige `CC=gcc` hosttests (`-Werror`), lokale RO-parsertests en de Inkling-review `APPROVE` zonder blockers.
- Voor `main` controleert de runner de remote SHA opnieuw, pusht met een normale `git push origin HEAD:refs/heads/main`, **nooit force**. Bij gewijzigde upstream-commit of branch protection stopt hij zonder push.
- Premium Codex is uitsluitend een handmatige escalatie bij herhaald falen. Fysieke Miyoo Mini Plus-test: **NOT RUN**.

## Status controleren

`FINAL_STATUS=PUSHED_MAIN` plus `MAIN_COMMIT=<sha>` betekent dat de runner de commit op `main` heeft teruggezien. Verifieer die vervolgens ook op GitHub. `BLOCKED=...` of `BLOCKED_ESCALATION` betekent dat er **niet** automatisch een goedgekeurde push heeft plaatsgevonden.

## Wat al gecontroleerd is bij uitgifte

- Python-syntaxis van runner, helper en tests: PASS.
- Shell-syntaxis launcher en servers: PASS.
- Bestaande G14-v2 (#212) keten heeft aantoonbaar gewerkt tot en met een directe GitHub-main-push, maar is **niet** de uitvoering van deze nieuwe taak.
- De nieuwe 11 tests en #213-script zijn op de werkelijke G14-repository, GPU, Podman, echte RO-bestanden en GitHub: **NOT RUN**. De eerste RED-baseline is een verplichte voorwaarde voordat Swift aanpassingen maakt. Vertrouw niet op voorbeelden als daadwerkelijke hardware-verificatie.
