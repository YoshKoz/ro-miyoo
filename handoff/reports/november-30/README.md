# RO-Miyoo overdracht: Inkling echte-code-test (30 november 2026)

Broncommit: `5ef21efac7679952c05834e5ed1ca60d00135220`.

Drie afzonderlijke voorgestelde broncodepatches:
- `patches/01-engine-job-overflow.patch` — `engine/ro_jobs.c`
- `patches/02-real-save-truncation.patch` — `tools/ro_save_dump.py`
- `patches/03-region-metadata-hardening.patch` — `tools/region_gate.py`

De benchmark meldt **3/3 PASS**: real source edit, independent oracle en de bestaande projecttests inclusief ASan (zie RESULTS.md). Geen Reviewer, Codex, ARM/Miyoo-apparaatcontrole, commit of push.

**Voor Yoshi:** Dit zijn kandidaatpatches van een oudere commit. Review de diffs, controleer of ze niet al op `main` zijn opgelost, pas ze toe op een nieuwe branch vanaf actuele `main` en draai alle relevante tests opnieuw. Een PASS op de oude commit is geen garantie op de huidige main.

Geen ruwe AI-gesprekslogs, private modelprompts, datasetbestanden of gehele repo-kopie in deze ZIP.
