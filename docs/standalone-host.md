# Zelfstandige hostbasis

Deze basis is onze onafhankelijke hosttest, zonder AI of apparaat van een
andere ontwikkelaar. Basis: upstream-main `a9e8591`. De renderfix uit PR #35
(`bcca25c`) zit daar al in en is dus niet gecherrypickt. Onze eigen hosttests
`3148eaf` en `d3c3b3c` zijn gecherrypickt als `0b5606c` en `46a3f29`; de
oorspronkelijke auteurs blijven behouden. Geen main-branch is gemerged.

## Zelf uitvoeren

Vereist: GCC met AddressSanitizer/UBSan/float-cast-overflow, Python 3,
SDL2/SDL2_ttf/SDL2_mixer-developmentlibraries, een Liberation Sans-font en
`timeout` (coreutils). Bijvoorbeeld op Ubuntu:

```sh
sudo apt-get install build-essential python3 libsdl2-dev libsdl2-ttf-dev libsdl2-mixer-dev fonts-liberation
bash build.sh test
bash tools/hostcheck.sh
```

De runner accepteert ook `CC=clang bash tools/hostcheck.sh` voor een
onafhankelijke hostcompilercontrole; de compilerversie wordt vastgelegd.

Er is geen clientasset, rAthena-checkout, netwerk, SSH of Miyoo nodig.
De test genereert eigen RMAP/RINF- en databasefixtures in een uniek
`build/hostcheck-*/`-pad. Geen persoonlijk savebestand wordt geopend.

## Wat de test daadwerkelijk doet

De echte `engine/main.c`, renderer, inputverwerking, UI, combat, maploader
en savelogica draaien via SDL's dummy video-/audiodrivers. De linkerwraps
vervangen alleen tijd en toetsen en observeren de wereld na iedere tick.
Er zijn geen renderstubs, directe shop-API-calls of directe `goto`-calls.

Alleen vóór de eerste uitvoering wordt een synthetische start-save gemaakt:
1000 zeny, 14 HP, lege inventaris. Daarna worden speler, monsters, inventaris,
positie en map niet gepatcht. De fixture-creature heeft vaste stats en
gegarandeerde testloot; dit is geen RO-balansreferentie.

De doorlopende route:

1. Stad → veld via lopen en een echte warp.
2. Aanvallen via de A-toets; creature verslaan en EXP ontvangen.
3. Naar de drop lopen en precies één loot-item oppakken.
4. Terug naar de stad en via de winkelwarp naar de merchant lopen.
5. B opent de shop; A koopt tweemaal; geld 1000 → 900.
6. Shop sluiten zonder potion te gebruiken; teruglopen naar de stad.
7. Gewond met B één potion gebruiken; count 2 → 1, HP naar max.
8. Terug naar de shop, Sell-tab en potion kiezen; count 1 → 0,
   geld 900 → 925. De loot blijft behouden.
9. Terug naar de stad: zes echte warps in totaal.
10. SELECT bewaart en sluit af; de geschreven staat wordt vergeleken.
11. Een afzonderlijke executable-aanroep herstart de game met dezelfde save
    en controleert dat de spelerstaat werkelijk wordt hersteld.

De eerste uitvoering heeft 22 verplichte controles, de koude herstart 3.
De runner controleert ook de geobserveerde kaartvolgorde en eindboekhouding.
Save-v3 bewaart geen RNG-seed; die wordt daarom niet als opgeslagen contract
geclaimd. De tests wijzigen dat formaat niet.

## Geen vals groen

Vier opzettelijk gebroken scenario's moeten elk door hun eigen verwachte
assertion falen, niet alleen met een willekeurige compiler-/runtimefout:

- Verwijder de eerste warp uit de fixture.
- Verwijder de winkel-NPC uit de fixture.
- Onderdruk de twee kooptoetsen in de inputdriver.
- Verwijder de geschreven resultaat-save vóór de verificatie.

Daarnaast wijzigen validator-unittests het echte succesvolle bewijs:
ontbrekende/dubbele checks, verkeerde exitcodes, timeout, lege checks,
BLOCKED, een tekstwaarde in plaats van bool, fout schema/omgevingslabel,
ontbrekend resultaat, afgebroken trace, ontbrekende veldpassage en
verkeerde eindboekhouding. Ook de ongewijzigde positieve controle moet slagen.
De 23 route-/herstart-validatorchecks en 15 aanvullende UI-bewijschecks
draaien zowel normaal als onder `python -O`; optimalisatie
mag de bewijscontroles niet uitschakelen.

## Uitgebreide UI-randgevallen

Een tweede driver draait dezelfde echte main/SDL/UI/core/render-keten met
acht verschillende beginfixtures, steeds vlak bij de eigen testmerchant:

