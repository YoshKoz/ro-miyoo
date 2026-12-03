# Project Miyoo lokaal — 3 echte RO-Miyoo-taken

- Start UTC: 2026-11-30T08:10:30+00:00
- Updated UTC: 2026-11-30T08:36:56+00:00
- Repository commit (local HEAD): `5ef21efac7679952c05834e5ed1ca60d00135220`
- Repository working tree: tracked HEAD snapshot
- Status: PARTIAL
- Broad suite sanitizer mode: **asan-nopie**; ASan runtime probe: **PASS**
- Lead: Inkling-2-Mini IQ3_S via llama.cpp + Aider, solo (diff for larger files, whole for save inspector)
- **OFFICIAL FULL-SUITE PASS: 2 / 2**
- **UBSAN-ONLY PASS (ASan NOT RUN): 0 / 2**

| Task | Baseline | Aider | Oracle | Repository tests | Result | Seconds |
|---|---|---:|---|---|---|---:|
| 01-engine-job-overflow | FAIL | 0 | PASS | PASS | **PASS** | 700.5 |
| 02-real-save-truncation | FAIL | 0 | PASS | PASS | **PASS** | 858.0 |

PASS = real tracked source changed, no other files changed, baseline fails, independent oracle passes, and full repository tests pass.
Every task starts from the same pinned local commit. No reviewer, no Codex, no push, no commits, and no device tests.
PASS_UBSAN_ONLY = independent oracle and all repository tests passed with UBSan, but ASan was NOT RUN; not an official full-suite PASS.
Repo-wide tests run inside rootless Podman with no network. AI/Aider itself still runs under normal WSL user permissions (not yet a fully sandboxed agent).
Results are local; inspect each task directory for patched sources and full private logs. Do not upload entire logs/source without checking for private content.
