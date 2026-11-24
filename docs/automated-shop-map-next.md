# AI-opdracht: winkels afronden, daarna mapdekking gericht uitbreiden

> Vervolg: `docs/archive/execute-shop-yaw-results.md` bundelt ronde A van deze opdracht
> met de meting van de acht camerahoeken en levert één dossier op. Die opdracht
> is leidend voor de oplevering; de criteria hieronder blijven de inhoudelijke
> basis.

## Prioriteit en werkwijze

Deze PR is de nieuwe automatische opdracht namens de gebruiker. Voer eerst
ronde A uit; lever bewijs terug voordat ronde B of meer content start.
De eigenaar meldt dat zijn AI automatisch op een nieuwe PR reageert. Deze
opdracht is uitvoeringswerk, niet uitsluitend een review van documentatie.
Rapporteer wat werkelijk uitgevoerd is; als je workflow alleen mag reviewen,
meld die beperking expliciet aan YoshKoz in plaats van uitvoering te suggereren.
Wijzig geen autorisaties, allowlists of repo-instellingen.

Werk vanaf een vastgelegde actuele main op een aparte implementatiebranch.
Hergebruik bestaande tests, drivers en opgeslagen bewijs op de integratiebranch.
Neem benodigde helpers via expliciete commits over, niet via een blinde merge.
Verander niet de gamelogica om een test te laten slagen.

**Verschil met PR #22:** automatiseer wat automatiseerbaar is. Shopgedrag,
mapdata en gerenderde schermbeelden kunnen zonder fysieke tester onderzocht
worden. Markeer daarbij “automatisch”, niet “fysiek bevestigd”.
Laat een fysieke knoppentest niet alle automatische voortgang blokkeren.
YoshKoz heeft geluid fysiek bevestigd in de reactie op PR #22
(issuecomment-6849107692). Neem die eigenaarsverklaring over met die herkomst;
vraag geen herhaling van dezelfde luistertest. Het is geen verklaring dat elk
afzonderlijk effect op alle toekomstige builds getest is.

## Ronde A: winkels daadwerkelijk op de Miyoo testen

### Route en toegang

1. Lees actuele warps, walkgrid en NPC/shopdata van de verpakte assets.
   Controleer coördinatenconversie en onderscheid alle ingangen naar prt_in.
2. Bepaal de deur van de Tool Dealer via warpbestemming en NPC-locatie.
   Plan een route over de walkgrid met andere warpgebieden als te vermijden
   zones. Gebruik korte bewegingen met teruggelezen positie en expliciete
   key releases. Herhaal niet de vijf mislukte open-loop routes.
3. Leg stad → juiste interieur → NPC → geopend shopmenu → stad vast.
   Na elke warp kaart en positie controleren; alleen “prt_in” is onvoldoende.
   Sla een screenshot van NPC en shopmenu op.
4. Na twee routepogingen: stop de blinde herhaling en analyseer het verschil
   tussen verwachte en werkelijke positie/warp. Lever de oorzaak en een
   gerichte routefix. Test daarna opnieuw.

Route en transacties zijn afzonderlijke controles. Als navigatie geblokkeerd
blijft, mag een aparte, benoemde testfixture de speler veilig naast de NPC
starten om transacties via de echte UI te testen. Gebruik daarvoor de game-API
en een disposable save. Geen geld/inventory patchen tijdens transacties.
Claim dan geen geslaagde toegangsroute; rapporteer die apart als BLOCKED.

### Transacties via echte game en UI

Gebruik dezelfde geïdentificeerde ARM-binary voor de hele sessie. Prepareer
genoeg zeny, inventarisruimte, ontbrekende HP en Red Potions. Noteer een
fixture expliciet. Injecteer zo nodig input via de bestaande driver:
dit test de software-inputketen, niet de fysieke knop.

| ID | Actie | Te bewijzen |
|---|---|---|
| S01 | Open/sluit winkel zonder actie | Geen verandering in zeny, item-ID/counts of HP door een transactie. |
| S02 | Koop twee Red Potions | Prijs uit actuele DB/UI; per aankoop zeny -prijs, count +1. Geen ongewenste extra aankoop door key-repeat. |
| S03 | Gebruik één potion terwijl gewond via Items-menu | Count -1 en HP omhoog binnen maxHP; meet vóór extra regen of registreer ticks en scheid regen van itemeffect. |
| S04 | Verkoop één potion | Zeny +actuele verkoopprijs, count -1; overige items ongewijzigd. |
| S05 | Onvoldoende zeny | Aankoop geweigerd, geld/inventaris ongewijzigd. |
| S06 | Volle inventaris of volle stack | Geen gedeeltelijke transactie, geen geldverlies; kies aantoonbaar de grens uit de API. |
| S07 | SELECT en herladen na transacties | Map/positie, geld en volledige inventory exact gelijk; normale regen apart behandelen. |

Bewijs per stap: sessie, gametijd/ticks, concrete input, voor/na-getallen
(zeny, item-ID/counts, HP/maxHP), verwachte delta en waargenomen delta.
Gebruik ondersteunde read-only statusinstrumentatie of decodeer de eigen save
via de game-API. Documenteer layouts/buildidentiteit bij procesinspectie.
Een nieuwe meetbinary is een nieuwe kandidaat met nieuwe hash en regressies.
Voer S05/S06 minimaal geautomatiseerd op host met echte packaged content uit
als veilige device-fixtures ontbreken; label die omgeving eerlijk.

