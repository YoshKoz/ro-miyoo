# RO-Miyoo: autonome herstelronde (Swift → Podman → Inkling)

**Doel:** één herstelronde op de al geteste Swift-patch; géén nieuwe grote codegeneratie, geen eerdere GPU-werkzaamheden opnieuw doen, geen automatische GitHub-commits, pushes, PR's of merges.

## Starten op de G14

Vereist: bestaande WSL-installatie met `podman`, `aider`, de reeds gebruikte CUDA llama.cpp-versie en Swift/Inkling-modellen. Versie 2 moet al succesvol de echte kaarten en hosttests hebben doorlopen en een herreview met `INKLING_REQUESTS_CHANGES` hebben. De originele staat blijft ongewijzigd.

1. Download `miyoo-realdata-autofix-v1.zip` naar Windows Downloads.
2. Voer in WSL uit:

```bash
unzip -oq /mnt/c/Users/g14/Downloads/miyoo-realdata-autofix-v1.zip -d "$HOME"
bash ~/miyoo-realdata-autofix-v1/start.sh \
  "$HOME/miyoo-realdata-agent-runs/swift-20261130-132604-6376b2"
```

De launcher geeft `AUTOFIX_LOG=...`; monitor het exacte pad met `tail -f`. **Start de runner niet opnieuw zolang hij actief is.** Hij regelt zelf de modelwissel; poort 8091 moet vrij zijn.

## Verloop en poorten

- **Preflight**: vereiste originele run is `INKLING_REQUESTS_CHANGES`, 3/3 eerder gekalibreerde Inkling-controles, bestaande baselines en originele echte-kaart-oracle PASS. Verifieert SHA-256 van patch, code en review. Leest het bestaande testresultaat zonder wijzigingen.
- **Red**: onafhankelijk in een **rootless Podman-container zonder netwerk**. Twee reeds door de oorspronkelijke patch gebroken scenario's moeten *exact* falen: een beschadigde `.rinfo` mag niet stilzwijgend verdwijnen uit een volledig ogende bereikbaarheidslijst; een afgekapt NPC-record mag geen Python traceback geven. De overige 11 regressies moeten slagen. Geen GPU gebruikt vóór deze controle.
- **Swift**: één verse Aider-sessie voor uitsluitend `tools/mapcheck.py` in een privé-scratchkopie. 16K context, 12K metadata-input, 3K output; token- en timeoutfouten worden geblokkeerd. Wijzigingen buiten dit bestand blokkeren de run. `tools/region_gate.py` blijft behouden omdat het eerdere bezwaar over ongeldige start al door de code/test is afgedekt.
- **Green**: voegt ná Swift de door ons geschreven `tools/test_travel_audit.py` toe en draait alle 13 tests in een netwerkloze Podman-container. De modelcode kan deze test niet zelf aanpassen tijdens de Aider-sessie.
- **Trusted oracle**: de oorspronkelijke onafhankelijke real-data-verificatie op drie geconverteerde RO-kaarten (alleen-lezen mount).
- **Volledige suite**: `build.sh test` onder Podman met de oorspronkelijke ASan/UBSan-configuratie. Alles moet `PASS` zijn.
- **Inkling**: stopt Swift-server, start Inkling-server, test twee defecte en één correct goedkeuringsvoorbeeld (3/3 vereist), en beoordeelt de volledige patch tegen het contract. Vraagt Inkling opnieuw wijzigingen, dan **stopt** de workflow; er volgt geen eindeloze autoreparatie.
- **Output**: `repaired-candidate.patch`, `autofix-state.json`, logs en `inkling-repair-review.json`. Alleen bij alle PASS + Inkling `APPROVE` wordt `PR_DRAFT.md` aangemaakt. Geen GitHub-acties.

**Veiligheidsgrens:** de Podman-testprocessen zijn netwerkloos en read-only voor de originele kaartdata. Aider draait als het lokale WSL-gebruikersproces in een afzonderlijke werkmap en heeft **geen volledig OS-sandboxmodel**. Zijn proxy-instellingen blokkeren gewone HTTP-proxy-uitgangen, maar dit is geen harde netwerkisolatie voor een onbetrouwbare coder. Gebruik alleen in je eigen vertrouwde ontwikkelomgeving.

## Resultaat controleren

```bash
# Vul het pad uit AUTOFIX_SESSION=/... in:
RUN="$HOME/miyoo-realdata-agent-runs/autofix-..."
python3 -m json.tool "$RUN/autofix-state.json"
cat "$RUN/PR_DRAFT.md"   # bestaat alleen bij volledige goedkeuring
ls -lh "$RUN/repaired-candidate.patch"
```

De patch is tegen de **historische pinned baseline** opgesteld. Controleer en test opnieuw tegen actuele `main` vóór een echte draft PR; wijzigingen van Google Antigravity in het originele werk worden niet aangepast.

## Lokale, GPU-loze zelftest

```bash
python3 "$HOME/miyoo-realdata-autofix-v1/selftest_autofix.py"
```

Deze zelftest simuleert goedkeuring, runner-scopebreuk, gemanipuleerde SHA, onverwachte red-test en een afgekeurde reviewer. Hij voert geen model- of Podman-test uit.

## Diagnostische statuscodes

- `RED_UNEXPECTED`: de oorspronkelijke code faalt niet op precies de verwachte twee reproduceerbare defecten; geen coder gestart.
- `REPAIR_BLOCKED`: tokenprobleem, geen feitelijke wijziging of bestanden buiten scope.
- `TESTS_FAILED`: nieuwe regressie, real-data-oracle of volledige build mislukt; reviewer wordt niet ingeschakeld.
- `REVIEWER_UNRELIABLE`: de gekalibreerde Inkling-controles zijn niet alle drie correct.
- `REVIEW_REQUESTS_CHANGES`: tests groen, maar Inkling geeft nog concrete codebezwaren; de reparatie stopt veilig.
- `APPROVED`: host- en reviewfase geslaagd, **niet** fysiek op Miyoo Mini Plus getest, nog geen GitHub-PR.

Alle logbestanden en de oorspronkelijke bronrun blijven lokaal bewaard.
