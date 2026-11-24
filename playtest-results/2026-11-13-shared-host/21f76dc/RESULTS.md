# Gecombineerde hosttest: YoshKoz-basis plus onze zelfstandige tests

Geteste broncommit: `21f76dc6eafa38a98a26b735a235b298d2ed1098`.
Datum: 2026-11-13. Omgeving: uitsluitend synthetische hosttest, geen Miyoo.
Beide compiler-runs begonnen met een schone Git-worktree; bronhashes,
compileridentiteit en commit staan in de mappen `gcc/` en `clang/`.

## Gemeten resultaten

| Controle | Uitkomst | Bewijs |
|---|---|---|
| Core, saves, drawing en gameplay | PASS, 181 `ok`-regels | `core.log` |
| Doorlopende echte main/UI/core-route | PASS, 22 checks per compiler | `gcc/none/`, `clang/none/` |
| Aparte koude herstart na die route | PASS, 3 checks per compiler | `*/none/reload-*` |
| Acht UI/inventory-scenario's plus vijf koude herstarts per scenario | PASS, 48 processen en 271 checks per compiler | `*/edges/`, `*/runner.log` |
| Missing warp, missing NPC, skipped buy, missing save | Alle vier terecht afgekeurd, per compiler | `*/missing-*/`, `*/skip-buy/`, `*/runner.log` |
| Bewijsvalidatoren | 23 + 15 negatieve tests, normaal en met Python `-O`, per compiler | `*/runner.log` |
| S05-parserregressie vóór onze reparatie | Terecht FAIL op de gecombineerde baseline vóór deze fix | `parser-before.log` |
| S05-parserregressie na onze reparatie | PASS, 3 tests; ook onder `-O` | `parser-after.log`, `supplementary-checks.log` |
| Bestaande fysieke-dossiervalidator | PASS, 5 structuurtests normaal en onder `-O`; geen fysiek spelbewijs | `supplementary-checks.log` |
| Shellcheck van alle tracked scripts buiten archiefdata | PASS | `supplementary-checks.log` |
| Echte geconverteerde gamecontent | NOT RUN, exit 77: data ontbreekt | `content.log` |
| Bestaande assetgebonden `build.sh ui`-suite | NOT RUN: benodigde echte/staged assets ontbreken; niet aangeroepen | Zie gescheiden synthetische UI-resultaten hierboven |
| Miyoo, ARM, echte mapobjecten, audio, fysieke bediening | NOT RUN: geen apparaatuitvoering | Geen device-claim |

Compilers: GCC 15.2.0 en Clang 21.1.8. De integratierunner bouwt met
AddressSanitizer, UndefinedBehaviorSanitizer en float-cast-overflow-controle,
zonder sanitizer recovery. De logs bevatten de resultaten; een verwachte
negatieve scenario-FAIL is geen onverwachte suitefout.

## Nieuwe bevindingen tegen hun actuele code

- **S05 vals groen, gereproduceerd en gerepareerd:** Bash `read` verwijderde
  de afsluitende `|`, zodat `inv=|` veranderde in `inv=` en ook een niet-lege
  inventaris matchte. Scheiding van velden met `!` behoudt de marker. De
  regressietests gebruiken de echte rows en de Bash-parser/matcher.
- **Route-driverexit blijft open:** een gemockte driver die exit 1 teruggeeft,
  maar eindigt met een plausibele `prt_in`-regel, wordt nog steeds PASS.
  Dit is een bewezen hostreproducer van de beslislogica, geen device-run.
- **Nul getekende grond blijft open:** acht snelle yaw-logs met nul
  ground-cells worden nog steeds goedgekeurd door de timingparser. Snelheid en
  geheugengebruik vormen geen bewijs dat de grond zichtbaar is.
- **Wel bevestigd verbeterd:** te hoge VmHWM wordt afgekeurd, expliciet
  `"ok":0` wordt afgekeurd en BLOCKED telt mee als INCOMPLETE. De huidige
  lock-/childprocess-afhandeling blijft een afzonderlijk open veiligheidsvraagstuk.

Zie `device-review-probes.log` en de veilige reproducer
`review-current-devtest.sh`. De reproducer vervangt alle transport door mocks,
roept `main` niet aan en maakt geen SSH-verbinding. Zijn exit 0 betekent dat
de beschreven bevindingen zijn gereproduceerd, niet dat de runner geschikt
is verklaard voor een apparaat.

## Reproduceren

```sh
git checkout 21f76dc6eafa38a98a26b735a235b298d2ed1098
bash build.sh test
CC=gcc bash tools/hostcheck.sh
CC=clang bash tools/hostcheck.sh
python3 tools/test_devtest_expectations.py
python3 -O tools/test_devtest_expectations.py
python3 tools/test_physical_evidence.py
python3 -O tools/test_physical_evidence.py
git ls-files '*.sh' ':!playtest-results/' | xargs shellcheck
```

Voer de bewaarde review-reproducer vanaf een latere evidencebranch uit met
`PROJECT=/pad/naar/de/geteste/checkout bash /pad/naar/review-current-devtest.sh`.
Hij is bedoeld voor deze bronversie; toekomstige fixes mogen de bekende
defecten uiteraard veranderen.

## Grenzen en overdracht

Deze bestanden zijn nieuwe meetgegevens voor de samengevoegde code, niet
hergebruikte resultaten van onze oudere fork. Alleen logs, JSON-traces,
bronhashes en de review-reproducer zijn gearchiveerd; uitvoerbare bestanden,
fonts, assets en synthetische saves zijn niet meegecommit.

De volledige echte route, map/yaw-matrix en duurtest blijven open. Zie de
[gezamenlijke analyse en vervolgopdracht](../../../docs/archive/shared-host-reconciliation.md).
YoshKoz' repo is primair; onze fork bewaart code en bewijs. Equipment-WIP is
uitgesloten en periodieke monitoring blijft gepauzeerd.
