# RO Miyoo — 35 minuten integratie- en duurtest

- Bijgewerkt: 2026-11-26T21:41:29+01:00
- Scriptversie: 1.0
- Verstreken seconden: 935 / 2100
- Broncode (alleen lezen): `/home/g14/projects/ro-ai-work/ro-miyoo`
- Privédata: `/mnt/c/Users/g14/Documents/GitHub/data.grf` (wordt niet meegestuurd)
- Geïsoleerde testcheckout: `/home/g14/ro-data/diagnose35-20261126-212553/checkout`
- PASS = exitcode 0 en eventuele aanvullende inhoudscontrole; FAIL = nonzero of assertie; NOT RUN = overgeslagen; TIMEOUT = taaklimiet; BLOCKED = ontbrekende voorwaarde.
- Host/QEMU-bewijs is geen Miyoo-apparaatmeting.

## Resultaten

| Controle | Status | Exitcode | Tijd | Detail | Log |
|---|---|---:|---:|---|---|
| source_available | **PASS** | None | 0s | AI-worktree gevonden | `logs/source_available.log` |
| source_git_status_begin | **FAIL** | 0 | 0.03s | Inhoudelijke assertie niet gehaald; zie log | `logs/source_git_status_begin.log` |
| original_git_status_begin | **PASS** | 0 | 0.03s |  | `logs/original_git_status_begin.log` |
| grf_header | **PASS** | None | 0s | Event Horizon GRF gevonden (alleen header gelezen) | `logs/grf_header.log` |
| extractor_file | **PASS** | None | 0s | /home/g14/ro-data/extract-grf.mjs | `logs/extractor_file.log` |
| rathena_mob_db | **PASS** | None | 0s | pre-re mob database aanwezig | `logs/rathena_mob_db.log` |
| converted_data | **PASS** | None | 0s | Bestaande geconverteerde kaart /home/g14/ro-data/conversie-test/data/conv | `logs/converted_data.log` |
| sdk_env | **PASS** | None | 0s | /home/g14/toolchains/ro-miyoo/20261120/env.sh | `logs/sdk_env.log` |
| tool_versions | **PASS** | 0 | 1.12s |  | `logs/tool_versions.log` |
| node_extractor_syntax | **PASS** | 0 | 0.06s |  | `logs/node_extractor_syntax.log` |
| rathena_revision | **PASS** | 0 | 0.0s |  | `logs/rathena_revision.log` |
| github_issue_read | **PASS** | 0 | 0.42s |  | `logs/github_issue_read.log` |
| ollama_list | **PASS** | 0 | 0.02s |  | `logs/ollama_list.log` |
| create_isolation | **PASS** | 0 | 0.27s |  | `logs/create_isolation.log` |
| copy_private_assets_isolated | **PASS** | None | 0s | 33 MiB eigen private conversiedata gekopieerd naar geïsoleerde checkout | `` |
| sdk_verify | **PASS** | 0 | 0.62s |  | `logs/sdk_verify.log` |
| gcc_game_tests | **PASS** | 0 | 24.84s |  | `logs/gcc_game_tests.log` |
| clang_game_tests | **PASS** | 0 | 21.82s |  | `logs/clang_game_tests.log` |
| gcc_hostcheck | **PASS** | 0 | 46.35s |  | `logs/gcc_hostcheck.log` |
| clang_hostcheck | **PASS** | 0 | 41.63s |  | `logs/clang_hostcheck.log` |
| arm_qemu_tests | **PASS** | 0 | 8.1s |  | `logs/arm_qemu_tests.log` |
| stage_real_assets | **PASS** | 0 | 0.22s |  | `logs/stage_real_assets.log` |
| content_test | **NOT RUN** | 77 | 3.38s |  | `logs/content_test.log` |
| ui_tests | **FAIL** | 8 | 13.63s |  | `logs/ui_tests.log` |
| mapcheck_help | **PASS** | 0 | 0.03s |  | `logs/mapcheck_help.log` |
| mapcheck_real | **PASS** | 0 | 0.06s |  | `logs/mapcheck_real.log` |
| region_gate_help | **PASS** | 0 | 0.03s |  | `logs/region_gate_help.log` |
| asset_size | **PASS** | 0 | 0.02s |  | `logs/asset_size.log` |
| repo_clean_after_build | **PASS** | 0 | 0.0s |  | `logs/repo_clean_after_build.log` |
| ollama_qwen3.5 | **PASS** | 0 | 7.61s |  | `logs/ollama_qwen3.5.log` |
| gpu_qwen3.5 | **PASS** | 0 | 0.02s |  | `logs/gpu_qwen3.5.log` |
| ollama_gemma4 | **PASS** | 0 | 9.35s |  | `logs/ollama_gemma4.log` |
| gpu_gemma4 | **PASS** | 0 | 0.02s |  | `logs/gpu_gemma4.log` |
| opencode_smoke | **FAIL** | 1 | 1.18s |  | `logs/opencode_smoke.log` |
| source_git_status_after | **PASS** | 0 | 0.0s |  | `logs/source_git_status_after.log` |
| original_git_status_after | **PASS** | 0 | 0.01s |  | `logs/original_git_status_after.log` |
| cycle01_gcc | **PASS** | 0 | 24.68s |  | `logs/cycle01_gcc.log` |
| cycle01_clean | **PASS** | 0 | 0.0s |  | `logs/cycle01_clean.log` |
| cycle01_ollama | **PASS** | 0 | 0.02s |  | `logs/cycle01_ollama.log` |
| cycle02_gcc | **PASS** | 0 | 25.06s |  | `logs/cycle02_gcc.log` |
| cycle02_arm | **PASS** | 0 | 8.15s |  | `logs/cycle02_arm.log` |
| cycle02_clean | **PASS** | 0 | 0.0s |  | `logs/cycle02_clean.log` |
| cycle02_ollama | **PASS** | 0 | 0.02s |  | `logs/cycle02_ollama.log` |
| cycle03_gcc | **PASS** | 0 | 24.91s |  | `logs/cycle03_gcc.log` |
| cycle03_content | **NOT RUN** | 77 | 3.53s |  | `logs/cycle03_content.log` |
| cycle03_clean | **PASS** | 0 | 0.0s |  | `logs/cycle03_clean.log` |
| cycle03_ollama | **PASS** | 0 | 0.02s |  | `logs/cycle03_ollama.log` |
| cycle04_gcc | **PASS** | 0 | 25.01s |  | `logs/cycle04_gcc.log` |
| cycle04_arm | **PASS** | 0 | 8.15s |  | `logs/cycle04_arm.log` |
| cycle04_clean | **PASS** | 0 | 0.0s |  | `logs/cycle04_clean.log` |
| cycle04_ollama | **PASS** | 0 | 0.02s |  | `logs/cycle04_ollama.log` |

## Samenvatting

FAIL: 3, NOT RUN: 2, PASS: 46

De rapportmap bevat uitvoerlogs, geen gekopieerde GRF/RAW/CONV-assets.
Bij een onvoltooide test staan er mogelijk extra gegenereerde bestanden in de aparte checkout; bestaande bronmappen zijn niet gewist.
