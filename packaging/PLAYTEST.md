# RO Miyoo — kaart voor Yoshi (build @VERSION@)

Je AI maakt een **aparte test-app met wegwerpspeler**, controleert de
build en geeft je één stap tegelijk. Je gewone spel en saves blijven bewaard.
Zonder huidige gecontroleerde ARM-package: nog niet starten.

## Assetversie en overdracht

Vul vóór elke echte-contenttest de exacte identiteit in:

```text
assetSetId / revision:
assets.lock.json SHA-256:
source commit:
package asset-set ID:
```

Verifieer de lock op de buildhost én op de machine die het pakket ontvangt.
Gebruik alleen een nieuw destination directory voor synchronisatie; vergelijk
alle checksums en vereiste bestanden voordat je het pakket selecteert. Een
ontbrekende lock, afwijkende versie, incomplete set of hash mismatch betekent
**BLOCKED**: start de test niet en overschrijf geen bestaande bestanden.
Synthetische tests mogen zonder echte assetset draaien, maar bewijzen geen
echte-contentkwaliteit. Zie [asset workflow](../docs/asset-workflow.md) en
[recovery](../docs/asset-recovery.md).

Zeg wat je werkelijk ziet/hoort/doet. Als iets niet getest is, blijft het
NIET GEDAAN. Bij een fout: zeg welke handeling, plek en ongeveer welk moment.
De AI bewaart na iedere afsluiting de oorspronkelijke logs, ook bij fouten.

## Knoppen

| Knop | Actie |
|---|---|
| D-pad | Lopen |
| A | Dichtstbijzijnde monster aanvallen; vasthouden blijft aanvallen |
| X | Class-skill/Bash; kosten verschillen per skill/niveau, de AI geeft de huidige verwachting |
| B | Bij een NPC: interactie/winkel; anders potion drinken |
| L/R | Camera één stap draaien (45 graden) |
| START/MENU | Menu; links/rechts tussen tabs, A kiezen, B sluiten |
| SELECT | Opslaan en afsluiten naar Onion |

Winkel: links/rechts Kopen/Verkopen, op/neer artikel, A één stuk, B sluiten.
In menu/winkel staat het spel stil. Openen/sluiten mag niet per ongeluk een
item kopen, opdrinken of een baanwissel bevestigen.

## Eerste ronde, ongeveer 15–20 minuten

| Stap | Wat jij doet | Wat de AI noteert |
|---|---|---|
| P01 | Maak een speler; loop alle richtingen en probeer de knoppen in de juiste situatie. | Werkt alles direct? Echt beeld, leesbare HUD, goede oriëntatie? |
| P02 | Volg samen de route naar het veld, terug, naar de Tool Dealer en terug. | Juiste deur/plek, geen vastlopen of heen-en-weerflitsen, muziek/decor/zichtbaarheid. |
| P03 | Vecht en loop in het veld met de gevechtstestspeler, circa 150 seconden. Houd A vast, gebruik X, pak drops. | Hoeveel monsters werkelijk in beeld? Haperingen met tijdstip, gemeten snelheid/geheugen, ontbrekende geluiden. |
| P04 | Gewonde winkeltestspeler: koop 2 Red Potions, drink 1, verkoop 1, verhoog STR één keer. | Geld/items/HP/stats vóór en na **elke** actie. Gebruik de huidige prijzen en puntkosten, geen vaste bedragen. |
| P05 | Sta veilig stil, sla op met SELECT, start opnieuw en vergelijk vóór je loopt. | Zelfde plek, voortgang, geld, items, stats en uitrusting? Onion goed terug? |
| P06 | Loop, vecht en open menu na herladen; sluit weer met SELECT. Samen minstens vijf start/afsluitcycli. | Iedere keer terug naar Onion of precieze fout. Bestaande luisterbevestiging niet onnodig herhalen. |

De AI gebruikt de route van **deze** kandidaat; ga niet op vaste looptijden
of “alle deuren naar prt_in zijn hetzelfde” af. Vertel als een gebouw of boom
je speler verbergt. Een gemaakte testspeler bewijst niet dat normale
levelvoortgang/balans al getest is.

Daarna, met aparte wegwerpspelers: baanwissel bevestigen/annuleren,
uitrusting uit/aan, opslag, dood/respawn, fout savebestand en een duurtest.
De camera-/geheugenmeting over drie kaarten en acht hoeken doet de aangewezen
apparaat-AI apart. De eerste ronde bewijst die tests niet.

## Als iets misgaat

Stop, noteer handeling/plek/tijd; geen persoonlijke save verwijderen of
herstellen, geen eindeloos herstarten. De launcher bewaart genummerde
log/tracebestanden; je AI kopieert ze **na iedere exit vóór de volgende start**.
Na afloop leest zij jouw uitslagen terug en publiceert een controleerbare
GitHub-resultaten-PR, inclusief fouten en wat nog openstaat. Foto/clip alleen
van het spel en alleen publiceren met jouw toestemming.
