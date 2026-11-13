# Resultaten winkels, camerahoeken en kaartbeelden — kandidaat 91dbe9f

**Status: DEELRESULTAAT. Niet volledig, geen PASS voor het geheel.** Camera: alle acht hoeken gemeten. Winkels S01–S07 op het apparaat: PASS (met fixture, softwareinvoer). Open: toegangsroute en mapaudit. Opgesteld door Claude Code (laptop) in opdracht van YoshKoz. Issue: #31.

## Identiteit

- Kandidaat: `91dbe9f` (= `main` op `b505126` behalve de accolade-stijl van `sg_mask`, geen gedragswijziging). Niet gemengd binnen de yaw-runs.
- ARM-binary: sha256 `e0b175dd0baebf663d6a5b695f680765db44ec944079e96b68343be1eb65f7b7`, `RO_VERSION` `91dbe9f`, gebouwd door een eerdere uitvoerder met `build.sh arm` (gestript -O2). Buildflags niet apart vastgelegd: **ONBEKEND**.
- Apparaat: Miyoo Mini (Onion), CPU-governor `ondemand`, 640x480, launcher `run_camera.sh` (zelfde beleid voor elke hoek), 75 s per run (`--run-ms 75000`), save per hoek een eigen kopie via `--save-path`, begin = dezelfde save (`save.dat.rotbak`, sha256 `deffefb9…`, prt_fild08, 140 monsters).
- Host: `./build.sh test|content|ui` op `main` met lokaal geconverteerde assets (geen proprietary assets in git).
- **Na deze metingen is de installed `ro_miyoo` op het apparaat door een andere partij tweemaal vervangen (15:40, 16:02 UTC). De gemeten binary staat daar nu als `ro_miyoo.prev`.** Zie "Eigenaarschap".

## Camera: acht hoeken op het apparaat (`yaw.csv`, `logs/device/`)

| Hoek | Actief na warm-up | fps (interval min–max) | worst frame | RSS / HWM | Verdict |
|---|---|---|---|---|---|
| 0 | 60 s | 59.2–59.7 | 34 ms | 20,4 / 30,7 MB | PASS (≥ 30 fps, < 48 MiB) |
| 1 | 60 s | 58.8–59.5 | 34 ms | 20,5 / 30,8 MB | PASS |
| 2 | 60 s | 58.9–59.5 | 35 ms | 20,5 / 30,7 MB | PASS |
| 3 | 60 s | 58.7–59.3 | 50 ms | 20,5 / 30,7 MB | PASS |
| 4 | 60 s | 56.6–59.2 | 35 ms | 20,5 / 30,7 MB | PASS |
| 5 | 60 s (run 3, 16:2x UTC) | 57.3–59.4 | 46 ms | 20,4 / 30,7 MB | PASS (run 1 stopte na 24 s met rc 0 en telt niet; run 2 niet gestart door vervangen binary) |
| 6 | 60 s | 58.0–59.7 | 35 ms | 20,4 / 30,7 MB | PASS |
| 7 | 60 s | 54.8–58.7 | 50 ms | 20,4 / 30,6 MB | PASS |

- De eerste 10 s-regel (laden/warm-up, tot ~250 ms worst frame) is niet meegeteld. Hoek 7 heeft de laagste fps (54,8) maar blijft ver boven het doel van 30 fps.
- Geen `Segmentation fault` in deze runs. Hoek 5 is herhaald (run 3) nadat de `dsh`-sessie gestopt en de kandidaat `e0b175dd…` met de oorspronkelijke `lib` teruggezet was; zelfde save-kopie, zelfde launcher, lock, `ps` voor/na (de ene `ro_miyoo`-regel in `ps-before` is het eigen startcommando).
- Visueel compromis uit #29 blijft: de gedraaide grond wordt op halve resolutie getekend en 2x opgeschaald.
- Eerdere rondes (13:43 en daarna) zijn **ongeldig** door gelijktijdige uitvoerders en staan hier niet in.

## Crash yaw 1–4 op prt_fild08 — NOT REPRODUCED op 91dbe9f

- Origineel (door een eerdere uitvoerder, 13:43 UTC): `logs/device/original-crash-*.log`. Binary `e0b175dd…`, start `run_camera.sh <log> --yaw N --run-ms 120000` (prontera-yaw1: `--run-ms 5000`), exit 139 direct na `decor: 19 types, 565 placements`, vóór de eerste perf-regel. Buildflags: ONBEKEND. Save-identiteit en positie van toen: ONBEKEND (daarna overschreven). Core/backtrace: niet beschikbaar.
- Herhalingspogingen zonder crash: installed binary yaw 1; ongestripte `-O2 -g` build van main met SIGSEGV-handler (yaw 1–7); `rotbak`-save yaw 1–4; de volledige exclusieve ronde hierboven; host-ASan/UBSan, 8 hoeken × 12×12 posities × 3 kaarten (1152 frames per kaart), geen fout.
- Dit toont **niet** aan dat het opgelost is en geeft geen oorzaak. Hypothese (niet bewezen): de oorspronkelijke crashes kwamen door gelijktijdige instances.

