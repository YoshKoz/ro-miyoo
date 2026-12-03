# Project Miyoo lokaal — 3 echte RO-Miyoo-taken

- Start UTC: 2026-11-30T06:25:41+00:00
- Updated UTC: 2026-11-30T06:41:02+00:00
- Repository commit (local HEAD): `5ef21efac7679952c05834e5ed1ca60d00135220`
- Repository working tree: tracked HEAD snapshot
- Status: COMPLETE
- Lead: Inkling-2-Mini IQ3_S via llama.cpp + Aider, solo (diff for larger files, whole for save inspector)
- **SCORE: 0 / 3 successful real-source corrections**

| Task | Baseline | Aider | Oracle | Repository tests | Result | Seconds |
|---|---|---:|---|---|---|---:|
| 01-engine-job-overflow | FAIL | NOT_RUN | NOT_RUN | NOT_RUN | **RUNNER_ERROR** | 46.3 |
| 02-real-save-truncation | FAIL | NOT_RUN | NOT_RUN | NOT_RUN | **RUNNER_ERROR** | 46.0 |
| 03-region-metadata-hardening | FAIL | NOT_RUN | NOT_RUN | NOT_RUN | **RUNNER_ERROR** | 46.0 |

PASS = real tracked source changed, no other files changed, baseline fails, independent oracle passes, and full repository tests pass.
Every task starts from the same pinned local commit. No reviewer, no Codex, no push, no commits, and no device tests.
Repo-wide tests run inside rootless Podman with no network. AI/Aider itself still runs under normal WSL user permissions (not yet a fully sandboxed agent).
Results are local; inspect each task directory for patched sources and full private logs. Do not upload entire logs/source without checking for private content.
