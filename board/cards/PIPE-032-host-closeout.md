---
id: PIPE-032
title: Integrate the scanner with the database conversion pipeline
milestone: M2
lane: evidence
priority: normal
status: done
owner: codex-resume-20261120
gate: automated
depends-on: [UI-031]
evidence: [playtest-results/2026-11-20-host-closeout/RESULTS.md, playtest-results/2026-11-20-pipe032/RESULTS.md]
updated: 2026-11-20
---

## Goal

Remaining WP-B01 wiring. De eerdere snelle overdracht is hervat door Yoshi; dit pakket volgt nu op de gemergede eindacceptatie. Dynamic spawn-driven selection already exists in ro_db.py; this package must integrate the standalone scanner without changing valid converted output.

## Acceptance criteria

- [x] ro_mob_scan is actually used by ro_db.py/ro_assets.sh; selected IDs and per-map amounts agree.
- [x] Missing NPC scripts get an explicitly labelled four-mob catalogue fallback, not invented world spawns; inconsistent/corrupt input fails.
- [x] Synthetic multi-map, missing-input and mismatch CLI regressions; 14-map content recheck where owned inputs exist.

## Touch points

- tools/ro_db.py
- tools/ro_assets.sh only if needed
- tools/test_ro_db_pipeline.py (new)
- tools/ro_mob_scan.py only after a separate explicit transfer if the API must change

## Reservering hervatting

Codex-sessie codex-resume-20261120; bevestiging issue #92. Basis gelezen main 7d5e55a9eb1a1ca56359bdc327f181a7234b5867. Eigen branch feat/pipe032-scanner-db en werkmap /home/g14-user1/pipe032-validation. Exclusief tools/ro_db.py, nieuw tools/test_ro_db_pipeline.py, deze kaart/eigen bewijs en gedeelde integrator-documenten achtereenvolgens. Geen wijzigingen aan core/renderer of primaire repositories. Eerst reproducerende tests, dan implementatie, normale/-O conversietests, strikte hostsuites en relevante contentcontrole.

## Implementatie en bewijs

Scanner is via ro_db.py gekoppeld (ro_assets.sh riep die converter al aan). Tien tests normaal/-O PASS, 20 geldige synthetische outputs byte-identiek, bestaande echte content199/199 en strikte GCC/Clang/hostcheck PASS. Volledige GRF/rAthena-herconversie niet uitgevoerd; geen nieuwe clientdata toegevoegd. Definitief geaccepteerd en gemerged in PR #98.

## Werkelijke afronding

PR #98 gemerged, merge b5058555bb6ff748848978e37bcc6a56cd6f0f1b. Code- en bewijsblobs gecontroleerd; vier oorspronkelijke CLI-foutpaden gereproduceerd; finale tien tests normaal/-O en twintig byte-identieke synthetische uitvoerbestanden. Strikte GCC/Clang/hostcheck en bestaande content199/199 PASS. Geen oorspronkelijke-clientherconversie of apparaatacceptatie geclaimd. Deze claim is afgerond; volgende taken apart reserveren.
