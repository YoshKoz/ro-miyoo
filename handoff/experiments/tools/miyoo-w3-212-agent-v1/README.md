# G14 autonome bouwrun #212 — directe push naar `main`

Deze pakketversie behandelt uitsluitend issue **YoshKoz/ro-miyoo#212**.

## Wat de agents bouwen

`mapcheck.py` controleert nu alleen aanwezige `.rinfo`-bestanden. Een bestaande `.rmap` zonder `.rinfo`, een ontbrekende `conv/maps`-map of een lege map kunnen onterecht een exitcode 0 opleveren. Swift corrigeert precies die invoerinventarisatie, zonder de bestaande geldige RINF-parser te wijzigen. Het bestaande gedrag voor `rinfo`-only testfixtures blijft intact. De nieuwe onafhankelijke regressies worden niet door Swift bewerkt.

**Taakclaim:** https://github.com/YoshKoz/ro-miyoo/issues/212. Andere agents pakken dit deel van `tools/mapcheck.py` niet op. Geen nieuwe PR.

## Installatie en start

1. Download `miyoo-w3-212-agent-v1.zip` en plaats het in `C:\Users\G14-user1\Downloads`.
2. In de **bestaande WSL-omgeving op de G14**:

```bash
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-w3-212-agent-v1.zip -d "$HOME"
bash "$HOME/miyoo-w3-212-agent-v1/run.sh"
```

De launcher geeft `W3_212_STARTED`, `W3_212_LOG` en een `tail -f` monitorcommando. De uitvoering loopt op de G14 zelf, niet bij ChatGPT.

Veilige preflight zonder GPU/push: `bash "$HOME/miyoo-w3-212-agent-v1/run.sh" --dry-run`.

## Volledige geautomatiseerde keten

1. Controleert de herkomst van `origin` en dat de huidige werkmap schoon is; haalt `origin/main` op en legt de exacte SHA vast.
2. Maakt een **nieuwe tijdelijke detached worktree** vanaf `origin/main`. Oorspronkelijke werkmap blijft ongemoeid. In die tijdelijke kopie worden de vertrouwde 10 testgevallen (`tools/test_mapcheck_inventory.py`) en één regel in `build.sh` geplaatst. Die worden cryptografisch op wijzigingen door de AI gecontroleerd.
3. Rootless Podman (offline, read-only host-mount, non-root, geen netwerk) draait de opzettelijk falende RED-regressietest. Verwachte baseline: **10 tests met failures, exit 1**. Een onverwacht al groene baseline stopt de run.
4. Swift-1.5-Qwen3.8 27B via lokale llama.cpp MTP server wordt gestart; Aider mag uitsluitend `tools/mapcheck.py` wijzigen. Maximaal drie zinvolle herstelpogingen. Onbetrouwbare output/tokenlimiet stopt.
5. Podman voert de nieuwe 10 tests, de vorige 10 RINF parser-tests van #208, en de volledige `CC=gcc -Werror bash build.sh test`-suite uit. Ook drie echte RO-kaartparen worden gelezen (private data blijven lokaal en alleen-lezen).
6. Swift stopt; Inkling beoordeelt de echte productie-diff onafhankelijk. Alleen **APPROVE** zonder blokkerende bevindingen gaat door.
7. Code + tests + hook worden in de tijdelijke worktree **als één commit** vastgelegd. De runner controleert de remote `main` SHA opnieuw, pusht met een normale **non-force `git push origin HEAD:refs/heads/main`**, controleert daarna de daadwerkelijk gepushte commit. Bij tussentijdse upstream-wijzigingen of branch protection **STOP**, geen rebase/force/PR.

**Geen nieuwe PR, geen force push, geen wijzigingen aan `engine/*` en geen automatische Codex-aanroep.** Fysieke Miyoo-test blijft **NOT RUN**. Bounded failure/diagnostics worden lokaal bewaard voor eventuele latere Codex-escalatie.

## Vertrouwensgrenzen

Aider is een lokaal WSL-proces en **geen harde OS-sandbox**; de onafhankelijke tests zijn wel geïsoleerd in rootless Podman. Gebruik alleen op de vertrouwde G14 en laat de SSH/GitHub credentials door de eigen lokale `gh`-CLI beheren. Geen private GRF-, sprite-, map- of save-inhoud in Git-commits. Voor de commit wordt alleen GitHub's noreply-identiteit tijdelijk gebruikt, zonder globale Git-configuratie te wijzigen.

## Stand van verificatie bij uitgifte

- Pakket-Python: **syntax PASS**.
- Launcher/model-startscripts: **bash -n PASS**.
- Vertrouwde 10 regressies tegen een lokaal gereconstrueerde #208-parser: **RED** (7 failures); tegen een gecontroleerde *voorbeeldreparatie*: **GREEN** (10/10). De voorbeeldreparatie zit **niet** als productiepatch in dit pakket; Swift moet zelf de werkelijke code aanpassen.
- Directe non-force main-push-stappen in een tijdelijke **lokale bare Git-repository** gesimuleerd: **PASS**; echte remote push op GitHub nog **NOT RUN**.
- Echte GPU/Swift, rootless Podman, echte private RO-kaarten, Inkling, volledige host-suite en GitHub-main-push op de G14 voor #212: **NOT RUN**, totdat de gebruiker de launcher uitvoert.

## Diagnostiek

- `FINAL_STATUS=PUSHED_MAIN` + `MAIN_COMMIT=<sha>`: pas dan is `main` werkelijk bijgewerkt.
- `BLOCKED=...`: stoppen en oorzaak uit log bekijken; geen automatische premium escalatie.
- `FINAL_STATUS=BLOCKED_ESCALATION`: bewijs en `CODEX_HANDOFF.md` na drie betekenisvolle pogingen; geen Codex-aanroep uitgevoerd.
- `UPSTREAM_MOVED=<sha>`: een andere agent pushte tussentijds. De geverifieerde commit blijft in de private detached worktree, maar is **niet** naar `main` gepusht; eerst opnieuw controleren, niet force-pushen.
