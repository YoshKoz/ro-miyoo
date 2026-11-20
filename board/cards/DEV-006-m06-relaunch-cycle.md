---
id: DEV-006
title: P06 physical - repeated launch and quit through Onion
milestone: M6
lane: device
priority: normal
status: blocked
owner: YoshKoz
gate: physical
depends-on: []
blocked-by: owner hand-play on the device
evidence: []
updated: 2026-11-20
---

## Goal

Launch and quit several times in a row and confirm Onion returns cleanly every
time, with no leftover process, black screen or lost save.

## Acceptance criteria

- [ ] At least five launch/quit cycles recorded
- [ ] Each cycle notes the return to Onion or the failure mode
- [ ] `log.txt` rotation checked so the last session survives
- [ ] Sound audibility noted once per cycle if not already covered by PR #22

## Touch points

- `packaging/launch.sh` - launcher and cleanup
- `packaging/PLAYTEST.md` - M06

## Notes

- Sound was already confirmed by listening at PR #22; do not ask for that test again.

## Huidige uitvoerprocedure

Lees actuele main docs/SAMENWERKING.md en daarna docs/PLAYTEST-AI.md. Nieuwe
rondes gebruiken de kit met volledige kandidaatidentiteit, unieke sessies,
ongewijzigde ruwe captures en allowlisted GitHub-export. De oude losse
structurele checker is alleen voor historische dossiers. Mechanische exit 0
is geen fysieke PASS; Yoshi en reviewer bevestigen de inhoud. Deze kaart
blijft blocked: QA-035-hostvoorbereiding levert geen apparaatwaarneming.
