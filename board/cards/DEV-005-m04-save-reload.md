---
id: DEV-005
title: P05 physical - complete the save and reload comparison
milestone: M3
lane: device
priority: high
status: blocked
owner: YoshKoz
gate: physical
depends-on: []
blocked-by: owner hand-play on the device
evidence: []
updated: 2026-11-20
---

## Goal

Close P05 (historically labelled M04) by comparing a saved character against the same character after a
real quit and relaunch.

## Acceptance criteria

- [ ] Save made by hand, then quit through Onion
- [ ] Relaunch compared field by field: level, stats, inventory, zeny, position
- [ ] Differences recorded as defects, not reconciled by hand; native snapshot comparison and original session log/trace reviewed
- [ ] Unreadable-save handling checked once with a deliberately truncated file

## Touch points

- `packaging/PLAYTEST.md` - P05
- `engine/` save code, see `97adf68` for the earlier corrupt-save fix

## Notes

- Automated save tests already pass; this card is about the hand-played sequence only.

## Huidige uitvoerprocedure

Lees actuele main docs/SAMENWERKING.md en daarna docs/PLAYTEST-AI.md. Nieuwe
rondes gebruiken de kit met volledige kandidaatidentiteit, unieke sessies,
ongewijzigde ruwe captures en allowlisted GitHub-export. De oude losse
structurele checker is alleen voor historische dossiers. Mechanische exit 0
is geen fysieke PASS; Yoshi en reviewer bevestigen de inhoud. Deze kaart
blijft blocked: QA-035-hostvoorbereiding levert geen apparaatwaarneming.
