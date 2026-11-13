# Gecombineerde kandidaat: gerepareerde harness en grotere test

Datum: 2026-11-13. Geteste bron: `2537e745c3227c9ba7d26c707221943837b45a43`.
Dit is gemeten hostbewijs, met originele synthetische fixtures. Er is door
ons geen SSH naar de Miyoo, ARM-uitvoering of echte clientcontenttest gedaan.

## In deze kandidaat

- Onze eerdere hostbasis en ruwe bewijsdata uit PR41.
- YoshKoz' engine-/decor-/portal-/UI-commits uit PR42,
  head `64af26a75b89c32d775ba169cf0fef053d5ffba3`.
- YoshKoz' taakbord uit PR43,
  head `e1a392f94768b7afed98aff89071dd45f4d934a5`.
- Nieuwe runnerreparaties en regressies; bronconflicten zijn opgelost met
  behoud van beide kanten en de oorspronkelijke commit-auteurs.
- Werkelijke renderer-yaw en cachebewuste grondsubmissies als telemetry.
  Geen upstream merge, geen equipment-WIP en geen dependency-bump uit PR40.

## Nieuwe gemeten uitkomsten

| Controle | Uitkomst | Ruw bewijs |
|---|---|---|
| Core/save/soft-gfx/gameplay | PASS, 181 checks | `core.log` |
| Nieuwe harness | PASS, 50 unittest-methoden plus foutmatrix-subcases | `harness-normal.log` |
| Dezelfde harness onder Python `-O` | PASS, 50 tests | `harness-optimized.log` |
| S05 exacte inventarisregressie | PASS, 3 tests normaal en onder `-O` | `static-board.log` |
| Taakbord | PASS, 19 unittests en 16 geldige kaarten | `static-board.log` |
| Taakbord onder Python `-O` | PASS, 19 tests; aanvullende verificatie na de bronrun | `board-optimized.log` |
| Bestaande fysieke-dossierstructuur | PASS, 5 unittests; geen fysiek spelbewijs | `static-board.log` |
| Shellcheck | PASS op alle tracked scripts buiten archiefdata | `static-board.log` |
| GCC 15.2.0: werkelijke main/UI-route | PASS, 22 checks plus 3 koude-herstartchecks | `gcc/none/`, `gcc/runner.log` |
| Clang 21.1.8: dezelfde route | PASS, 22 plus 3 checks | `clang/none/`, `clang/runner.log` |
| Acht inventory/input-edges, vijf koude herstarts per edge | PASS, 48 processen en 271 checks per compiler | `*/edges/`, `*/runner.log` |
| Ontbrekende warp/NPC, overgeslagen aankoop, ontbrekende save | Alle vier terecht afgekeurd, per compiler | `*/missing-*/`, `*/skip-buy/`, `*/runner.log` |
| Validators tegen vals bewijs | PASS, 23+15 tests normaal en onder `-O`, per compiler | `*/runner.log` |
| Werkelijke renderer/cache-regressies | PASS, 4 per compiler onder sanitizers | `*/ground-prof.log` |
| Echte package-content | NOT RUN, exit 77 wegens ontbrekende private data | `content.log` |
| Bestaande assetgebonden UI-suite | NOT RUN hier; geen echte staged clientdata | Geen fysieke/real-contentclaim |
| Grotere device-ronde | Alleen plan gegenereerd; NOT RUN, dry-run exit 3 | `expanded-plan.json` |

Beide compiler-runs begonnen op de hierboven genoemde commit met een schone
Git-worktree. Elke map bevat commit, compileridentiteit, bron-SHA256's en
de lege worktree-status. De C-integratietests gebruiken ASan, UBSan en
float-cast-overflow-controle zonder recovery.

De waarschuwing over een ontbrekende portal-sprite in de white-box
rendererregressie is verwacht: die test gebruikt één originele cel/texture
zonder clientassets. Hij claimt geen aanwezige echte portalgraphics.

## Bewezen reparatiegedrag

- Een niet-nul game/driver/transport-exit wordt niet groen door een plausibele
  laatste mapregel; ontbrekende replies, `"ok":0` met spaties, dubbele JSON-keys,
  verkeerde PID en incomplete state worden afgekeurd.
- S05 vergelijkt de volledige lege inventaris. Een extra item, gewijzigde
  geldwaarde of substring-truc wordt afgekeurd.
- De echte POSIX-wrappers zijn met fake executables getest op succes,
  geneste wrappers, game-/driverfouten, vastlopen, TERM, stale cases,
  vreemde locks en behoud van een persoonlijk naamgenootbestand.
- MainUI wordt na eigen pauzering hervat; een al gestopte MainUI blijft
  onaangeroerd. De PID-0-test gebruikt een gemockte signaalfunctie en kan
  ook bij een regressie geen echte processgroep signaleren.
- Keytap valideert vooraf het hele script, meldt schrijffouten en geeft
  de ingedrukte toets bij TERM vrij. Rod vereist de eigen PID/starttijd.
- Een gewijzigde binary, tool, asset of manifest wordt geweigerd; ook een
  gelijktijdig gewijzigde lokale/remote tool doorbreekt de vastgepinde hash niet.
- Nul grondsubmissies faalt. Een legitieme cachehit met nul nieuwe
  rastercellen blijft geldig, maar lege chunks maken geen grondbewijs.
- Na een veilige assertionfout worden onafhankelijke cases niet geschrapt;
  onzekere cleanup stopt de batch en maakt de rest NOT RUN.

## Klaar voor de andere kant

De nieuwe grotere ronde heeft 34 uitvoerbare cases:

- 24 camera-metingen: drie maps, elk acht hoeken.
- Zeven shop-/inventory-/reloadcases via echte input en UI.
- Een doorlopende koop/terugkeerroute plus aparte koude herstart.
- Een statische veld-load-soak met minimaal 1800 actieve seconden.

De visuele objectaudit blijft daarnaast expliciet BLOCKED tot werkelijk
bron/conversie/package/runtime/frame-bewijs is geleverd. Counters bevestigen
geen correct bankje, gebouw of boom. Ook daadwerkelijke doelplatform-
portabiliteit en nieuwe ARM-package/assetidentiteit zijn hier niet bewezen.

Zie [uitvoeropdracht en voorwaarden](../../../docs/device-harness-hardening.md):
de uitgeruste lokale sessie draait eerst echte content/UI-checks, de
eigenaar benoemt één actuele LAN-uitvoerder, daarna preflight/shops vóór
een expanded run. Geen blinde retry, reboot, brede kills of persoonlijke save.
Lever één nieuwe resultaten-/fix-PR; declareer geen ontbrekende test als PASS.

Een eerdere complete combinatierun op `c1658ea` staat apart bewaard als
historisch hostbewijs. Latere board-/rapportagewijzigingen zijn geen nieuwe
engine-meetkandidaat; gebruik deze exacte broncommit voor bovenstaande cijfers.
