# Openstaand — concrete overdracht aan de andere AI

Stand 20 november 2026. **Eerst afronden: [hostafrondings-PR #94](https://github.com/YoshKoz/ro-miyoo/pull/94)**, head `96b9e937a86812e4ba1ea3a92c721f7c06b2ebf2`. Deze is bewust draft/review; niet ongecontroleerd mergen. Kaarten/BOARD in die PR beschrijven de nieuwe kandidaat en worden na merge leidend. Main bij de start: `e1c4611898fe90002f11e29f245d39fa434d8376`. Reservering en aanvullingen: [issue #92](https://github.com/YoshKoz/ro-miyoo/issues/92).

## Startprocedure

1. Lees actuele `docs/SAMENWERKING.md` op main, daarna deze overdracht, AGENTS.md en de open PR/kaarten. Controleer remote heads en claims; een oude lokale/chatstand is onvoldoende.
2. Gebruik een nieuwe eigen checkout/worktree op de PR-head. De primaire `/home/g14-user1/projects/ro-miyoo` en oorspronkelijke Windowsrepo zijn bewust niet gesynchroniseerd of veranderd. Geen blind pull/reset/clean in een vieze checkout. Nieuwe taak eerst zichtbaar claimen en exacte bestanden reserveren in issue/kaart; één actieve implementatie per AI.
3. Werk eerst de hieronder genoemde eindreview af. Pas na daadwerkelijke merge gaan nieuwe kaarten van review naar Done, met mergeverwijzing en gegenereerde BOARD.md.

## Huidige PR: wat klopt en wat nog moet

PR #88/#90/#91 zijn gemerged; QA-018..028 zijn afgerond. De overdrachts-PR bevat CBT-009/CNT-010-hostbewijs, QA-029-fontfallback, QA-030-screenshotfix, negen echte QA-003-hostgezichtspunten en UI-031-jobbonusweergave. Die nieuwe kaarten staan review.

**45 gerichte testuitvoeringen vóór de laatste UI-wijziging PASS. Na UI-031: GCC/Clang standaard -Werror PASS, UI 24/24 (alle oorspronkelijke 17 behouden). Volledige SDL/hostcheck/content/shops/golden ronde ná die laatste wijziging is NOT RUN op verzoek snel over te dragen.** Dossier `playtest-results/2026-11-20-host-closeout/` bevat ruwe logs, test- en bronhashes per moment en oorspronkelijke mislukte pogingen. Deze standen niet verwisselen.

Herhaal op de exacte gepubliceerde PR-head (in eigen werkmap):

```sh
CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test
CC=gcc bash tools/hostcheck.sh
CC=clang bash tools/hostcheck.sh
python3 -O tools/test_shot_transition.py
python3 tools/board.py check
```

Gebruik bestaande dependencies. De bestaande geïsoleerde testomgeving staat op deze WSL-host onder `/home/g14-user1/pr81-pr82-test-tools/` (venv met NumPy/Pillow en private ShellCheck). Installeer/download niet automatisch iets nieuws. Testlogs vermelden de gebruikte PATH/LD_LIBRARY_PATH. De bronchecks waren read-only en zonder netwerk; build/assets/testoutputs waren apart schrijfbaar.

Voor echte content: `python3 tools/check_local_client_inputs.py`; 77 betekent ontbrekende invoer, geen PASS. Bestaande private pack: `/home/g14-user1/pr81-pr82-local-client-inputs`. Stager plant standaard alleen: `python3 tools/stage_local_client_inputs.py --source /pad/naar/pack`; alleen expliciet `--apply` kopieert geverifieerde ontbrekende bestanden zonder overschrijven. Geen Git-add van clientinputs.

Voor de bestaande golden-font is de reeds aanwezige `data/raw/fonts/malgun.ttf` bruikbaar via `FONT="$PWD/data/raw/fonts/malgun.ttf" bash build.sh assets`; dit vereist geen nieuwe fontTools/uv-installatie. Daarna `bash build.sh content`, `bash build.sh shops` en `bash build.sh ui`. Zonder subsetter kiest de nieuwe offlinefallback hier DejaVu Sans: dat kan fontgevoelige goldens veranderen. Geen baselines blind verversen. Geen persoonlijke saves gebruiken. Bij echte fout: bronoorzaak en oorspronkelijke exitcode bewaren.

Controleer Status op Swordman JLv50: basiswaarden 10 met STR +7, AGI +2, VIT +4, INT +0, DEX +3, LUK +2; kostenknop moet vrij blijven. Novice-opmaak is bij nulbonussen behouden. Bekijk zo nodig echte UI-frames. Voor QA-003: negen vaste bronposities, helper `viewpoint.c`, echte logs en beeldhashes staan in het dossier; lokale private frames zijn op deze host onder `/home/g14-user1/remaining-work-validation/build/visual/`. Niet naar Git uploaden. De screenshotfix is op synthetische content pixelgelijk aan een onafhankelijk volledig ingelopen referentie. Gewone realtimefades moeten blijven werken.

Na green en eigen diffreview: PR uit draft halen, mergen, nieuwe reviewkaarten met mergeverwijzing Done maken, BOARD regenereren en dit document bijwerken. Sluit #92 pas bij echte afronding. De 8–12-pakketteninschatting ging over een stabiele eerste Miyoo-versie van de huidige slice; dat is geen garantie of resttelling van een complete RO-port.

## Daarna: concrete uitvoerbare volgorde

| Kaart/werk | Volgende uitvoerder en actie | Bestanden / acceptatie |
|---|---|---|
| PIPE-032 / WP-B01 | Andere AI: na bovenstaande merge zichtbaar claimen. **Nog niet gestart** wegens Yoshi's vertrekverzoek. | tools/ro_db.py, eventueel tools/ro_assets.sh, nieuw test_ro_db_pipeline.py. Scanner daadwerkelijk koppelen; ID/hoeveelheden afstemmen; expliciete vier-mob-catalogusfallback alleen bij afwezige NPC-scripts; inconsistentie weigeren. Eerst synthetische multi-map/fallback/mismatchtests. Bestaande systeem-PyYAML is aanwezig. Geen verzonnen world-spawns. |
| VIS-033 / WP-B09 | Track B-AI met eigen clientmodelinputs: bekende enkelvoudige billboardbeperking bij gedraaide camera onderzoeken. | tools/ro_decor.py, engine/render.c, test_content/decor-tests. Acht hoeken vergelijken, bedoelde dithering/ruimtebuitenrand onderscheiden van fouten. Geen objectvolledigheid uit positieve tellers. |
| WP-B06/WP-B07 | Track B-AI met eigen class/headgear/dropinputs; eerst scoped kaarten/reserveringen toevoegen. | ro_assets.sh, render.h/c, relevante UI-tests. Class-sprites, headgearlaag en grond-drops zijn geen afgeronde gamefeature; fallback + synthetische tests en echte private assetvalidatie nodig. |
| CNT-011 / WP-B10 | Track B-AI: expliciet tweede regio kiezen en eigen clientinputs plus pinned rAthena verifiëren. | ro_assets.sh/ro_db.py/BUILD.md, content/travel-tests. Beide richtingen, collisions, mobs/NPCs en herhaald reizen. De 14 bestaande kaarten zijn getest; dat bewijst geen tweede regio. |
| QA-001 | AI op benoemde LAN-/Miyoo-host zodra apparaatfase hervat: preflight, dan shops. | docs/device-harness-hardening.md, execute-shop-yaw-results.md. S01–S07 echte zeny/item/stackwaarden; hostshop-PASS is geen device-PASS. |
| QA-002 / ENG-012 | Dezelfde apparaat-AI: actuele binaryhash, 3 maps × 8 hoeken, framevensters en piekgeheugen meten. | Zelfde harness; correcte Mini-backend bewijzen; >=30 fps per venster en <48 MiB toetsen. Oude veldmeting uit 2026-11-15 is geen huidige volledige ronde. |
| DEV-004/005/006 | Yoshi speelt zelf: vechten, opslaan/quit/herstart vergelijken, vijf Onion-cycli. AI kan package/dossier voorbereiden. | packaging/PLAYTEST.md en docs/physical-closeout.md. Geen AI- of hostresultaat als lichamelijke waarneming. Eerder bevestigde audio niet opnieuw onnodig opvragen. |
| Windows-savevraag #84 | AI met oorspronkelijke Windows/MSYS2-compiler/runtime: dezelfde baseline/PR-bron vergelijken. | Schone eigen mappen; eerste errno/CRT vastleggen. UCRT rename EEXIST is een aanwijzing, niet bewezen verklaring van alle 26 oorspronkelijke fouten. Pas na reproductie een aparte Track A-savefix reserveren; bestaande save nooit vooraf verwijderen. |
| GitHub Actions | AI/eigenaar met beschikbaar runnerbudget: relevante workflows op actuele head opnieuw laten draaien. | Actions-budget is runnergebruik, geen AI-tokens. Geen billingwijziging/checkbypass; lokale PASS en ontbrekende CI afzonderlijk melden. |

Apparaatwerk was uitgesteld tot de grote softwarematig geteste build. Deze sessie heeft geen nieuwe SSH-/device-/ARM-runs gestart. Gebruik op de daarvoor aangewezen host eerst de begrensde commando's uit docs/device-harness-hardening.md: preflight → shops → expanded, met absolute package en echte executor-session. Geen killall, blinde retrylus of persoonlijke saves herstellen. De huidige WSL-host heeft geen aangetroffen Miyoo crosscompiler; niets geïnstalleerd.

## Samenwerken zonder overlap

Codex start na deze versnelde overdracht geen vervolgimplementatie. De opvolger neemt de PR-review zichtbaar over in #92. Claim daarna één kaart tegelijk met concrete AI/sessie, basis/head, eigen branch/werkmap, exacte bestanden en tests. Gedeelde docs/BOARD/CHANGELOG hebben één integrator; een andere AI levert voorstellen. Laat apparaatwerk en niet-overlappende software alleen parallel lopen na zichtbare reservering. Publiceer per pakket PASS/FAIL/BLOCKED/NOT RUN met werkelijke logs; werk deze overdracht bij na een relevante merge.

## Nieuwe maar nog ongevalideerde Windowsmelding in issue #93

[Issue #93](https://github.com/YoshKoz/ro-miyoo/issues/93) meldt een latere MSYS2 UCRT64 GCC16.2-reproductie met 26 identieke fouten en errno17. Deze sessie heeft de onderliggende raw logs daarvan niet gecontroleerd. De Windows-opvolger moet eerst dat nieuwe bewijs opvragen/opzoeken en commit/CRT/testaantallen/errno controleren; herhaal geen al voldoende gedocumenteerde proef onnodig. Een Qwen-samenvatting alleen is geen bewezen rootcause van alle 26 fouten. Leg na validatie de actuele conclusie vast in #84 en reserveer een eventuele veilige Track A-fix. De voorstellen in #93 om QA-019 opnieuw te starten en PR #86 opnieuw te reviewen zijn achterhaald: #86/#88/#90/#91 zijn al gemerged. Deze overdracht en PR #94 zijn actueler.
