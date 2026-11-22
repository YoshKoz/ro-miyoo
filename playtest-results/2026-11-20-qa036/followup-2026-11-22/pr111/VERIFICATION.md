# Yoshi-01 — bewijsreview en controles op main

## Kandidaten

- **Fysieke sessie `yoshi-01`.** Het oorspronkelijke [verslag](https://github.com/YoshKoz/ro-miyoo/blob/136dae5/playtest-results/2026-11-20-device/b48be28/RESULTS.md) noemt build `b48be28`. Volledige broncommit, tree, binary-/pakket-SHA256, ruwe sessielogs, trace en perf/prof zijn niet opgenomen in het PR-dossier. De waarnemingen blijven aan deze sessie verbonden. Eigenaaracceptatie blijft PENDING.
- **Historische QA-036-integratie.** Basis `aee5021550eb31a5b0a98a07f78a97950a676fd4`, met PR #105 en #106, tree `2108fc0ccfacf6ce06d88b13280b0902f60241f3`. Het [werklog op main](https://github.com/YoshKoz/ro-miyoo/blob/86542d0/docs/worklog-qa036.md) bevat de resultaten, inclusief 191/199 contentchecks, 545/545 ARM/QEMU en de overgebleven gates. Het oorspronkelijke PR #111-werklog blijft terug te lezen in commit `b194d0f5b803cea07da224a52a38c3c7fa6522f9`.
- **Nieuwe geautomatiseerde controlebasis.** Main `4b20f6b4cc5d9a6a119540056806a506f807837b`, tree `0a31dc7e763400be504dec6fe5231ec84d6b7997`. PR #105 en #112 zijn hierin gemerged. PR #106 staat open en is geen onderdeel van deze controlebasis.

## Bestaand fysiek bewijs

| Controle | Build | Bestaande waarneming | Resterende controle |
| --- | --- | --- | --- |
| P01 karakter en bediening | `b48be28` | Karakterscherm geopend; vier richtingen, pauze en terugkeer naar Onion waargenomen. Sommige haarstijlen en haar-/lichaamskleur veranderden visueel niet; L/R voelde te grof. | Volledige karakter- en knopcontrole NOT RUN. |
| P02 route, decor en audio | `b48be28` | Zuidpoort heen en terug bereikt; muziekwissels gehoord. | Volledige route met trace, locaties en decorcontrole NOT RUN. |
| P03 veldgevecht | `b48be28` | Aanval, Bash-reactie, appel oppakken en potion gemeld. Geen zichtbare schadegetallen of Bash-animatie gemeld; gronddrop oogde effen bruin. | Gemeten Knight-veldtest en originele perf/prof NOT RUN. |
| P04 winkel | `b48be28` | Het oorspronkelijke verslag noemt geslaagde laptop-winkelchecks; de laptopbinary is niet geïdentificeerd. | Volledige fysieke koop/verkoop/STR- en statetest NOT RUN. |
| P05 save en reload | `b48be28` | Hetzelfde personage verscheen na herstart op de startplek. Exacte positie en savevelden zijn niet gemeten. | Veldvergelijking en corrupt-save-apparaatproef NOT RUN. |
| P06 Onion-cycli | `b48be28` | Terugkeer naar Onion via SELECT en een herstart gemeld. | Vijf afzonderlijk vastgelegde cycli NOT RUN. |
| V01–V10, inclusief 24 cameragevallen en duurtest | `b48be28` | Gedeeltelijke waarnemingen staan bij P01–P06. | Volledige verdiepingscontroles NOT RUN. |
| Miyoo, inclusief HUD-leesbaarheid, audio, FPS, RAM en bovenstaande P/V-proeven | `4b20f6b` | Geen nieuwe apparaatsessie. | NOT RUN. |

Voor vervolgonderzoek blijven de zichtbare haar-/kleurafwijkingen, de bruine gronddrop, Bash-weergave en de waargenomen terugkeer naar de startplek afzonderlijke observaties. Ontbrekende varianten en een fallback zijn mogelijke verklaringen voor de kleurweergave. De aanwezigheid van itemicoon `512.png` identificeert de getekende gronddrop niet. De positie-observatie kan zonder sessielog en voor/na-snapshot niet als saveoorzaak aan één codepad worden gekoppeld.

## Nieuwe geautomatiseerde verificatie

De onderstaande runs horen bij `4b20f6b` in een aparte schone checkout. Historische tests van de gecombineerde QA-036-kandidaat blijven in het QA-036-werklog. Geen fysieke kaart of milestone wordt met deze review gesloten.

PR #111 is tijdens de controle door een andere bijdrager bijgewerkt en gemerged
via `136dae5` (PR-head `47025f4`). De laatste gelezen main is
`86542d0fffa28416071efd59ddfabfda5e081849`. Tussen de testbasis en die main
wijzigden alleen Markdown-bestanden. Het gedeelde QA-036-werklog op main behoudt
het historische gecombineerde bewijs en linkt naar de afzonderlijke sessie.
Dit aanvullende dossier is lokaal vastgelegd.

Omgeving: WSL Linux, GCC 15.2.0, Clang 21.1.8, SDL2/TTF/Mixer 2.32.10/2.24.0/2.8.1,
QEMU 10.2.1, gepinde ARM GCC 8.2.1. De eerste hostpogingen liepen vast op
LeakSanitizer onder ptrace. De definitieve runs gebruikten
`ASAN_OPTIONS=detect_leaks=0`. Lekdetectie is NOT RUN. De logs bewaren opdracht,
werkmap, begin/einde, uitvoer en exitcode.

| Controle | Geteste build / dossier | Uitkomst | Log |
| --- | --- | --- | --- |
| Lokale asset-staging | `4b20f6b` | PASS, exit 0, met hostfontfallback en zonder app-icoon | [assets](logs/assets.log) |
| Strikte standaardtests, GCC | `4b20f6b` | PASS, exit 0. Eén Python-test overgeslagen. Decorcache NOT RUN, Pillow ontbreekt. | [gcc](logs/gcc.log) |
| Strikte standaardtests, Clang | `4b20f6b` | PASS, exit 0. Eén Python-test overgeslagen. Decorcache NOT RUN, Pillow ontbreekt. | [clang](logs/clang.log) |
| SDL-hostintegratie en negatieve gevallen | `4b20f6b` | PASS, exit 0, met synthetische fixtures | [host](logs/host.log) |
| UI met staged content, inclusief savepositie | `4b20f6b` | PASS, 32/32, exit 0 | [ui](logs/ui.log) |
| Winkelroute | `4b20f6b` | PASS, exit 0 | [shops](logs/shops.log) |
| Content | `4b20f6b` | FAIL, 191/199, exit 8. Vier lokale BGM-bestanden ontbreken (05, 09, 10, 26), verdeeld over acht kaartchecks. | [content](logs/content.log) |
| Bordvalidatie | `4b20f6b` | PASS, alle 40 kaarten geldig, exit 0 | [board](logs/board.log) |
| Gepinde SDK | `4b20f6b` | PASS, exit 0 | [sdk](logs/sdk.log) |
| ARM-engine onder Cortex-A7/QEMU | `4b20f6b` | PASS, 545 checks in vijf suites, exit 0. SDL-backenduitvoering NOT RUN. | [armcore](logs/armcore.log) |
| Strikte ARM/SDL-build en ELF-inspectie | `4b20f6b` | PASS, beide exit 0. Binary-SHA256 `0b391e06d6d6bcbd2c64d853b81e6a95f459e41446f5aa2848ec484d22865552`. | [arm](logs/arm.log), [binary](logs/binary.log) |
| Mechanische verificatie fysiek exportdossier | `b48be28`, validator van `4b20f6b` | FAIL, exit 1. `public-manifest.json` ontbreekt. Dit is een dossierbevinding. | [export](logs/export.log) |
| Native Windows, ZIP/kitbinding en uitvoering op een Miyoo | `4b20f6b` | NOT RUN in deze verificatie | — |