## Winkels S01–S07

Op het apparaat uitgevoerd via de echte game-UI met **softwarematige toetsinvoer** (`/dev/input/event0`, geen fysieke knoppen), kandidaat `e0b175dd…`, exclusief (`dsh` gestopt en uitgeschakeld, lock, `ps` voor elke run). Elke run start een **disposable fixture-save** naast de Tool Dealer (prt_in cel 126,123) met een benoemd zeny/inventaris, gemaakt met de eigen `ro_save`; tijdens de transactie wordt niets gepatcht. Tool Dealer verkoopt o.a. Red Potion (id 501, 50 z, verkoop 25 z), Magnifier (611, 40 z). Uitslag uit de save die het spel na afloop met SELECT wegschrijft (gelezen met `savetool dump`).

| ID | Voor → na | Verdict |
|---|---|---|
| S01 openen/sluiten zonder actie | zeny 1000 → 1000, Red Potion 3 → 3, HP 44 → 44 | PASS |
| S02 twee aankopen | zeny 1000 → 900 (2 × 50), Red Potion 3 → 5; geen extra aankoop door key-repeat | PASS |
| S03 potion terwijl gewond | HP 14 → 44 (begrensd op max-HP, exacte heling niet zichtbaar), Red Potion 2 → 1 | PASS |
| S04 verkoop | zeny 1000 → 1025 (+25), Red Potion 3 → 2 | PASS |
| S05 te weinig zeny | zeny 10 → 10, geen item | PASS (aankoop geweigerd) |
| S06 inventorygrens | volle inventaris (24 slots): Red Potion geweigerd, geen wijziging; stapelen Magnifier 5000 → 4960 (-40), 611 ×1 → ×2 | PASS |
| S07 save/reload | save van S02 herstart en opnieuw bewaard: identiek (zeny 900, Red Potion 5) | PASS |
| Toegangsroute stad → Tool Dealer → stad | — | **NOT RUN / BLOCKED**: fixture gebruikt; route apart niet bewezen |

Kanttekeningen: invoer is software-injectie, geen fysieke knoppentest; de speler start via een fixture-save en niet via de looproute; het gemeten gedrag is op één binary/save-familie gedaan; S03 meet alleen dat HP stijgt tot max. Eerdere hostresultaten (`logs/host/`) blijven als aanvullend bewijs. Tools: `shop-tools/`.

## Kaartbeelden (host-screenshots, geen devicecapture)

`shots/`: Prontera bij drie warps, prt_fild08 midden, prt_in. Gebouwen, bomen en planters renderen; bij `prt_in` is de eerste NPC (Wedding Shop Dealer) gekozen, niet de Tool Dealer. **Een bankje is niet gezien** — niet bewezen afwezig in de bron. `map-coverage.csv`: bron → conversie → pakket → runtime is niet apart gecontroleerd; alleen "zichtbaar frame" op host. **Mapaudit: NOT COMPLETE.**

## Eigenaarschap van het apparaat en blokkades

- Meerdere uitvoerders hebben tegelijk via ssh op de Miyoo getest. Een van hen is een **DeepSeek-harness-sessie (`dsh`) op dezelfde laptop**; het proces is op verzoek gestopt maar werd automatisch opnieuw gestart (`dsh-tray`). Exclusief eigenaarschap is **niet vastgesteld**; er zijn geen apparaatruns meer gedaan sinds 15:39 UTC.
- De Miyoo viel eenmaal uit via Onion's eigen `_shutdown` tijdens hoek 5 (batterij 56%); oorzaak niet vastgesteld.
- Audio: `audioserver` start niet (`MI_AO_SetPubAttr a0052009`). Dezelfde fout staat al in het log van 13:43. Geluid is historisch door de eigenaar bevestigd (PR #22) en niet opnieuw getest.
- `save.dat` is tijdens de overlap meermaals overschreven en 0-byte `save.dat.bad-*` bestanden zijn verwijderd en later door een andere partij opnieuw aangemaakt (honderden). Er is een kopie van de oorspronkelijke save (`save.dat.rotbak`, 2871 B, maker onbekend).

## Wat er nodig is om af te ronden

1. YoshKoz wijst één exclusieve device-uitvoerder aan en stopt de `dsh`-sessie (inclusief `dsh-tray`).
2. Toegangsroute (stad → Tool Dealer → stad) apart uitvoeren; S01–S07 zijn gedaan.
3. Mapaudit afmaken (bankje: bronbestand controleren). Hoek 5 is inmiddels gedaan (run 3).
