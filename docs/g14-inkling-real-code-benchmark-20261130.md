# G14 local Lead AI: real RO-Miyoo source fixes (2026-11-30)

## Purpose

Record **observed** local validation results for the AI development tooling merged
through PR #186. This is a read-only evidence handoff, **not** a source fix, a
claim of production readiness, or evidence of tests on a Miyoo Mini Plus.

## Environment

- Host: G14 laptop, NVIDIA RTX 5080 Laptop GPU (16 GB VRAM), WSL.
- Coder: Inkling-2-Mini GSQ-RCO IQ3_S, solo; llama.cpp b12845 + Aider.
- llama.cpp context slot: 16,384 tokens; Aider output budget: 4,096 tokens.
- GPU support: CUDA 12 runtime and cuBLAS libraries loaded; GPU utilization
  was observed at 94% during inference, with approximately 11,260 MiB VRAM used.
- Repository snapshot used for **each** task:
  `5ef21efac7679952c05834e5ed1ca60d00135220`.
- Independent oracles and repository tests ran in rootless, offline Podman.
  The Aider process ran as the normal WSL user; it was **not** itself sandboxed.

## Results

A baseline defect had to be reproducible before a repair could count. A PASS
required a real edit restricted to one specified tracked source file,
a passing independent oracle, and passing existing repository tests.

| Task | Changed source | Baseline | Independent oracle | Project tests | Result | Time |
| --- | --- | --- | --- | --- | --- | --- |
| 01 — avoid overflow for extreme job VIT/INT | `engine/ro_jobs.c` | FAIL | PASS | PASS | **PASS** | 84.8 s |
| 02 — handle truncated ROMS saves | `tools/ro_save_dump.py` | FAIL | PASS | PASS | **PASS** | 130.1 s |
| 03 — handle corrupt region/NPC metadata | `tools/region_gate.py` | FAIL | PASS | PASS | **PASS** | 121.2 s |

**Official full-suite result: 3/3 PASS.** Sum of the three task times:
336.1 seconds; whole-run elapsed time also included environment checks.

- ASan 12-run runtime probe: **PASS** with `-no-pie`.
- Broad verification: **ASan-enabled**, sanitizer mode `asan-nopie`.
- Original pinned-repository test suite before edits: **PASS**.
- Aider process exit code: 0 for each task.
- No reviewer, Codex, automatic push, commit, or merge.
- No physical Miyoo testing or end-to-end gameplay validation.

## Scope and limitations

The three source edits **were not committed**. They were generated in separate
disposable working copies on the local G14 and are **not included in this PR**.
They should be exported separately, reviewed against current `main`, tested
again there, and submitted as focused source PRs. A PASS on the pinned snapshot
does not certify those patches on the current branch.

The preceding synthetic benchmark reported 10/10 PASS; those small fixtures
are not directly comparable in complexity to the three real-code tasks.
The 3/3 result alone cannot establish that Inkling is the best local Lead AI
without a broader, independently held-out comparison.

## Reproduction and evidence

Local final report (on the G14):
`~/miyoo-real3-runs/20261130-094156-ac7a02/RESULTS.md`.

The test harness was local (`miyoo-real3-solo-v3`); this PR records its reported
outcome only and does not add its local traces, prompts, proprietary assets,
model downloads, save files, or working-copy contents to Git.

For owner review: request the three minimal patches and per-task oracle
evidence before merging any source changes. The hardware/device acceptance
checks remain **NOT RUN**.

## Earlier G14 local-agent gates (27 November 2026)

These earlier local observations complement the tooling merged in #186 but are
**not** a production qualification or claims of full LAB-001–005 coverage:

| Local test | Reported observation | Qualification |
| --- | --- | --- |
| LAB-002 — local Qwen3.5 9B coder + Gemma4 e4b reviewer | **PASS** on second run | First attempt BLOCKED by fixture failure; second report on G14 at `/tmp/ro-miyoo-lab002-20261127-164003/report.json`. |
| LAB-002B — view/review gate | **PASS** in final full run | Earlier negative/reviewer-reliability runs failed or were marked unreliable; negative control rejection was verified. |
| LAB-003 — camera-pairs and direction-wrap C99 cases | **PASS** for two executed cases | Both accepted replacements passed visible and hidden tests with reasoning enabled; this does not imply completion of every case advertised by the LAB-003 PR. |

These are user-supplied local run observations; their full JSON reports have not
been attached to this PR. LAB-004A/B, LAB-005, additional hardware runs and
unreported scenarios remain **NOT VERIFIED** here.
