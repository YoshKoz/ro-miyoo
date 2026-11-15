# Hostronde winkels S01–S07, toegangsroute en de acht camerahoeken — 2026-11-15

**Status: HOST-bewijs. Geen apparaatclaim.** Het apparaat is deze ronde niet gebruikt: de eigenaar meldde een witte
halo op de Miyoo en wil die eerst laten resetten. Alles hieronder komt van de engine op de laptop, met de geconverteerde
content uit deze repo.

Waarom deze ronde: het apparaatdossier `2026-11-15-device-route/ca4e4718/` bleef steken op een crash in het eerste
frame, en de winkel-/camerabewijzen van 13 november zijn daarom de enige echte apparaatdata. Wat op de host kan, is nu
op de host afgedekt en vastgelegd, zodat straks op het apparaat alleen nog overblijft wat echt een scherm vraagt.

## Kandidaat

| Onderdeel | Waarde |
| --- | --- |
| Broncommit | `f0b479950eaf4e0ca3231c6739d93cb07354b50ace6a8d8b8273290c24c52613` (zie `source-commit.txt`) |
| `ro_shop` (winkel + route, ASan/UBSan) | `592e5488…` zie `host-binaries.txt` |
| `ro_yaw` (echte game-loop, ASan/UBSan) | zie `host-binaries.txt` |
| Assets | `assets/` uit `data/conv` (dezelfde bestanden die het apparaat gebruikt: `prontera.rmap 26b1056a…`, `prt_in.rmap e81ce687…`) |
| Compilers | gcc **en** clang, beide met `EXTRA_CFLAGS=-Werror` |

## Winkels S01–S07 via de echte UI

Nieuwe harness `engine/test_shop.c`, target `./build.sh shops`. Elke case opent de winkel zoals de speler dat doet: B
stuurt `interact` naar `ro_tick`, de wereld zet `talk_npc`, en de UI opent de winkel op zijn volgende frame. Er wordt
nooit midden in een transactie state gepatcht; de fixture wordt vóór de case klaargezet.

| ID | Actie | zeny | Red Potion | HP | Verdict |
| --- | --- | --- | --- | --- | --- |
| S01 | openen + sluiten (B, B) | 1000 → 1000 | 3 → 3 | 44 → 44 | PASS |
| S02 | 2× kopen (A, A) | 1000 → 900 (−2×50) | 3 → 5 | 44 → 44 | PASS |
| S03 | gebruiken terwijl gewond (START, A) | 1000 → 1000 | 3 → 2 | 22 → 44 | PASS |
| S04 | 1× verkopen (RIGHT, A) | 1000 → 1025 (+25) | 3 → 2 | 44 → 44 | PASS |
| S05 | kopen met 10 z (A) | 10 → 10 | 0 → 0 | 44 → 44 | PASS (geweigerd) |
| S06 | volle tas: nieuw item geweigerd, stapelen wél, volle stack geweigerd | 100000 → 99950 | 1 → 999 | 44 → 44 | PASS |
| S07 | bewaren + herladen na 2 aankopen | 900 → 900, elke slot-ID en -count gelijk | 5 → 5 | 44 → 44 | PASS |

Kolom voor kolom in `transactions.csv`, met `price`, exacte voor/na-waarden en een bewijslabel per rij.

Losse checks die erbij horen en meelopen in dezelfde run:

- **S02 key-repeat:** een A-*release* zonder edge koopt niets (geen tweede aankoop per toetsdruk).
- **S03:** de healing blijft binnen de clientrange (`hp_max..hp_max*1.5`); de meting gebeurt in een gepauzeerd frame,
  dus regen zit er niet doorheen. Cappen op `max_hp` is correct clientgedrag en wordt daarom niet als fout geteld.
- **S05/S06:** de weigering laat een bericht achter (`"Not enough zeny for Red Potion."`, `"Inventory full."`), en de
  grenzen komen uit `RO_MAX_INV` / `RO_MAX_STACK`, niet uit een hardcoded getal in de test.
