# G14 local Lead AI: real RO-Miyoo source fixes (2026-11-30)

## Purpose

Record **observed** local validation results for the AI development tooling merged
through PR #186. This is a read-only evidence handoff, **not** a source fix, a
claim of production readiness, or evidence of tests on a Miyoo Mini Plus.
Current role and task rules are in [the autonomous team contract](AUTONOMOUS_TEAM_CONTRACT.md);
the benchmark's model names and outcomes remain historical evidence only.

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

## Swift 27B MTP follow-up: same three RO-Miyoo tasks

A second G14 run on 2026-11-30 used **Swift-1.5-Qwen3.8-27B
GSQ-RCO IQ3_S-mtp** via the same llama.cpp b12845 + Aider workflow,
with a *model-optimized* profile: MTP speculative decoding (max 3 draft
tokens), Q8_0 key/value KV cache, Flash Attention, 16,384-token slot,
medium reasoning effort, and `-ngl 99` CUDA offload. This was intended
to find the **best practical local Lead AI**, not to force identical
inference settings across architectures.

Local Swift report:
`~/miyoo-real3-runs/20261130-110254-acab51/RESULTS.md`.
Reported run state: **COMPLETE**; repository commit:
`5ef21efac7679952c05834e5ed1ca60d00135220`;
ASan sanity probe PASS; selected sanitizer mode `asan-nopie`;
initial repository tests PASS.

| Task | Inkling (seconds) | Swift optimized (seconds) | Both full-suite |
| --- | ---: | ---: | --- |
| 01 — job HP/SP overflow | 84.8 | 108.9 | PASS |
| 02 — truncated ROMS save | 130.1 | 141.0 | PASS |
| 03 — malformed region/NPC metadata | 121.2 | 57.1 | PASS |
| **Sum of task durations** | **336.1** | **307.0** | **3/3 each** |

Swift's reported sum was 29.1 seconds less, a reduction of 8.7%
relative to Inkling's time. Inkling was faster on two tasks;
Swift was markedly faster on the third. These times include the
benchmark task workflows, not isolated token-generation throughput.

The Swift check found that each baseline failed, each run edited exactly
one permitted tracked source file, each independent offline-Podman oracle
passed, and the existing ASan-enabled repository suite passed.
Aider exited 0 on all three. No Reviewer/Codex, automated commits, push,
merge, or physical Miyoo tests. The observed RTX 5080 load was
approximately 93% with 12,786 MiB VRAM allocated while the model
was working. This confirms GPU activity but **does not alone prove**
all layers were offloaded or quantify MTP acceptance/speedup.

**Interpretation:** Two strong candidates, not an established winner
in code quality or robustness. Three small real-code repair tasks
at one attempt per model are insufficient for an overall ranking.
Additional unseen, harder multi-file and regression-focused tasks,
repeated trials, review quality and wall-clock measurements are needed.

The Swift-generated patches also remain **local benchmark artifacts**
and are **not submitted by this evidence PR**. The code PRs #197–#199
represent the *previous Inkling-generated* source fixes; independent
review and PR-branch tests are required before merge. This benchmark
does not demonstrate gameplay/device correctness.
