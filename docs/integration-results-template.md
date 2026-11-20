# Integration playtest results

Status: NOT RUN. Replace placeholders; never treat this template as evidence.

New physical runs: generate result.json and the allowlisted public dossier with
`tools/playtest_kit.py`; follow docs/PLAYTEST-AI.md. This text template is supplementary,
not the new JSON schema. Use P01–P06; old M04 in DEV-005 means P05 save/reload.
Record five unique restart sessions/physical Onion observations, per-action native
snapshots and all FAIL/BLOCKED/NOT RUN cases. The 24 camera cases remain separate.

## Candidate and environment

- Full commit SHA / clean or dirty / RO_VERSION:
- Binary SHA-256 / package SHA-256:
- Toolchain and SDL/dependency versions:
- Asset inventory identity / missing or fallback assets:
- Miyoo model / Onion / firmware:
- CPU policy / volume / swap:
- Save case and format version / backup confirmed:
- Tester / date:

## Results

Evidence type: host fixture, host packaged-content, device demo, injected
device input, or physical play. These are not interchangeable.

| ID | PASS / FAIL / BLOCKED / NOT RUN | Evidence type, file and timestamp | Observed result |
|---|---|---|---|
| A01–A08 (one row each) | NOT RUN | | |
| P01–P06 (one row each) | NOT RUN | | |
| Final 10-minute soak | NOT RUN | | |

## Session timeline and measurements

| Log file | Phase start/end (elapsed seconds) | Activity | fps range / worst frame | RSS range / HWM / MemAvailable |
|---|---|---|---|---|
| | | | | |

- Automated commands, exit codes, actual counts and sanitizer status:
- Before/after transaction values:
- Before-save/after-reload map, position and progression comparison:
- Physical picture/buttons/audio and Onion restoration observations:
- Profile cost split under combat, compared to idle/travel:
- Memory trend after warm-up / repeated transitions:

## Defects

For each: ID, severity, exact build, save case, starting map/location,
reproduction steps, expected/actual result, log timestamp, screenshot if
useful, frequency of reproduction, and retest result after the fix.

## Decision

- ACCEPT / FIX AND RETEST / BLOCKED:
- Remaining unknowns and untested cases:
- Candidate identity actually covered by this decision:
