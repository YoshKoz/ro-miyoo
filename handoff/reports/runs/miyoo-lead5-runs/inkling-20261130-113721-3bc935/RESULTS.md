# RO-Miyoo Lead AI — five two-file seeded regressions

- Started UTC: 2026-11-30T10:37:21+00:00
- Updated UTC: 2026-11-30T10:44:16+00:00
- Pinned source commit: `5ef21efac7679952c05834e5ed1ca60d00135220`
- Lead: **inkling**
- Original repository tracked snapshot only; no source checkout edits
- Status: **COMPLETE**
- ASan probe: **PASS**; broad mode: **asan-nopie**
- Official ASan full-suite PASS: **4/5**
- UBSan-only (ASan NOT RUN): **0/5**

| Task | Good source | Seeded baseline | Aider exit | Independent oracle | Repo suite | Result | Seconds |
|---|---|---|---:|---|---|---|---:|
| 01-release-packaging-security | PASS | FAIL | 0 | PASS | PASS | **PASS** | 63.7 |
| 02-client-input-staging | PASS | FAIL | 0 | PASS | PASS | **PASS** | 86.1 |
| 03-world-catalogue-integrity | PASS | FAIL | 0 | PASS | PASS | **PASS** | 57.3 |
| 04-physical-evidence-integrity | PASS | FAIL | 0 | PASS | PASS | **PASS** | 56.4 |
| 05-device-startup-gates | PASS | FAIL | 0 | NOT_RUN | NOT_RUN | **SCOPE_VIOLATION_OR_MISSING_EDIT** | 114.0 |

**PASS requires:** original reference oracle PASS, seeded oracle FAIL, both production files edited, trusted oracle PASS, repository ASan/UBSan tests PASS, no other files edited.
Five cases contain deliberately seeded regressions in real RO-Miyoo files; these are **not undiscovered bugs in main** and are **not source PR candidates**.
Every case resets to the identical pinned reference snapshot; mutations and hidden oracles are not shown to the model through Aider.
No reviewer LLM, Codex, commits, pushes, device tests or automatic PRs. Source diffs are retained locally for a later independent review.
Aider itself is not sandboxed; verification uses network-disabled rootless Podman.
Do not upload raw logs, working copies, oracle files or models without reviewing them.