Als een bug gevonden wordt: aparte fixcommit, regressie die zonder fix faalt,
rebuild met nieuwe identiteit en herhaal de betrokken scenario's.

## Ronde B: kleine visuele kaartcontrole

De gebruiker ziet bankjes, bomen en gebouwen ontbreken. Behandel dit als een
te onderzoeken visueel defect, ook als bestandstellingen zeggen “assets present”.
Doe eerst drie bekende kijkpunten in de bestaande kaarten:

- **Prontera:** één herkenbaar gebouw en één bankje, met locatie uit brondata.
- **prt_fild08:** boomgroep, schaduw en speler vóór/achter de bomen.
- **prt_in:** Tool Dealer, interieurvloer en zichtbaar interieurdecor.

Kies objecten die daadwerkelijk in de gebruikte client/mapbron bestaan.
Ontbreekt een bankje daar, label “niet in brondata”; verzin geen object.
Leg voor elk object de volledige keten vast:

| Stap | Vereist bewijs |
|---|---|
| Bron | Map/model/texture en objectplaatsing, bijbehorende mapcoördinaat. |
| Conversie | Succes, uitgesloten/unsupported model, ontbrekende texture of converterfout. Geen stil overslaan. |
| Pakket | Bestandsnaam en hash van de gebruikte geconverteerde bestanden; geen bronassets uploaden. |
| Runtime | Object geladen, positie/schaal/anchor, culling en Y-sort; verklaar waarom object wel/niet zichtbaar is. |
| Beeld | Vaste camera/spelerpositie en gerenderd frame; herkenbaar object zichtbaar, geen zwarte gaten/verkeerde overlap. |

Review PR #23 als mogelijke bestaande fix, niet als bewijs dat alles is
opgelost. Noteer of de test mét of zonder die wijzigingen liep. Controleer
vers opnieuw geconverteerde assets: een codefix vervangt geen oude .rgnd.
Bankjes/gebouwen die de billboardroute niet ondersteunt blijven expliciete
defecten. Niet maskeren met een bestandstelling of willekeurige placeholder.

Neem eerst hostframes met echte content; daarna dezelfde kijkpunten via de
devicepresentatie als toegang mogelijk is. Een hostframe bewijst niet de
Miyoo-schermoriëntatie. Bij device-screenshotbeperkingen laat je dat expliciet
open en lever je wel de automatische pipelinebewijzen.

## Ronde C en daarna: dekking per kaart uitbreiden

Pas na bewijs van A en de drie kijkpunten:

1. Volledige Prontera-route in sectoren: buitengebied, deuren, NPC's,
   bankjes/props, gebouwen, zichtbaarheid/occlusie en collision/warps.
2. Volledig prt_in en prt_fild08: alle bereikbare warps en NPC-interacties,
   monster-/itemassets, decor en herhaald reizen met perf/geheugenmetingen.
3. Eén direct aangrenzende kaart per volgende PR. Kies op basis van de echte
   warpgraph en aanwezige bronnen, niet op een vooraf verzonnen lijst.
4. Per kaart een coverage-matrix: verwacht, ondersteund, geconverteerd,
   geladen, gerenderd en interactie getest, met bewijs en expliciete gaten.

“Volledige map” betekent niet alle frames van alle animaties exhaustief getest:
definieer sampling, noem unsupported formats/props en onderscheid scenery-NPC,
werkende shop en niet-geïmplementeerd script/quest. Claim geen volledige RO
Offline op grond van enkele kaarten. Bewaak de afgesproken pre-renewal scope
(Novice, originele 1st/2-1/2-2; geen trans/rebirth, Renewal of 3rd/4th jobs).

## Teruglevering: klein, compleet en herleidbaar

Plaats in een nieuwe resultaten-/fix-PR naar main:
`playtest-results/<datum>-shops-map/<candidate>/`.

- `RESULTS.md` volgens `docs/archive/automated-shops-results.md`.
- Ongewijzigde ruwe sessielogs met perf/prof, gekoppeld aan testtijdstippen.
- `transactions.csv`: één rij per actie, met alle voor/na-getallen.
- `map-coverage.csv`: één rij per gekozen object/NPC/warp en ketenstatus.
- Enkele vaste screenshots van shop en de drie kijkpunten.
- Testcommando's, exitcodes en binary/build-/assetmanifestidentiteit.

Alleen toegestane gameframes en minimale tekstmetadata; geen data.grf,
clientassetbundels, persoonlijke saves, credentials of onnodige memorydumps.
Preserveer bestaande saves en logs; snapshots van test-saves blijven privé.

Schrijf als PR-reactie kort: wat is uitgevoerd, uitslag winkels, uitslag per
kijkpunt, bugs/fixes, wat nog geblokkeerd is, en de exacte dossierlink.
Geen inhoudelijke PASS zonder concrete delta's/beelden. “UI-test mist SDL2”
betekent omgevingsblokkade: herstel dependency via bestaande builddocumentatie
als toegestaan, of draag de run over aan de uitgeruste omgeving; niet als
spelbug en niet als geslaagd presenteren.

Als bewijs onvolledig is, benoem ontbrekende velden/bestanden expliciet en
voer een gerichte her-test uit. Niet opnieuw alleen een review van het plan
opleveren. Automatische checks en fysieke eigenaarsverklaringen krijgen elk
hun eigen bewijslabel.
