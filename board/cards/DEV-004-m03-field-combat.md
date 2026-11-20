---
id: DEV-004
title: P03 physical - confirm field combat by hand
milestone: M4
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

Fill in P03 in `packaging/PLAYTEST.md` from a hand-played session, so field
combat is a physical observation and not only an automated run.

## Acceptance criteria

- [ ] P03 observation recorded with timestamp and build sha256
- [ ] Attack, Bash and monster death each observed by hand
- [ ] Any sticky or dropped input noted in the same record
- [ ] New kit validate/verify-public is mechanically consistent, original combat perf/prof and Yoshi observations independently reviewed

## Touch points

- `packaging/PLAYTEST.md` - the P01-P06 checklist
- `docs/physical-closeout.md` - P01-P06 dossier format

## Notes

- Partial observations stay open. Do not convert a partial look into a pass.

## Huidige uitvoerprocedure

Lees actuele main docs/SAMENWERKING.md en daarna docs/PLAYTEST-AI.md. Nieuwe
rondes gebruiken de kit met volledige kandidaatidentiteit, unieke sessies,
ongewijzigde ruwe captures en allowlisted GitHub-export. De oude losse
structurele checker is alleen voor historische dossiers. Mechanische exit 0
is geen fysieke PASS; Yoshi en reviewer bevestigen de inhoud. Deze kaart
blijft blocked: QA-035-hostvoorbereiding levert geen apparaatwaarneming.
