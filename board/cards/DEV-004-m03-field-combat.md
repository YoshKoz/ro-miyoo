---
id: DEV-004
title: M03 physical - confirm field combat by hand
milestone: M4
lane: device
priority: high
status: blocked
owner: YoshKoz
gate: physical
depends-on: []
blocked-by: owner hand-play on the device
evidence: []
updated: 2026-11-14
---

## Goal

Fill in M03 in `packaging/PLAYTEST.md` from a hand-played session, so field
combat is a physical observation and not only an automated run.

## Acceptance criteria

- [ ] M03 observation recorded with timestamp and build sha256
- [ ] Attack, Bash and monster death each observed by hand
- [ ] Any sticky or dropped input noted in the same record
- [ ] `tools/check_physical_evidence.py` accepts the dossier

## Touch points

- `packaging/PLAYTEST.md` - the M01-M06 checklist
- `docs/physical-closeout.md` - P01-P06 dossier format

## Notes

- Partial observations stay open. Do not convert a partial look into a pass.
