# Fysieke playtest: de open controles afsluiten

## Opdracht aan YoshKoz en zijn AI

Voer deze ronde uit samen met een fysieke tester. Gebruik `3caeda0` als
dezelfde binary nog beschikbaar is; deze PR wijzigt geen spelcode. Controleer
de geïnstalleerde binary-hash tegen het bestaande manifest. Is een andere
binary nodig, leg dan de identiteit vast en herhaal de automatische controles.
Meng geen resultaten van verschillende builds. Voeg geen nieuwe features toe.

Een AI kan logs en schermbeelden analyseren, maar fysieke knoppen en hoorbaar
geluid moeten door de tester worden bevestigd. Een actief audioserverproces
bewijst niet dat geluid hoorbaar was. Vul geen ontbrekende observaties in.

## Voorbereiding door de AI

1. Bewaar save en logs buiten de app-map; verifieer de kopieën. Gebruik een
   aparte test-save. Verwijder geen oorspronkelijke save.
2. Registreer full commit SHA, binary-SHA256, Onion/firmware, CPU-policy en volume.
3. Lever een visuele route naar het veld en de juiste Tool Dealer met kaartnaam
   en vertrek/aankomstcoördinaten. Vermijd andere warpzones. Gebruik geen vaste
   looptijden als navigatiebewijs: die bleken onbetrouwbaar.
4. Zorg voor zeny voor twee potions, inventarisruimte, ontbrekende HP en genoeg
   vrije punten om STR te verhogen. Gebruik zo nodig een duidelijk benoemde
   testfixture via de echte game-API. Houd fixture en normaal gespeelde
   voortgang uit elkaar.
5. Zet vooraf een leeg resultaatdossier klaar. Registreer tijdens de sessie.
   Schermopname is optioneel: geen gezicht, stem of privéomgeving nodig.

## Eén ronde van circa 15–20 minuten

Per regel: sessie-ID en begin/eindtijd in seconden sinds gamestart registreren.
Bij herstart een nieuw sessie-ID gebruiken. Kopieer na elke exit de ruwe log
direct naar een unieke naam, ongeacht de bewaarlimiet van de launcher.

| ID | Test | Verplicht bewijs |
|---|---|---|
| P01 | Alle richtingen en A, X, B, START, MENU, SELECT gebruiken; A vasthouden tijdens combat. | Per knop het effect; screenshot HUD/speler; fysieke bevestiging oriëntatie, leesbaarheid en echte sprites versus fallback. SELECT mag bij P05. |
| P02 | Stad → veld → stad → Tool Dealer → stad; deuren, hoeken, muziek en zichtbaarheid controleren. | Geordende kaart/coördinatenlijst; screenshot juiste shop en veld; fysiek gehoord muziekgedrag per overgang; vastlopen/warp-bounce met tijdstip. |
| P03 | Minstens 120 s lopen en vechten met meerdere monsters tegelijk in beeld tussen dichte bomen; A vasthouden, Bash herhalen en drops pakken. | Volledige ruwe perf/prof-log en combat begin/eind; werkelijk aantal zichtbare monsters (niet totaal mons uit log); screenshot/clip van belasting; hit/Bash/death-geluid afzonderlijk fysiek bevestigd; stuttertijdstippen. |
| P04 | Twee Red Potions kopen, één gebruiken terwijl gewond, één verkopen; STR eenmaal verhogen. Menu-pauze en openen/sluiten zonder actie controleren. | Zeny, potioncount, HP/maxHP, STR en vrije punten vóór/na elke afzonderlijke actie; werkelijke prijzen en STR-kosten. Exacte delta's: zeny -2×koopprijs en +verkoopprijs, potions +2/-1/-1. Statkosten zijn niet noodzakelijk één punt. HP meten vóór extra regen of de verstoring benoemen en herhalen. |
| P05 | Op veilige plek staat vastleggen, SELECT, Onion zien/horen, herstarten, direct vergelijken vóór beweging. | Voor/na: kaart, exacte positie, level, numerieke EXP, zeny, alle item-ID/counts, zes basisstats en vrije punten. Gebruik zo nodig read-only instrumentatie/save-decoder via game-API naast screenshots. Bewaar saves privé. HP/SP apart beoordelen wegens regen/tijdsverloop. Verklaar elke afwijking; onverwachte positie is geen PASS. |
| P06 | Na herladen opnieuw lopen, vechten, menu gebruiken, SELECT. | Tweede sessielog; fysieke bevestiging normaal gedrag en terugkeer van Onion mét hoorbaar geluid. |

Gebruik werkelijke prijzen/coördinaten uit de DB als die afwijken.
AI mag een kleine read-only meetvoorziening maken als exacte waarden anders
onzichtbaar zijn. Dat wordt een nieuwe kandidaat met nieuwe hash en regressietest,
niet stiekem dezelfde `3caeda0`. SSH-invoer vervangt geen fysieke knoppencheck.

## Alleen noodzakelijke gegevens terugleveren

Map: `playtest-results/<datum>-physical/<build>/`.

- `result.json`: identiteit en P01–P06, met fysieke observaties.
- `state-deltas.md`: getallen per transactie/statusactie en savevergelijking.
- Unieke ruwe logs van alle sessies, niet alleen geselecteerde regels.
- Enkele screenshots of één korte schermclip voor beeld, route en combatload.
- `summary.md`: fps-range van combatintervallen, worst frame, RSS/HWM,
  profielkosten en fouten met reproductiestappen/tijdstip.

Geen data.grf, assets, persoonlijke saves, credentials of systeemdump committen.
Saves blijven privé; geef hashes en uitgelezen waarden terug. Verwijs naar
bestaande automatische resultaten/duurtest; voer ze op dezelfde binary niet
onnodig opnieuw uit. Bewaar lokaal complete logs ook als de test faalt.

## Resultaatstructuur

Maak result.json met dit schema (voorbeeld, geen uitslag):

```json
{
  "build": {"commit": "FULL_40_HEX_SHA", "binary_sha256": "64_HEX_SHA"},
  "tester": "fysieke tester",
  "device": "Miyoo Mini Plus / Onion / firmware",
  "cpu_policy": "uitgelezen waarde",
  "volume": "waargenomen stand",
  "checks": [
    {
      "id": "P01",
      "status": "OPEN",
      "session": "session-01",
      "start_s": 0,
      "end_s": 60,
      "observation": "",
      "physical_confirmed": false,
      "evidence": ["session-01.log", "state-deltas.md"]
    }
  ]
}
```

Vul alle zes controles in. Status: PASS, FAIL, BLOCKED of OPEN. Een FAIL met
bewijs is nuttig; een verzonnen PASS niet.

Voer uit: `python3 tools/check_physical_evidence.py <map>/result.json`.
Exit 0 betekent alleen: alle zes uitgevoerd, fysiek bevestigd en verwijzend
naar niet-lege bestanden. Het script beoordeelt geen inhoud of spelgedrag.
FAIL blijft een functionele fout. Exit 1 betekent: dossier aanvullen.

De AI moet vervolgens de inhoud beoordelen: ruwe combatmetingen >=30 fps per
10 s-interval, peak RSS <48 MiB, correcte transacties/persistentie, geen crash,
warp-loop of voortgangsverlies; fysieke waarnemingen met tester bevestigen.
Laadpieken en uitzonderingen apart rapporteren, niet verbergen in gemiddelden.
Publiceer een resultaat-/fix-PR naar `main`. Geen “playtest geslaagd” voordat
alle zes PASS zijn én hun inhoud is gecontroleerd. Vermeld wat openblijft.
