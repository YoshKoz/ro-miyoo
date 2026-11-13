# Uitgebreide integratieronde: volledige huidige startregio

## Opdracht en autorisatie

Jaap vraagt op 13 november 2026 grotere, uitgebreidere tests en sneller
doorlopen van hetzelfde stappenplan. Dit is een verbreding van fase B,
geen nieuwe productroadmap en geen verklaring dat eerdere tests foutloos zijn.
Deze opdracht vervangt het wachten op afzonderlijke toestemming voor elke
normale test in deze ronde. Geen nieuwe gameplayfeatures in deze testbatch.

Gedeelde status en rollen:
[issue #31](https://github.com/YoshKoz/ro-miyoo/issues/31).
Bestaand bewijs blijft in
[PR #32](https://github.com/YoshKoz/ro-miyoo/pull/32).
Claude Code op YoshKoz' laptop is de enige apparaatuitvoerder.
Perplexity doet voorbereiding, hosttests, fixes en bewijsreview, nooit SSH
of device-uitvoering. Geen merge door Perplexity.

## Eén batch, met checkpoints

Voer de onderstaande blokken sequentieel uit zonder op een reactie van Jaap
te wachten na ieder blok. Publiceer na elk blok een checkpoint. Perplexity
reviewt tussentijds zonder gelijktijdig apparaatwerk te starten.
Verschillende hosttests mogen tegelijk; apparaatwerk nooit parallel.

Maximaal 90 minuten daadwerkelijke apparaatbezetting voor de eerste batch.
Dat is een budget, geen belofte dat alles binnen die tijd voltooid is.
Verdeel dit over route/interacties, cameramatrix en de duurtest; reserveer
30 minuten voor de duurtest als de veiligheidsvoorwaarden dat toelaten.
Bij het budgeteinde: bestaande poging gecontroleerd afronden, bewijs
publiceren en resterende cases NOT RUN melden; geen onbeheerde voortzetting.
Voorbereiding en bewijsreview op de host vallen buiten dit devicebudget.

Gebruik één geverifieerde kandidaat per vergelijkbare meetset, met commit,
volledige binary-hash, library- en assetmanifest, launcher, CPU-policy en
fixtures. Een wijziging krijgt een nieuwe kandidaatidentiteit; resultaten
van verschillende kandidaten niet stil samenvoegen.

## Veiligheid en uitvoerbaarheid vóór de batch

- Controleer dat concurrerende launchers en hun autostart uit blijven.
  Verkrijg de gedeelde device-lock atomair, met sessie/eigenaar/tijd/PID.
  Bewijs apparaat-idle vóór en na de ronde. Geen oud lock blind wissen.
- Maak gecontroleerde backups. Alleen benoemde synthetische test-saves en
  unieke logs; nooit persoonlijke saves overschrijven of publiceren.
- Controleer op de host de gebruikte launcher: exitstatus van het spel
  expliciet bewaren, geen PASS afleiden van een geslaagde `tail` of `ps`.
  Bij INT/TERM eerst uitsluitend het eigen kind netjes beëindigen en erop
  wachten; lock pas vrijgeven als dat kind werkelijk gestopt is.
  Bewijs dit met een host-dummy bij normaal einde, foutstatus en afbreken.
  Controleer PID-eigenaarschap; geen brede `pidof`/kill als eigendomsbewijs.
- Reden voor die controle: de op PR #32 aangeleverde `shoprun.sh` gebruikt
  `trap "rmdir ..." EXIT INT TERM`, een losse `wait` en eindigt met
  logpresentatie. Controleer/fix dus signaalcleanup en exitdoorgifte vóór
  hergebruik; dat script op zichzelf bewijst geen veilige abort of game-rc.
- Geen reboot, audioherstel-experiment, brede kills, risicovol herstel of
  onbekende services wijzigen zonder apart eigenaarakkoord.
  Audio blijft een afzonderlijk incident; veilige onafhankelijke tests
  mogen zonder audio doorgaan, maar krijgen geen audio-PASS.
- Stop apparaatwerk direct bij concurrerende activiteit, savebeschadiging,
  crash, onverwachte shutdown of mislukte cleanup. Stel bewijs veilig.
  Geen automatische crash-retrylus. Ga alleen met onafhankelijke hostcases
  door; eigenaar betrekken waar herstel vereist is.

## Blok: doorlopende spelersroute

Start vanuit een benoemde synthetische save in Prontera. Gebruik echte
game-input, inclusief software-injectie als die werkt; label dat eerlijk.
Tijdens de route geen teleports, statepatches of vervanging van de save.

| Case | Actie | Te bewijzen |
|---|---|---|
| R01 | Prontera naar prt_fild08 en terug | Beide echte warps, positie en mapidentiteit; geen vastlopen. |
| R02 | Stad naar Tool Dealer in prt_in en terug | Bereikbare winkelroute, juiste NPC en terugweg. Fixture vervangt dit niet. |
| R03 | Vechten, schade krijgen, monster verslaan, drop oppakken | HP, monsterstatus, item en EXP vóór/na; formule of RNG begrenzen waar nodig. |
| R04 | Naar winkel, twee Red Potions kopen, gewond één gebruiken, één verkopen | Eén doorlopende economie-/inventaris-/HP-keten met actuele prijs en exacte deltas. |
| R05 | Items/status openen, sluiten, shop wisselen en annuleren | Geen ongewenste koop/use/attack door dezelfde toets; geen onbedoelde herhaling. |
| R06 | Opslaan, schoon afsluiten, herstarten, route voortzetten | Relevante ondersteunde savevelden identiek en wereld bruikbaar. |

Registreer per overgang vóór/na-staat, inputpad, tijdstip en log/frame.
Werkelijke blokkade maximaal tien minuten onderzoeken tijdens deze batch;
daarna route als FAIL/BLOCKED rapporteren en onafhankelijke blokken vervolgen.
Een synthetische start naast een NPC mag de losse interactiecases deblokkeren,
maar maakt R02/R04 niet alsnog end-to-end geslaagd.

## Blok: 24 kaart/camera-combinaties en visuele dekking

Test Prontera, prt_fild08 en prt_in elk met yaw 0 tot en met 7.
Per combinatie minimaal 60 seconden actieve meting na apart gelabelde
warm-up; bestaande geldige metingen op exact dezelfde kandidaat/content
mogen worden hergebruikt, met verwijzing en expliciete bewijsgrens.
Niet alle acht veldhoeken blind opnieuw uitvoeren omdat de batch groter is.

Bewaar alle 10-secondenvensters, niet alleen een gemiddeld fps-getal:
fps, worst frame, tick/draw/ground/copy/present, busy_max, RSS en HWM.
Doel blijft >=30 fps per actief venster en <48 MiB proces-RSS.
Laadpieken apart; HWM is levensduurpiek, niet intervalgemiddelde.

Kies vooraf minimaal vier verschillende kijkpunten per kaart, verspreid
over bereikbare sectoren. Verdeel die over de cameracases; de 24 cases
bewijzen niet automatisch ieder kijkpunt vanuit iedere hoek.
Maak een frame per kaart/hoek en extra frames waar nodig voor:

- Prontera: gebouwen, straatdecor/bankje indien bron aanwezig, NPC en warp.
- Veld: boomgroep, grond/texturen, monsters, route langs collisionrand.
- Interieur: Tool Dealer, vloer, wand/decor, deuropening/terugwarp.

Volg minimaal één relevant object per kaart volledig van bron naar
conversie, pakket, load en frame. Noteer schaal, plaatsing, collision en
occlusie. Afwezige/unsupported objecten worden defecten, geen stille PASS.
Label hostframes en deviceframes apart. Geen clientbronassets publiceren;
frames alleen delen via de reeds toegestane interne bewijsplek.

## Blok: langere gemengde regressie

Voer één 30-minutenrun uit met echte gemengde activiteit, niet alleen idle
op een druk veld. Herhaal begrensd de ondersteunde route/interacties met:

- Minimaal tien werkelijke mapovergangen verspreid over de drie kaarten.
- Minimaal tien koop/use/verkoopcycli met sluitende item-/geldboekhouding.
- Afwisseling lopen, combat, loot, menu's en camera-input waar ondersteund.
- Iedere vijf minuten checkpoint met staat, geheugen en meetvensters.

Test aanvullend vijf schone save/quit/relaunch-cycli met disposable saves.
Die launches zijn afzonderlijk van de ononderbroken 30-minutenrun.
Geen ongecontroleerde stresslus. Niet gerealiseerde minima eerlijk melden.
Laat de eerst gestarte fase eindigen en cleanup bevestigen vóór een volgende.

Vergelijk RSS op herhaalde gelijke checkpoints na warm-up, niet alleen bij
andere kaarten of groeiende inventaris. Rapporteer reeks en trend; claim
geen bewezen afwezig geheugenlek op basis van één piekwaarde.

## Bewijs, checkpoints en acceptatie

Gebruik één gekoppeld uitgebreid dossier onder
`playtest-results/<datum>-region-integration/<candidate>/`.
PR #32 blijft het eerdere baseline-dossier; verwijs ernaar in plaats van
logs te dupliceren. Een nieuwe resultaten-PR verwijst naar #31 met `Refs`,
niet `Closes`. Geen totaal-PASS zolang vereiste cases ontbreken.

Lever:

- `RESULTS.md`: kandidaat, omgeving, blokuitkomsten, bekende defecten,
  beperkingen, uitgevoerde aantallen en resterende stappen.
- `cases.csv`: case/map/yaw/fixture, verwacht/werkelijk, status en bewijs.
- `intervals.csv`: alle meetvensters met units en warm-upmarkering.
- `transactions.csv`: item-ID, prijs, zeny/count/HP/EXP vóór/na waar relevant.
- `coverage.csv`: kijkpunt/object, bron→frame-stappen, collision/occlusie.
- Ruwe logs, startcommando's, exitcodes, proces/lock/cleanupbewijs en frames.

CSV-regels hebben dezelfde kolomaantallen als hun header; quote kommas.
Automatiseer op de host controles van CSV-schema, vereiste 24 combinaties,
duur, ontbrekende meetvensters, grensoverschrijdingen en bewijsverwijzingen.
Ontbrekende velden/logs leveren MISSING/NOT RUN op, nooit impliciete PASS.
Het validatorresultaat bewijst niet dat frames visueel correct zijn.

Publiceer na ieder blok de beschikbare gegevens. Geef YoshKoz kort:
doel, gedaan, gemeten uitkomst, nog open, bewijs en volgende stap.
Perplexity controleert daarna de inhoud en vraagt alleen gerichte hertests.
Niet wachten met alles publiceren tot alle problemen opgelost zijn.

Bekende eerdere crashes blijven NOT REPRODUCED zolang oorzaak/fix ontbreekt.
Een mislukte route verhindert niet automatisch camera- of fixturetests;
veiligheidsproblemen blokkeren daarentegen al het nieuwe apparaatwerk.
Een groene batch is fase-B-bewijs, geen bewijs voor ongebouwde jobs/skills
of de volledige toekomstige wereld.

## Daarna hetzelfde productplan

Relevante fase-B-tekorten gericht oplossen, dan equipment, jobprogressie en
Novice → Swordsman → Knight; vervolgens herbruikbare skills, overige
afgesproken classes, wereld/interacties, balans en Miyoo-afwerking.
Geen nieuwe class-/wereldscope afleiden uit deze grotere testbatch.