- **S07:** herladen met een *ander* mappad bewijst dat de save zijn eigen kaart meeneemt; alle 24 inventarisslots
  worden één voor één vergeleken.

## Toegangsroute (het stuk dat op het apparaat BLOCKED was)

Dezelfde run loopt de route die het apparaat niet kon lopen:

1. `prontera` cel (134,170) bereikt → de deur zet de speler op `prt_in` (131,128).
2. Tool Dealer staat op `prt_in` (126,123) — **10 cellen** van de aankomstcel ( Manhattan), niet 5 zoals eerder
   in #31 is opgeschreven. Datgetal is hierbij gecorrigeerd.
3. Naar de dealer lopen, winkel openen, sluiten.
4. Terug naar `prt_in` warp 0 cel (135,128) → `prontera` (136,172).

Alle vier stappen PASS. Dat maakt de route **data- en engine-matig** aantoonbaar; alleen het echte scherm/de echte
knoppen op de Miyoo ontbreekt nog, en dat blijft `NOT RUN` tot het apparaat weer schoon is.

## Camera: acht hoeken op de host

`ro_yaw` is de echte game-loop (geen testwrapper) op `prt_fild08`, 25 s per hoek, `--yaw 0..7`, met dezelfde save-input
per hoek. `yaw.csv` heeft per hoek: actief venster, fps min/max, `worst_frame_ms`, `VmRSS`, `ground/draw/copy/present`,
`cells/frame`, `ground_submits/frame` en het verdict.

| | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| fps | 725.8 | 510.7 | 550.6 | 522.8 | 513.2 | 488.7 | 531.3 | 497.3 |
| worst frame | 4 ms | 4 | 4 | 4 | 4 | 4 | 4 | 5 |
| `ground_ms` | 0.37 | 1.04 | 0.94 | 1.03 | 0.97 | 1.04 | 0.92 | 1.01 |
| `ground_submits/frame` | 300 | 272 | 130 | 272 | 143 | 272 | 130 | 272 |

Elke hoek logt `map=prt_fild08` **en** `yaw=<hoek>` in de `perf`-regel, dus de meting is aantoonbaar van de gedraaide
camera en niet van yaw 0. `cells/frame=0` op **yaw 0** is legitiem (alles komt uit de chunkcache); elke gedraaide hoek
heeft positieve directe grondcellen — precies de eis uit `docs/device-harness-hardening.md`.

Fps hier is niet met de Miyoo te vergelijken: dit is een x86-laptop met software-rendering, geen ARM met MI_GFX. De
waarde van deze tabel is *relatief* (geen hoek valt uit de toon, geen hoek levert lege grond) plus de structurele
bewijzen (`map`/`yaw`-telemetrie, positieve grondsubmits, schone exit).

## Wat dit expliciet niet is

- Geen apparaatbewijs, geen fps-claim voor de Miyoo, geen fysieke knoppentest.
- Geen vervanging van het 91dbe9f-dossier: dat blijft de enige echte apparaatmeting, en die is in #63 opnieuw uit zijn
  ruwe bestanden herleid.
- De witte halo die de eigenaar meldt is niet onderzocht: dat is een apparaat-/beeldschermkwestie, geen engine-uitkomst.

## Reproduceren

```sh
./build.sh assets          # eenmalig, of na een conversiewijziging
./build.sh shops --csv transactions.csv     # 26 checks: S01-S07 + route
CC=clang EXTRA_CFLAGS=-Werror ./build.sh shops
./build.sh content          # 76 checks, waaronder de 80 warp-cycli
```

`./build.sh shops` geeft exit 77 (NOT RUN) zonder gestagede `assets/maps/prt_in.rmap` en `assets/db/items.rdb`, zodat
CI zonder privécontent niet als PASS rapporteert.

Ruwe logs: `logs/shops.log` (volledige run), `logs/yaw0.log` … `logs/yaw7.log`. CSV's: `transactions.csv`, `yaw.csv`.
