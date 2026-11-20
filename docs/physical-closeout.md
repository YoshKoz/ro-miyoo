# Fysieke playtest: criteria, bewijs en aftekenen

Uitvoering: [PLAYTEST-AI.md](PLAYTEST-AI.md). Korte kaart voor Yoshi:
[packaging/PLAYTEST.md](../packaging/PLAYTEST.md). Begin bij actuele
[SAMENWERKING.md](SAMENWERKING.md); één aangewezen apparaat-AI, één fysieke
tester. Gebruik één **huidige benoemde ARM-build/package**, niet automatisch
de historische `3caeda0`. Andere binary/assets = ander dossier.

## P01–P06 zijn fysieke waarnemingen

| ID | Acceptatie en minimaal bewijs |
|---|---|
| P01 | Alle richtingen/knoppen in passende situatie, A vasthouden; echte sprites versus fallback, HUD/oriëntatie/leesbaarheid. Yoshi bevestigt effect, inputgevoel en werkelijk beeld. |
| P02 | Stad → veld → stad → juiste Tool Dealer → stad. Kaart/cellen/tracevolgorde, juiste shopbeeld, geen warp-bounce/vastlopen, zichtbaarheid en werkelijk gehoorde muziek. Route uit actuele assets; geen vaste looptijden. |
| P03 | ≥120 s actief lopen/combat met meerdere werkelijk zichtbare monsters, Bash/loot/bomen. Plan 150 s voor warm-up en ≥120 s meetvensters. Ruwe perf/prof, fasegrenzen, zichtbare belasting en haperingtijden; hit/Bash/death-audio waar nog onbewezen. Actieve 10 s-vensters ≥30 fps, gemeten HWM <48 MiB; uitschieters apart rapporteren. |
| P04 | Koop 2/use 1/sell 1/STR +1, pauze en annuleren. Exacte zeny/item-ID/count/HP/stats/vrije punten voor/na elke actie, werkelijke prijzen en STR-kosten; geen extra regen/actie verbergen. Snapshotdelta + Yoshi/tracebevestiging van oorzaak. |
| P05 | SELECT, Onion, herstart en **vóór beweging** vergelijken. Map/exacte positie, base/jobprogressie, geld, inventory/storage, zes stats/punten, equipment/refine/cards/paletten/respawn. HP/SP en wereld/timers apart. Onverwachte afwijking is geen PASS. |
| P06 | Na reload opnieuw lopen/combat/menu/SELECT; minstens vijf unieke start/exitcycli. Per cyclus fysieke terugkeer naar Onion/foutmodus + ruwe log/trace. Eerder gedekte audio niet opnieuw vragen. |

Een AI kan geen fysieke knopdruk of hoorbaar geluid bevestigen. Een
procesnaam, SSH-toets, screenshot of exitcode vervangt dat niet. Behoud FAIL,
BLOCKED en NOT RUN; bevestig onduidelijke antwoorden met Yoshi. Bij een fout
blijft het oorspronkelijke dossier staan en krijgt een fix een eigen claim,
nieuwe build en hertest. Geen automatische sluiting van milestones.

## Bewijsworkflow voor nieuwe rondes

Gebruik `tools/playtest_kit.py`: private kit/wegwerpsaves/routes → echte
ARM-binding → begin vóór start → capture na iedere exit → read-only
snapshots/vergelijkingen → result.json → allowlisted export → verify-public.
Zie PLAYTEST-AI voor exacte commando's en GitHub-procedure. Ruwe log/trace
worden nooit herschreven; savebytes/assets blijven privé. Alleen afzonderlijk
door Yoshi goedgekeurde spelbeelden mogen mee.

De mechanische checker controleert hash/build/sessie, native-traces,
fasevensters, performance, vijf cycli met fysieke bevestiging, numerieke
transactie-/reloadstate en ontbrekende observaties. Exit 0 is **READY FOR HUMAN
REVIEW**, geen bewezen fysieke waarheid. Exit 1 FAIL/ongeldig, 77
BLOCKED/onvolledig. De AI/reviewer leest ook de ruwe gegevens, receipt en
Yoshi's waarnemingen; checksums zijn niet ondertekend.

Een volledige basisronde sluit niet alle kaarten: QA-001 shops, de volledige
24-hoekmatrix QA-002/ENG-012, QA-003 beelden, DEV-005's corrupte-save-apparaatgeval,
verdere jobs/assets/regio en de duurtest hebben eigen criteria. Rapporteer ze
apart; een fixture is geen normale gameplayprogressie.

## Oude dossiers blijven leesbaar

`tools/check_physical_evidence.py` blijft de structurele checker voor de
**oude** losse result.json met `build`, P01–P06 en relatieve evidencepaden.
Zijn exit 0 betekent alleen zes uitgevoerde/fysiek bevestigde regels en
niet-lege bestanden; **ook een complete functionele FAIL kan exit 0 geven**.
Gebruik die checker niet om een nieuwe kit goed te keuren. Oude M-nummers en
old-buildresultaten worden niet achteraf omgeschreven; de mapping staat in
PLAYTEST-AI. Nieuwe schema's en sessies zijn gescheiden van het historische
bewijs.
