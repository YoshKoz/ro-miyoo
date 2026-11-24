# QA-036 — Testbewijs gezamenlijke kandidaat

Status: gedeeltelijk uitgevoerd, open. Geautomatiseerde tests op Linux en ARM/QEMU.

| Onderdeel | Git-identiteit |
| --- | --- |
| Basis main | `aee5021550eb31a5b0a98a07f78a97950a676fd4` |
| PR #105, Windows-save | `041195e07b710f0ccd9bd3bb1c145ba57c854827` |
| PR #106, HUD en vensters | `d0840fcb6c8a727a3aeb46f4a2afac2f7a42ff53` |
| Geteste lokale samenvoeging | `8d01cd7a708fb9aecb2a1a440961164bef30ff47` |
| Geteste tree | `2108fc0ccfacf6ce06d88b13280b0902f60241f3` |

| Proef | Uitkomst |
| --- | --- |
| `EXTRA_CFLAGS=-Werror bash build.sh test`, GCC en Clang | Geslaagd. UI-vensters 24/24. Jobs 109/109. Eén Python-test overgeslagen. |
| `bash tools/hostcheck.sh`, GCC en Clang | Geslaagd, inclusief negatieve integratiegevallen. |
| `bash build.sh ui`, GCC en Clang, echte kaarten | Geslaagd, 32/32. Inclusief behoud van een onleesbare save, herstel na herstart en reizen tussen de betrokken kaarten. |
| `bash build.sh shops`, GCC en Clang, echte kaarten | Geslaagd. |
| `bash build.sh content`, GCC en Clang, echte kaarten | 191/199. Acht kaartcontroles falen door vier ontbrekende BGM-bestanden. |
| Synthetische UI-proef, GCC en Clang | 34/36 rechtstreeks via `ro_ui`. Acht referentieframes passeren per compiler, elk met 0/128 blokken boven tolerantie 8. De twee overige checks vragen een winkel-NPC op de startkaart en twintig reiscycli op echte kaarten, die de synthetische fixture bewust mist. |
| `ARM_CORE_ONLY=1 bash build.sh armtest` | 545/545 in vijf suites onder QEMU. |
| Pinned SDK-verificatie en strikte ARM/SDL-build | Geblokkeerd. De verwachte SDK-tarball ontbreekt. De alternatieve installatie onder `/opt/mini` heeft de vereiste statische SDL-bibliotheken niet op het ingestelde pad. |
| Windows/CRT | Geblokkeerd, geen Windows-run. Zie #84. |
| Miyoo via SSH | Server bereikt. De bestaande SSH-configuratie leverde geen geaccepteerde authenticatie op (`Permission denied (password)`, exit 255). Geen apparaattest en geen deploy. |

De BGM-fouten betreffen `05.mp3` op `prt_fild02`, `prt_fild03`, `prt_fild04` en `prt_fild07`; `26.mp3` op `izlude` en `izlude_in`; `10.mp3` op `prt_church`; en `09.mp3` op `prt_castle`. De routeproef van tachtig warps slaagde met deze assetset.

De renderer- en savecontroles hierboven geven testdekking op de genoemde kandidaat. De strikte ARM/SDL-build, de volledige contentproef, Windows/CRT en de apparaattest blijven open. Deze werkronde heeft PR #105 en PR #106 niet samengevoegd en geen download gepubliceerd.

De opvolgende artpakketten blijven open. In de gecontroleerde lokale assetset zijn de vereiste Swordman/Knight-bodyparen, grondsprites en headgear-bronparen niet aangetroffen. QA-040 heeft een gezamenlijke kandidaat met de geïntegreerde pakketten nodig voor de eindronde over veertien kaarten.

Op dezelfde synthetische fixture haalde main met GCC alle acht referentieframes met een maximale afwijking van 0. De kandidaat haalde voor dezelfde frames maximaal 7 op zowel GCC als Clang. De bestaande referentiebeelden zijn gebruikt zonder ze opnieuw te genereren. Het script op main rapporteerde de twee ontbrekende echte-kaartproeven als NOT RUN (77).

## Afzonderlijke fysieke sessie

De [observaties van yoshi-01](../../playtest-results/2026-11-20-device/b48be28/RESULTS.md) horen bij build `b48be28`. De gecombineerde kandidaat hierboven heeft alleen het hier beschreven automatische bewijs.
