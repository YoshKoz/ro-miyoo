# W3 #208 — lokale ontwikkelagent (Swift → Podman → Inkling)

Deze pakketversie behandelt uitsluitend `YoshKoz/ro-miyoo` issue #208.

## Klaar op GitHub

- Basis: `main` op `4c8f1e79bb2c323a3aa95df5c1c813944466c8af`.
- Branche: `fix/w3-mapcheck-rinf-reachability-g14`.
- De branch bevat **al** `tools/test_mapcheck_reachability.py` (10 onafhankelijke, synthetische, formatgetrouwe testgevallen) en een testhook in `build.sh`. Het is een bedoelde **RED** branch; **NIET** mergen zonder werkende fix.
- Swift mag uitsluitend `tools/mapcheck.py` aanpassen. `tools/world_graph.py` is in #204 al gemerged; geen tweede bereikbaarheidsgraaf toevoegen.

## Start op je G14 in WSL

Vereisten: oude standalone CUDA `llama-server` op `~/tools/llama-b12845/llama-b12845/llama-server`, Swift GSQ-RCO IQ3_S-mtp GGUF op `~/models/swift-mtp/Swift-1.5-Qwen3.8-27B-GSQ-RCO-IQ3_S-mtp.gguf`, Inkling via `ollama show`, Aider, Podman rootless image `ro-g14-verifier:step1`. Poort 8091 moet vrij zijn.

```bash
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-w3-208-agent-v1.zip -d "$HOME"
bash ~/miyoo-w3-208-agent-v1/run.sh
```

De launcher geeft `W3_208_LOG=...`. Volg met `tail -f <exact-logpad>`. Dit is een lokaal, autonoom proces op de **G14 zelf**, niet op ChatGPT.

Veilige GPU-loze preflight (optioneel):

```bash
bash ~/miyoo-w3-208-agent-v1/run.sh --dry-run
```

## Exact verloop

1. Verifieer dat de **lokale werkmap** `~/projects/ro-miyoo-w3-208` schoon is en op de aparte branch staat. Fetch uitsluitend de nieuwste GitHub-status en fast-forward **die branch** naar de reeds gereserveerde testcommit. Geen reset, geen force push, geen wijziging aan `main`.
2. Maak een tijdelijke, private *detached worktree* in `~/miyoo-realdata-agent-runs/w3-208-*`. De originele werkmap blijft schoon.
3. Rootless Podman (offline, read-only host-mount, non-root, zonder netwerk) draait de **RED** test. Stop als de fout niet wordt gereproduceerd.
4. Start alleen Swift, 16K context, MTP draft 3, Q8 KV, `reasoning off` voor korte patches. Canary moet echt zichtbare output geven. Aider krijgt exact **één** bestand en maximaal 3 betekenisvolle pogingen; een tokenfout, geen codewijziging, onverwachte scopewijziging of serverfout stopt meteen.
5. Podman draait eerst de gereserveerde 10 regressietests, dan `bash build.sh test` onder GCC met `-Werror` + ASan/UBSan op de voor de Podman-image geschikte non-PIE-instellingen, daarna read-only audit van de privé geconverteerde RO-kaarten via `tools/mapcheck.py --conv /real/conv --json /tmp/real-mapcheck.json`. Vereist `prontera`, `prt_fild08`, `prt_in` als RMAP + RINFO.
6. Stop Swift. Start Inkling op dezelfde poort, lees de daadwerkelijke productiepatch en de testresultaten. Alleen gestructureerd `APPROVE` zonder blocking findings mag slagen. Bij `REQUEST_CHANGES` stopt Inkling en krijgt Swift in een volgende poging de terugkoppeling. Een onbetrouwbare review stopt.
7. Geen automatische commits, pushes, PR's, merges, device-/LAN-acties of Codex-tokenverbruik. Bij 3 betekenisvolle mislukte rondes verschijnt `CODEX_HANDOFF.md` met blocker en logverwijzingen. Codex kan daarna als premium escalatie worden ingezet. Er wordt nooit een onveilig PASS geforceerd.

## Resultaat

Zoek in het launcherlog naar `SESSION=/home/.../w3-208-*` en `FINAL_STATUS=...`.

- `APPROVED`: kandidaatpatch `candidate.patch`, status `state.json` en `PR_DRAFT.md`. **Nog niet gemerged of op Miyoo getest.**
- `BLOCKED_ESCALATION`: bewijs en `CODEX_HANDOFF.md` na 3 zinvolle rondes; geen automatische premium call.
- `BLOCKED`, `SWIFT_TOKEN_LIMIT`, `SCOPE_OR_NO_EDIT` of `REVIEWER_UNRELIABLE`: log inspecteren; niet blind opnieuw starten.

## Geteste onderdelen van dit pakket

De 10 synthetische RINF-regressies zijn in deze werkruimte getest tegen een representatieve kopie van de bestaande parser: **RED** (6 foutgevallen) en tegen een gecontroleerde *golden fix*: **GREEN** (10/10). De runner is syntax-gecontroleerd en de commandosamenstelling heeft een Python-smoketest doorstaan. **Niet hier uitvoerbaar:** een echte RTX 5080/Swift/Inkling-run, rootless Podman G14, fysiek Miyoo, jouw private clientgegevens. Dat bewijs volgt pas na lokale uitvoering.

## Beveiligingsgrenzen

Podman-testen hebben netwerkisolatie en read-only inputmounts. **Aider zelf is een normaal lokaal WSL-proces, geen harde OS-sandbox.** Gebruik dit uitsluitend op je vertrouwde G14 en laat de runner niet zonder controle externe programma's uitvoeren. Er worden geen klantdata/assets aan GitHub, modelhosts of ChatGPT gestuurd.