| Case | Bewijs via echte UI-input |
|---|---|
| Te weinig geld | 49 zeny: aankoop van 50 geweigerd zonder geld-/itemwijziging. |
| Precies genoeg | 50 → 0 bij kopen; tweede koop geweigerd; laatste item verkopen → 25; lege verkooplijst maakt geen geld. |
| Volle inventaris | 24 gevulde slots, potion afwezig: koop geweigerd, volledige inventaris en geld identiek. |
| Bestaande stack | Bij 24 slots mag potion stapelen; menugebruik verlaagt de stack; laatste potion verkopen maakt precies één slot vrij. |
| Maximale stack | 999 potions en 24 slots: extra aankoop geweigerd zonder gedeeltelijke transactie. |
| Vastgehouden toets | A vasthouden en OS-repeat-events veroorzaken maar één UI-aankoop. |
| Herhaalde economie | 20 koop/verkoopcycli, begin- en eindinventaris identiek, verlies exact 20 × 25 zeny. |
| Annuleren/pauze | B sluiten drinkt niets; menu pauzeert; vastgehouden beweging verplaatst de speler niet; sluiten verandert de staat niet. |

Elke case bewaart, sluit af en wordt vervolgens vijfmaal in een nieuw
executable-proces herladen: 40 koude herstarts bovenop de bestaande
doorlopende-routeherstart. Beginfixtures worden alleen vóór uitvoering
gemaakt; daarna geen statepatches.

De bewijsvalidator vergelijkt niet alleen PASS-vlaggen, maar ook verwachte
checknamen, case-/runidentiteit, geobserveerde kaart, positie, HP,
geld, potion-count en aantal inventarisslots. De extra unittest-suite
verwerpt ook oude resultaten van een andere case/run. Koude routeherstart-
traces moeten expliciet overeenkomen met de verwachte eindboekhouding;
alleen een `reloaded`-label is onvoldoende.

Ontbrekende data leveren geen PASS op. Elke poging heeft een unieke map;
oude resultaten worden niet hergebruikt. Eén fase is begrensd op 500 virtuele
ticks, de hele scenariodriver op 4000 ticks en ieder hostproces op 60 echte
seconden. Een timeout is geen geslaagde negatieve test.

## Resultaten lezen

De runner print het unieke bewijspad. Daar staan per scenario:

- `run.log`: echte game-output en assertions.
- `trace.jsonl`: geobserveerde checkpointstaten met map/positie/HP/geld/items.
- `result.json`: machinecontroleerbare verdicts, expliciet `synthetic-host`.
- `session.dat`: alleen de synthetische testsave, geen persoonlijk bestand.
- Bij de positieve case: `reload.log`, `reload-trace.jsonl` en
  `reload-result.json` van het afzonderlijke herstartproces.

De overkoepelende map legt ook commit, eventuele onopgeslagen wijzigingen
en SHA-256-hashes van de engine-/testbronnen vast.

De workflow `standalone-host` draait de kernsuite, deze volledige route en
negatieve tests bij pushes op `main`, `integration/**` en `standalone/**`,
en bij pull requests uit branches in deze repository. Bewijs wordt ook bij een
mislukte job als tijdelijk Actions-artifact bewaard. Een workflow in Git
hebben is niet hetzelfde als een succesvolle run: controleer de daadwerkelijke
Actions-uitkomst. Een pull request vanaf een fork levert hier geen check op,
want deze privérepository start geen workflow voor een fork-PR.

## Zelf de miniwereld spelen

Na een succesvolle test kan de gewone hostgame met de gegenereerde content
worden geopend. Kies het geprinte bewijspad:

```sh
bash build.sh host
CASE=build/hostcheck-REPLACE/none
cp "$CASE/session.dat" "$CASE/manual-play.dat"
./build/ro_host --map "$CASE/assets/maps/town.rmap" \
  --assets "$CASE/assets" \
  --font "$CASE/assets/fonts/LiberationSans-Regular.ttf" \
  --save-path "$CASE/manual-play.dat"
```

Dit start ná de geteste route, met 925 zeny en één loot-item; de testsave
blijft ongewijzigd. Plaatshoudergraphics zijn bewust. Voor een frisse
speler kan `--new` worden toegevoegd, maar die begint zonder testkapitaal.

## Bewijsgrenzen en vervolg

Dit is een zelfstandige synthetische integratietest, geen verklaring dat
Prontera of de echte Tool Dealer-route klopt. Het bewijst geen hoorbare
audio, fysieke knoppen, Onion-handoff, ARM-prestaties of langdurige
Miyoo-stabiliteit. Er is geen device-testscript geactiveerd.

Volgende technische stap: deze basis uitbreiden met aanvullende
inventaris-/economie-/save-randgevallen en geschikte renderfixtures, daarna
equipment/jobprogressie in kleine geteste wijzigingen. De oude
apparaatvragen blijven apart open.
