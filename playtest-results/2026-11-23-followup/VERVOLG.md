# RO Miyoo — vervolg op drie sporen

Gelezen main `0634a05413d79e7f2c83c50fc5e7be3aad8df490`,
tree `ea1229e2f13f400940e2a02d458e279c4f57477f`.

## QA-036

[PR #114](https://github.com/YoshKoz/ro-miyoo/pull/114) staat open, zonder
mergeconflicten en zonder ingediende review bij deze controle. De SDK-verificatie,
36 playtestkit-tests en bordvalidatie voor 40 kaarten zijn geslaagd.
Zie [commando's en uitvoer](qa036-voorbereiding.log).

Voor de pakketbinding hoort bij één schone kandidaat een pakket met
goedgekeurde inputs, volledige broncommit en tree, binary- en ZIP-checksums,
SDK-identiteit, ELF- en library-closurebewijs, en een privé-testkit die exact
daartegen is gebonden. De kit-tests draaien op testfixtures. Een volledige
speelbare pakketbinding en fysieke Miyoo-controles blijven NOT RUN. Oud
fysiek bewijs blijft aan `b48be28` gekoppeld.

## ART-037, ART-038 en ART-039

In de geraadpleegde lokale QA-036- en VIS-033-werkmappen zijn geen losse
SPR/ACT-paren aangetroffen. Beschikbaarheid en toestemming voor de
benodigde productiebronnen zijn daarmee niet geverifieerd.

| Kaart | Benodigde input | Eerste inhoudelijke verificatie |
| --- | --- | --- |
| ART-037 | Eigen of toegestane body- en animatiebronnen voor Novice, Swordman en Knight, met paletten en hoofdankers. | Koppel elke job aan een complete bronset en controleer idle, lopen en aanvallen in acht richtingen, in preview en spel. |
| ART-038 | Eigen of toegestane grondart per item-ID, met Apple als eerste controle uit de playtest. | Controleer grondanker, oppakken, overlap en fallback bij ontbrekende art. |
| ART-039 | Eigen of toegestane Hat-, Cap- en Helm-bronnen met viewmapping en bevestigingspunten. | Controleer laagvolgorde, uitrusten/afdoen en save/reload met de ART-037-lichamen. |

Per bronset zijn herkomst, toestemming, stabiele ID, bronbestanden en
checksums nodig. De werkvolgorde blijft QA-036 → ART-037 → ART-038 → ART-039
→ QA-040. Dit is de intake. Er is geen nieuwe art-implementatie geclaimd.

## CNT-011 — voorstel voor een eigen tweede regio

**Werknaam IJzerbeek.** Een handelsnederzetting aan een bergstroom, een
buitenroute langs oude waterwerken en een mijn met een rondgang en korte
terugweg. Dit is een ontwerpvoorstel. De kaartbronnen moeten nog worden
gemaakt of geverifieerd.

| Kaart-ID | Functie | Eerste speelbare inhoud |
| --- | --- | --- |
| `ijzerbeek_dorp` | Veilige aankomst en terugkeer | Handelaar, herbergier en opzichter. Koop benodigdheden en neem de opdracht voor de waterwerken aan. |
| `ijzerbeek_dal` | Buitenroute tussen dorp en mijn | Twee herkenbare vijandtypes, een brug als oriëntatiepunt en een terugweg naar het dorp. |
| `ijzerbeek_mijn` | Eerste kerker | Eén sterkere tegenstander bewaakt een kapotte sluis. Verzamel het onderdeel, open de korte terugweg en lever de opdracht in. |

Voor de aansluiting eerst een vrije uitgang in de huidige regio aanwijzen
en controleren op overlap met bestaande warps. Ontwerp de opdracht met
drie toestanden: beschikbaar, actief en afgerond. Hanteer NPC-, item- en
monster-ID's die niet conflicteren met bestaande data. Leg per kaart
bronherkomst, collision, spawns, uitgangen en audio/fallback vast.

**Acceptatie voor CNT-011**

1. Controleer dat alle uitgangen naar bestaande kaarten en beloopbare
   aankomstcellen verwijzen. Test de volledige route in beide richtingen.
2. Speel automatisch de route dorp → dal → mijn → dorp door. Controleer
   monsters, drops, NPC-interacties, eenmalige beloning en save/reload.
3. Herhaal kaartwissels met dezelfde binary en assetset. Leg na opwarming
   piekgeheugen en de trend vast. Miyoo-metingen blijven afzonderlijk.
4. Houd de huidige 14 kaarten in de regressieronde en maak een expliciet
   regioprofiel. Verifieer vóór implementatie de invoer en reserveer de
   concrete Track B-bestanden via de projectafspraken.

Dit voorstel wijzigt geen kaartstatus. CNT-011 blijft geblokkeerd op de
vastgelegde regiokeuze, geverifieerde inputs en een bevestigde reservering.
