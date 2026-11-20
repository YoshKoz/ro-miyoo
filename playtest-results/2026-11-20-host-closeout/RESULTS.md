# Hostafronding en versnelde overdracht — 20 november 2026

Reservering issue #92. Basis-main e1c4611898fe90002f11e29f245d39fa434d8376. Yoshi vroeg vervolgens snel te stoppen, alles te pushen en de resterende afronding over te dragen. Deze kandidaat blijft daarom in review; nieuwe kaarten worden niet vooraf Done.

## Werkelijk uitgevoerd

- 45 gerichte uitvoeringen PASS vóór de laatste UI-031-wijziging: private-runtimechecker 19/19 via read-only mounts; offline assets/default en expliciete FONT; GCC/Clang standaard -Werror, content 199/199, shops en directe hostcheck; Python normale/-O harness-/bord-/inputtests; nieuwe screenshotregressies; negen vaste echte hostbeelden. De tests delen suites en zijn geen optelbare unieke spelchecks.
- CBT-009: nieuwe standaardtest voor alle 21 jobs, 504 grenscombinaties, 3.087 controles, inclusief 0/99 stats, 1/99 base levels, job-eindpunten, buffs, HP/SP en statpuntengrenzen. GCC/Clang ASan/UBSan ondersteund en gebruikt door build.sh test. Leakdetectie staat in deze geïsoleerde omgeving uit; dit is geen leak-PASS.
- CNT-010: bestaande Novice→Swordman→Knight-soak, jobgrenzen, bevestiging/weigering, skillbehoud en save/reload opnieuw uitgevoerd. Skills worden automatisch uit job/joblevel afgeleid; een vrij te verdelen skillboom, alle class-art en volledige wereld/NPC-inrichting zijn aparte scope.
- QA-029: offline assets faalde oorspronkelijk met uv ontbreekt (127). De build kiest nu bestaande Python/fontTools of uv; anders een aanwezige systeemfont via distributiepaden/fontconfig. Hier DejaVu Sans, expliciet gelogd; FONT blijft override. Geen installatie/download. Target-font/visuele apparaatacceptatie niet afgeleid uit deze fallback.
- QA-030: --shot legde de real-time mapfade vast. Alleen de shotroute voltooit nu expliciet de rendertransitie. Onafhankelijk: oude code met stilstaande klok zwart; oude code met verstreken klok zichtbaar; fix met stilstaande klok pixelgelijk aan verstreken referentie. Blijvende tests bewaken stilbeeld-klokonafhankelijkheid én behoud van de normale eerste-framefade. Beide compilers via hostcheck en Python -O PASS.
- QA-003: drie vaste gezichtspunten per kaart (prontera, prt_fild08, prt_in), werkelijk bekeken; na screenshotfix alle negen herhaald. Beelden blijven lokaal onder build/visual, alleen hashes/posities/logs gepubliceerd. Geen objectvolledigheid over de hele kaart of apparaatkwaliteit geclaimd. De bestaande beperking van enkelvoudige gebouwbillboards bij camera-rotatie blijft VIS-033/WP-B09.
- UI-031: Status toont basisstat (+jobbonus), verplaatst de statkosten als er een bonus staat en behoudt Novice-opmaak bij nulbonussen. Ontbrekende weergave eerst RED, daarna 24/24 checks (alle bestaande 17 behouden). **Na deze laatste wijziging beide strikte standaardsuites opnieuw PASS.**

## Nog niet uitgevoerd op de allerlaatste UI-tree

De volledige SDL/hostcheck/content/shops/visuele/golden ronde na UI-031 is NOT RUN wegens het expliciete snelle-overdrachtsverzoek. De 45-run-collectie hoort bij de bron vóór UI-031, niet bij een ongemerkt identieke volledige eindtree. after-ui-executions.json bevat het exacte aanvullende bewijs. De opvolger moet de volledige relevante ronde op de gepubliceerde PR-head herhalen vóór Ready/merge. Geen golden-baselines blind verversen; juiste lokale font gebruiken. Nieuwe kaarten blijven review.

## Historisch versus huidig

PR #88/#90/#91 zijn werkelijk gemerged; QA-018..028 mogen daarom Done. #40/#42/#44 zijn eveneens al gemerged. De oude checkout-bump is geen open PR: originele CI lint/test/copilot-setup-steps waren success. QA-013 heeft historisch S05-RED/fixbewijs en actuele normale/-O parser/harnesstests; dit bewijst geen apparaatshops. ENG-012 blijft open voor actuele apparaat-/geheugenacceptatie.

## Bewijs en beperkingen

Executions bevatten argv/cwd/env/tijden/exitcodes/logpaden. Eerdere echte fontfouten en foutieve proefopzetten (integer-cooldown eerst als float behandeld, verkeerd fixture-mapnaam) zijn apart bewaard; die opzetfouten zijn geen game-regressies. De bronnen vóór UI-031 staan apart gehasht, zodat de 45-run-claim controleerbaar blijft. Geen Windows/MSYS2-, GitHub-Actions-, ARM- of fysieke Miyoo-PASS. Geen persoonlijke saves/clientbytes in deze PR, geen primaire checkout/modelconfig gewijzigd.
