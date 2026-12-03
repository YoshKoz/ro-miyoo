# Project Miyoo lokaal — 3 echte RO-Miyoo-taken

- Start UTC: 2026-11-30T10:02:54+00:00
- Updated UTC: 2026-11-30T10:08:30+00:00
- Repository commit (local HEAD): `5ef21efac7679952c05834e5ed1ca60d00135220`
- Repository working tree: tracked HEAD snapshot
- Status: COMPLETE
- Broad suite sanitizer mode: **asan-nopie**; ASan runtime probe: **PASS**
- Lead: Swift-1.5-Qwen3.8-27B IQ3_S-mtp via llama.cpp + Aider, MTP enabled, Q8 KV, 16K, reasoning medium, solo
- **OFFICIAL FULL-SUITE PASS: 3 / 3**
- **UBSAN-ONLY PASS (ASan NOT RUN): 0 / 3**

| Task | Baseline | Aider | Oracle | Repository tests | Result | Seconds |
|---|---|---:|---|---|---|---:|
| 01-engine-job-overflow | FAIL | 0 | PASS | PASS | **PASS** | 108.9 |
| 02-real-save-truncation | FAIL | 0 | PASS | PASS | **PASS** | 141.0 |
| 03-region-metadata-hardening | FAIL | 0 | PASS | PASS | **PASS** | 57.1 |

PASS = real tracked source changed, no other files changed, baseline fails, independent oracle passes, and full repository tests pass.
Every task starts from the same pinned local commit. No reviewer, no Codex, no push, no commits, and no device tests.
PASS_UBSAN_ONLY = independent oracle and all repository tests passed with UBSan, but ASan was NOT RUN; not an official full-suite PASS.
Repo-wide tests run inside rootless Podman with no network. AI/Aider itself still runs under normal WSL user permissions (not yet a fully sandboxed agent).
Results are local; inspect each task directory for patched sources and full private logs. Do not upload entire logs/source without checking for private content.
