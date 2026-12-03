# RO-Miyoo D05 — Swift → Gemma → Ornith 9B → echte Codex

Dit pakket bevat **één launcher** `run.sh` met **twee afzonderlijke, opeenvolgende tests**. De tests voeren echte modeloproepen uit op jouw G14; er zitten geen gesimuleerde Codex-antwoorden in.

## Starten in WSL

```bash
mkdir -p ~/ro-chain-d05-dualtest
unzip -oq /mnt/c/Users/g14/Downloads/ro-chain-d05-dualtest.zip -d ~/ro-chain-d05-dualtest
bash ~/ro-chain-d05-dualtest/ro-chain-d05-dualtest/run.sh
```

Invoer: originele broncheckout `~/projects/ro-miyoo-roadmap` op commit `5ef21efac7679952c05834e5ed1ca60d00135220`, rootless Podman met de eerder gebouwde `ro-g14-aider:step1` en `ro-g14-verifier:step1`, werkende lokale Ollama met Swift 27B, Gemma e4b, Ornith 9B Q8_0, en een **ingelogde `codex` CLI in WSL PATH**. *Alle vier zijn vereist; geen automatische downloads.*

### TEST1-D05.json — normale keten

Test exact D05: het log meldt exitcode 1, proces meldt exitcode 0. De echte originele test is aangevuld met de bestaande D05 regressie, die eerst aantoonbaar RED moet zijn. Swift schrijft eerst een patch; vervolgens Gemma (maximaal 3 review/Swift-herstelrondes), dan Ornith 9B (maximaal 3 review/Swift-herstelrondes). Elke Swift-edit wordt vanaf dezelfde originele baseline met reviewerfeedback toegepast, en extern in netwerkloze rootless Podman getest. Een groene verifier stopt onmiddellijk de normale keten. **Alleen als alle zeven lokale pogingen mislukken**, wordt echte betaalde Codex aangeroepen. Er is geen Codex-call als Swift eerder slaagt. Fouten met de container of Aider worden niet ten onrechte geteld als zeven modelmislukkingen.

### TEST2-ESCALATION.json — gecontroleerde Codex-escalatie

Zelfde D05-baseline, **een afzonderlijke uitvoering**, maar met een doelbewust verkorte lokale keten: Swift initieel → diagnose Gemma → Swift → diagnose Ornith → Swift → **echte Codex**. We forceren de Codex-routering *ook als een lokale patch al slaagde*, uitsluitend om de escalatie-route te bewijzen. Dit is **geen** bewijs dat in deze test alle zeven lokale pogingen faalden. Als Swift te vroeg een groene patch maakt, registreert de test dat de volledige samenwerking niet beproefd kon worden. Codex wordt gevraagd een **eigen patch vanaf de originele D05-baseline** te maken; alleen de onafhankelijke verifier bepaalt succes.

Na een groen Codex-resultaat checkt de controller of D06 nog aantoonbaar RED is en schrijft hij `READY_FOR_AUTHORIZATION`. Er worden **geen D06-codewijzigingen** gestart; dit bewijst alleen dat automatische planning wordt hervat na de bewezen Codex-fix. Daarvoor is nieuwe toestemming nodig.

### Veiligheid en grenzen

- Originele repo / GitHub blijven ongemoeid; geen pushes, PR's, merges of fysieke device-tests.
- Lokale codegeneratie via Aider in netwerkloze, rootless Podman-containers met beperkte mounts; Codex alleen in een aparte beperkte sandbox-workspace, zonder .git, met `workspace-write` en geblokkeerde netwerktoegang voor zijn shelltools. De Codex CLI zelf gebruikt wél netwerk voor inferentie.
- Python-verifier draait in een **aparte** read-only, netwerkloze Podman-container. Geen AI-reviews kunnen een verifier-FAIL overrulen.
- Bij onderbreking geen automatische herstart of herstel van half uitgevoerde agents.
- Er zijn hardlimieten: Swift 210s per poging, reviewer 140s, Codex 600s, verifier 75s. Totale uitvoering kan aanzienlijk meer dan 25 minuten duren; dit is een integratietest, niet de vorige tijdsbenchmark.
- Run-output staat onder `~/ro-chain-d05-results/<timestamp>-dualtest/`, met **`TEST1-D05.json` en `TEST2-ESCALATION.json` als afzonderlijke resultaten**, plus een gezamenlijk `RESULTS.md`.
- Codex-verbruik is reëel; de tweede test vraagt altijd minstens één echte Codex-codegeneratie zodra de preflight en verificatie slagen.

### Eerlijkheid van de resultaten

Test 1 kan ook PASS_LOCAL of MODEL_ERROR eindigen, en Test 2 kan CODEX_NOT_VERIFIED eindigen. De software **garandeert niet** dat Codex de bug daadwerkelijk oplost, en telt ook geen nep-fix als groen. Ze rapporteert fouten expliciet en bewaart de controleerbare logs en patches.
