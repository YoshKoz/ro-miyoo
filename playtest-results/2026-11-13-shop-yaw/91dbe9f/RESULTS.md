# Resultaten winkels, camerahoeken en kaartbeelden — kandidaat 91dbe9f

**Status: DEELRESULTAAT. Niet volledig, geen PASS voor het geheel.** Camera: alle acht hoeken gemeten. Winkels S01–S07 op het apparaat: PASS (met fixture, softwareinvoer). Mapaudit op host: bankjes bron→frame PASS (frames niet bijgeleverd). Open: toegangsroute (NOT RUN), segfault yaw 1–4 (NOT REPRODUCED; UB-fix in PR #35), audio. Opgesteld door Claude Code (laptop) in opdracht van YoshKoz. Issue: #31.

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
| 5 | 60 s (poging 3) | 57.3–59.4 | 46 ms | 20,4 / 30,7 MB | PASS. Poging 1 (`yaw5-run1-incomplete.log`): proces gedood door Onion `_shutdown`, rc 143, log eindigt direct na de startregel. Poging 2 (`yaw5-run2.log`): schone exit na 24 s (rc 0) zonder verklaring, < 60 s actief. Poging 3 (`yaw5-run3.log`) na het stoppen van de tweede sessie: 75 s. Zie `yaw.csv` (een rij per poging). |
| 6 | 60 s | 58.0–59.7 | 35 ms | 20,4 / 30,7 MB | PASS |
| 7 | 60 s | 54.8–58.7 | 50 ms | 20,4 / 30,6 MB | PASS |

- De eerste 10 s-regel (laden/warm-up, tot ~250 ms worst frame) is niet meegeteld. Hoek 7 heeft de laagste fps (54,8) maar blijft ver boven het doel van 30 fps.
- Geen `Segmentation fault` in deze runs. Hoek 5 is herhaald (poging 3) nadat de `dsh`-sessie gestopt en de kandidaat `e0b175dd…` met de oorspronkelijke `lib` teruggezet was; zelfde save-kopie, zelfde launcher, lock, `ps` voor/na (de ene `ro_miyoo`-regel in `ps-before` is het eigen startcommando).
- Visueel compromis uit #29 blijft: de gedraaide grond wordt op halve resolutie getekend en 2x opgeschaald.
- Eerdere rondes (13:43 en daarna) zijn **ongeldig** door gelijktijdige uitvoerders en staan hier niet in.

## Crash yaw 1–4 op prt_fild08 — NOT REPRODUCED op 91dbe9f

- Origineel (door een eerdere uitvoerder, 13:43 UTC): `logs/device/original-crash-*.log`. Binary `e0b175dd…`, start `run_camera.sh <log> --yaw N --run-ms 120000` (prontera-yaw1: `--run-ms 5000`), exit 139 direct na `decor: 19 types, 565 placements`, vóór de eerste perf-regel. Buildflags: ONBEKEND. Save-identiteit en positie van toen: ONBEKEND (daarna overschreven). Core/backtrace: niet beschikbaar.
- Herhalingspogingen zonder crash: installed binary yaw 1; ongestripte `-O2 -g` build van main met SIGSEGV-handler (yaw 1–7); `rotbak`-save yaw 1–4; de volledige exclusieve ronde hierboven; host-ASan/UBSan, 8 hoeken × 12×12 posities × 3 kaarten (1152 frames per kaart), geen fout.
- Dit toont **niet** aan dat het opgelost is en geeft geen oorzaak. Hypothese (niet bewezen): de oorspronkelijke crashes kwamen door gelijktijdige instances.

## Winkels S01–S07

Op het apparaat uitgevoerd via de echte game-UI met **softwarematige toetsinvoer** (`/dev/input/event0`, geen fysieke knoppen), kandidaat `e0b175dd…`, met lock en `ps` voor elke run (`logs/device/ps/`). Elke run start een **disposable fixture-save** naast de Tool Dealer (prt_in cel 126,123) met een benoemd zeny/inventaris, gemaakt met de eigen `ro_save`; tijdens de transactie wordt niets gepatcht. Tool Dealer verkoopt o.a. Red Potion (id 501, 50 z, verkoop 25 z), Magnifier (611, 40 z). Uitslag uit de save die het spel na afloop met SELECT wegschrijft (gelezen met `savetool dump`).

| ID | Voor → na | Verdict |
|---|---|---|
| S01 openen/sluiten zonder actie | zeny 1000 → 1000, Red Potion 3 → 3, HP 44 → 44 | PASS |
| S02 twee aankopen (device) | zeny 1000 → 900 (2 × 50), Red Potion 3 → 5; geen extra aankoop door key-repeat | PASS |
| S03 potion terwijl gewond | HP 14 → 44 (begrensd op max-HP, exacte heling niet zichtbaar), Red Potion 2 → 1 | PASS |
| S04 verkoop | zeny 1000 → 1025 (+25), Red Potion 3 → 2 | PASS |
| S05 te weinig zeny | zeny 10 → 10, geen item | PASS (aankoop geweigerd) |
| S06 inventorygrens | volle inventaris (24 slots): Red Potion geweigerd, geen wijziging; stapelen Magnifier 5000 → 4960 (-40), 611 ×1 → ×2 | PASS |
| S07 save/reload | save van S02 herstart en opnieuw bewaard: identiek (zeny 900, Red Potion 5) | PASS |
| Toegangsroute stad → Tool Dealer → stad | — | **NOT RUN / BLOCKED**: fixture gebruikt; route apart niet bewezen |

Kanttekeningen: invoer is software-injectie, geen fysieke knoppentest; de speler start via een fixture-save en niet via de looproute; het gemeten gedrag is op één binary/save-familie gedaan; S03 meet alleen dat HP stijgt tot max. Eerdere hostresultaten (`logs/host/`, `transactions.csv`) zijn **deels vergelijkbaar** (de host koopt 3 potions, niet 2; ontbrekende voor/na-waarden staan als ONBEKEND) en geen exacte S02-run. Tools: `shop-tools/`.

## Kaartbeelden (host, geen devicecapture)

**Visueel bewijs is NIET BIJGELEVERD in git**: de frames zijn met lokaal geconverteerde (van Gravity afgeleide) assets gerenderd en `.gitignore` sluit `*.png` uit. `shots-NOT-INCLUDED.txt` bevat de sha256 van de lokaal bewaarde frames.

| Object | Bron (RSW) | Conversie | Pakket (.rdec) | Runtime-frame | Verdict |
|---|---|---|---|---|---|
| Prontera bankje (`외부소품/벤치01.rsm`) | 19 instanties | type 31, 88×65 px, 19 geplaatst | `prontera.rdec` 19 plaatsingen op dezelfde cellen (bv. 156,182 / 162,188 / 150,188) | zichtbaar rond de fontein (host-frame) | PASS (host) |
| prt_fild08 bankje | 2 instanties | type 15 | 565 placements totaal | zichtbaar (host-frame) | PASS (host) |
| Prontera gebouw | niet apart geteld | — | — | huis zichtbaar bij warp 1 (host-frame) | PARTIAL |
| prt_fild08 bomen | — | — | — | boomgroep zichtbaar, lichte see-through (host-frame) | PARTIAL |
| prt_in stoelen/vloer/decor | 3 × `긴의자`, 58 × `모로코_의자`, ... | getypt en geplaatst (507 placements) | — | houten bank/kist-achtig object zichtbaar; de eerste NPC is de Wedding Shop Dealer, niet de Tool Dealer | PARTIAL |

Bron → conversie → pakket is vergeleken met een draai van `ro_decor.py` op de bron-RSW (zonder renderen: instantietellingen 1302 / 565 / 507 komen overeen met de verpakte `.rdec`). Geen bronbestanden zijn gecommit. Mapaudit: voltooid voor de benoemde objecten op host; niet op het apparaat gecapturet.

## Eigenaarschap van het apparaat en blokkades

- Exclusiviteit van de yaw-rondes 15:26–15:39 en poging 3 staat in `logs/device/ps/` (`ps` voor/na elke hoek; de ene `ro_miyoo`-regel is het eigen startcommando van de uitvoerder). Binary-hash vóór de runs is een uitvoerdersverklaring (`e0b175dd…`, ook in `logs/device-shop/binary-sha256.txt` voor de winkelruns); niet onafhankelijk vastgesteld.
- Meerdere uitvoerders hebben tegelijk via ssh op de Miyoo getest. Een van hen is een **DeepSeek-harness-sessie (`dsh`) op dezelfde laptop**; het proces is op verzoek gestopt maar werd automatisch opnieuw gestart (`dsh-tray`). Exclusief eigenaarschap is **niet vastgesteld**; er zijn geen apparaatruns meer gedaan sinds 15:39 UTC.
- De Miyoo viel eenmaal uit via Onion's eigen `_shutdown` tijdens hoek 5 (batterij 56%); oorzaak niet vastgesteld.
- Audio: `audioserver` start niet (`MI_AO_SetPubAttr a0052009`). Dezelfde fout staat al in het log van 13:43. Geluid is historisch door de eigenaar bevestigd (PR #22) en niet opnieuw getest.
- `save.dat` is tijdens de overlap meermaals overschreven en 0-byte `save.dat.bad-*` bestanden zijn verwijderd en later door een andere partij opnieuw aangemaakt (honderden). Er is een kopie van de oorspronkelijke save (`save.dat.rotbak`, 2871 B, maker onbekend).

## Wat er nodig is om af te ronden

1. YoshKoz wijst één exclusieve device-uitvoerder aan en stopt de `dsh`-sessie (inclusief `dsh-tray`).
2. Toegangsroute (stad → Tool Dealer → stad) apart uitvoeren; S01–S07 zijn gedaan.
3. Mapaudit afmaken (bankje: bronbestand controleren). Hoek 5 is inmiddels gedaan (run 3).

## Onafhankelijke hercontrole van dit dossier (2026-11-15, host, geen device-actie)

Een reviewer heeft de beweringen hierboven opnieuw uit de ruwe bestanden afgeleid. Dit is **geen nieuwe
uitvoering** en verandert geen verdict: het controleert alleen of de bestaande bewijsstukken de tabel dragen.

| Bewering | Herleiding | Uitkomst |
|---|---|---|
| S01–S07 apparaat (voor → na) | `savetool`-onafhankelijke lezer `tools/ro_save_dump.py` op `logs/device-shop/s0*.result.dat` | S01 zeny 1000, 501×3 · S02 900, 501×5 · S03 hp 44, 501×1, zeny 100 · S04 1025, 501×2 · S05 zeny 10, geen item · S06 4960, 611×2 · S07 900, 501×5. Alle zeven deltas kloppen met de kolommen in `transactions.csv`. |
| `yaw.csv` per hoek | `perf`-regels uit `logs/device/yaw*.log` herrekend (warm-up-sample uitgesloten) | 8/8 PASS-rijen reproduceren exact: fps-min/max, `worst_frame_max`, `VmRSS_kB`, `VmHWM_kB`, `exit code: 0` en 6 × 10 s = 60 s actief venster. |
| Toegangsroute is alleen BLOCKED door uitvoering, niet door de data | `assets/maps/*.rinfo`-warps en NPC's gelezen | `prontera` warp 3 cel (134,170) → `prt_in` (131,128) en `prt_in` warp 0 cel (135,128) → `prontera` (136,172) bestaan zoals beschreven; de Tool Dealer staat op `prt_in` cel (126,123), vijf cellen van de aankomstcel. De keten bron → conversie → runtime is dus intact. |
| Crash yaw 1–4 | 8 hoeken op `prontera` en 7 op `prt_fild08` op de host, ASan/UBSan/float-cast-overflow, 60–90 ticks per run | Geen crash, geen sanitizer-melding. Blijft **NOT REPRODUCED**, nog steeds zonder oorzaak. |
| Mapaudit-rijen | `tools/ro_decor.py` op `data/rawmaps/prt_in/manifest.json`, en de `.rdec`/`.rinfo` van de drie kaarten | `prt_in`: 507 van 528 model-instanties, 140 types; de 21 overgeslagen instanties zijn losse prop-modellen uit andere sets (움발라/유노), geen wandfamilie. De opmerking "eerste NPC is de Wedding Shop Dealer" gaat over NPC-volgorde, niet over een ontbrekend object: de Tool Dealer staat in `.rinfo`. |

Twee kolomdefinities in `yaw.csv` zijn te scherp gelezen als je ze als "actief venster" opvat:

- `perf_windows` telt **alle** `perf`-regels, inclusief het laad-/warm-upvenster (7 = 1 warm-up + 6 actieve × 10 s). De
  fps-kolommen sluiten dat eerste venster juist uit.
- `VmRSS_kB` is de **laatste** actieve sample, niet de piek (kolom `VmHWM_kB` is de piek). Voor hoek 7 is de laatste
  sample 20380 kB terwijl de regels t=10–40 s 20384 kB tonen; het verschil valt binnen dezelfde run en is geen spike.
  `tools/device_evidence.py::yaw_log` toetst elke sample apart op `0 < RSS <= HWM < 48 MiB`, dus de grens is bewaakt.

Buiten dit dossier, en buiten deze repo: audio blijft uit door `MI_AO_SetPubAttr a0052009` in de MI-SDL-backend.
`ro_audio_init()` (engine/audio.c) valt daar al netjes terug op "sound off" zonder de run te breken, dus dit is geen
engine-defect dat hier te repareren valt.
