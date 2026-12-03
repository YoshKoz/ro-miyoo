# RO Miyoo — laptop diagnose (2 uur)

- Moment: 2026-11-26T20:01:31+01:00
- Werkruimte: `/home/g14/projects/ro-ai-work/ro-miyoo`
- Originele checkout: `/home/g14/projects/ro-miyoo` (**alleen Git-status, geen wijzigingen**)
- Verstreken: 4862 seconden
- Geplande duur: 7200 seconden

## Resultaten

| Test | Status | Exitcode | Duur | Log |
|---|---|---:|---:|---|
| PRECONDITION | **PASS** | None | 0s | `logs/PRECONDITION.log` |
| ai_git_status | **PASS** | 0 | 0.0s | `logs/ai_git_status.log` |
| originele_git_status | **PASS** | 0 | 0.0s | `logs/originele_git_status.log` |
| github_remote | **PASS** | 0 | 0.5s | `logs/github_remote.log` |
| github_issue_161 | **PASS** | 0 | 0.4s | `logs/github_issue_161.log` |
| git_version | **PASS** | 0 | 0.0s | `logs/git_version.log` |
| node_npm | **PASS** | 0 | 0.5s | `logs/node_npm.log` |
| python_uv | **FAIL** | 127 | 0.1s | `logs/python_uv.log` |
| compilers | **PASS** | 0 | 0.1s | `logs/compilers.log` |
| sdl_libs | **PASS** | 0 | 0.0s | `logs/sdl_libs.log` |
| python_conversion_libs | **FAIL** | 1 | 0.1s | `logs/python_conversion_libs.log` |
| qemu_version | **PASS** | 0 | 0.0s | `logs/qemu_version.log` |
| opencode_version | **PASS** | 0 | 0.3s | `logs/opencode_version.log` |
| ollama_list | **PASS** | 0 | 0.0s | `logs/ollama_list.log` |
| ollama_gpu_status | **PASS** | 0 | 0.0s | `logs/ollama_gpu_status.log` |
| data_grf | **PASS** | None | 0s | `logs/data_grf.log` |
| rathena | **BLOCKED** | None | 0s | `logs/rathena.log` |
| extractor | **BLOCKED** | None | 0s | `logs/extractor.log` |
| desktop_runner_comparison | **NOT RUN** | None | 0s | `logs/desktop_runner_comparison.log` |
| opencode_config | **PASS** | None | 0s | `logs/opencode_config.log` |
| sdk_verify | **PASS** | 0 | 0.6s | `logs/sdk_verify.log` |
| gcc_game_tests | **PASS** | 0 | 25.5s | `logs/gcc_game_tests.log` |
| clang_game_tests | **PASS** | 0 | 22.6s | `logs/clang_game_tests.log` |
| gcc_hostcheck | **PASS** | 0 | 49.5s | `logs/gcc_hostcheck.log` |
| clang_hostcheck | **PASS** | 0 | 45.6s | `logs/clang_hostcheck.log` |
| arm_qemu_tests | **PASS** | 0 | 8.6s | `logs/arm_qemu_tests.log` |
| opencode_qwen_smoke | **PASS** | 0 | 65.3s | `logs/opencode_qwen_smoke.log` |
| ollama_qwen_reasoning | **FAIL** | 0 | 2.7s | `logs/ollama_qwen_reasoning.log` |
| ollama_gpu_qwen | **PASS** | 0 | 0.0s | `logs/ollama_gpu_qwen.log` |
| ollama_gemma_review | **FAIL** | 0 | 15.4s | `logs/ollama_gemma_review.log` |
| ollama_gpu_gemma | **PASS** | 0 | 0.0s | `logs/ollama_gpu_gemma.log` |
| real_map_conversion | **BLOCKED** | None | 0s | `logs/real_map_conversion.log` |
| cycle01_gcc_tests | **PASS** | 0 | 26.9s | `logs/cycle01_gcc_tests.log` |
| cycle01_git_clean | **PASS** | 0 | 0.0s | `logs/cycle01_git_clean.log` |
| cycle01_qwen | **FAIL** | 0 | 13.7s | `logs/cycle01_qwen.log` |
| cycle01_gemma | **FAIL** | 0 | 10.5s | `logs/cycle01_gemma.log` |
| cycle02_gcc_tests | **PASS** | 0 | 25.5s | `logs/cycle02_gcc_tests.log` |
| cycle02_git_clean | **PASS** | 0 | 0.0s | `logs/cycle02_git_clean.log` |
| cycle02_qwen | **FAIL** | 0 | 10.1s | `logs/cycle02_qwen.log` |
| cycle02_gemma | **FAIL** | 0 | 12.6s | `logs/cycle02_gemma.log` |
| cycle02_arm_qemu | **PASS** | 0 | 8.8s | `logs/cycle02_arm_qemu.log` |
| cycle03_gcc_tests | **PASS** | 0 | 25.5s | `logs/cycle03_gcc_tests.log` |
| cycle03_git_clean | **PASS** | 0 | 0.0s | `logs/cycle03_git_clean.log` |
| cycle03_qwen | **FAIL** | 0 | 10.1s | `logs/cycle03_qwen.log` |
| cycle03_gemma | **FAIL** | 0 | 11.7s | `logs/cycle03_gemma.log` |
| cycle04_gcc_tests | **PASS** | 0 | 25.9s | `logs/cycle04_gcc_tests.log` |
| cycle04_git_clean | **PASS** | 0 | 0.0s | `logs/cycle04_git_clean.log` |
| cycle04_qwen | **FAIL** | 0 | 10.1s | `logs/cycle04_qwen.log` |
| cycle04_gemma | **FAIL** | 0 | 12.5s | `logs/cycle04_gemma.log` |
| cycle04_arm_qemu | **PASS** | 0 | 9.0s | `logs/cycle04_arm_qemu.log` |
| cycle05_gcc_tests | **PASS** | 0 | 25.9s | `logs/cycle05_gcc_tests.log` |
| cycle05_git_clean | **PASS** | 0 | 0.0s | `logs/cycle05_git_clean.log` |
| cycle05_qwen | **FAIL** | 0 | 10.1s | `logs/cycle05_qwen.log` |
| cycle05_gemma | **FAIL** | 0 | 11.9s | `logs/cycle05_gemma.log` |
| cycle06_gcc_tests | **PASS** | 0 | 25.9s | `logs/cycle06_gcc_tests.log` |
| cycle06_git_clean | **PASS** | 0 | 0.0s | `logs/cycle06_git_clean.log` |
| cycle06_qwen | **FAIL** | 0 | 10.4s | `logs/cycle06_qwen.log` |
| cycle06_gemma | **FAIL** | 0 | 11.9s | `logs/cycle06_gemma.log` |
| cycle06_arm_qemu | **PASS** | 0 | 8.9s | `logs/cycle06_arm_qemu.log` |
| cycle07_gcc_tests | **PASS** | 0 | 25.6s | `logs/cycle07_gcc_tests.log` |
| cycle07_git_clean | **PASS** | 0 | 0.0s | `logs/cycle07_git_clean.log` |
| cycle07_qwen | **FAIL** | 0 | 10.5s | `logs/cycle07_qwen.log` |
| cycle07_gemma | **FAIL** | 0 | 12.8s | `logs/cycle07_gemma.log` |
| cycle08_gcc_tests | **PASS** | 0 | 25.9s | `logs/cycle08_gcc_tests.log` |
| cycle08_git_clean | **PASS** | 0 | 0.0s | `logs/cycle08_git_clean.log` |
| cycle08_qwen | **FAIL** | 0 | 10.4s | `logs/cycle08_qwen.log` |
| cycle08_gemma | **FAIL** | 0 | 11.9s | `logs/cycle08_gemma.log` |
| cycle08_arm_qemu | **PASS** | 0 | 8.9s | `logs/cycle08_arm_qemu.log` |

## Opmerkingen

- PASS betekent exitcode 0 en waar mogelijk inhoudelijk gecontroleerde uitvoer.
- FAIL betekent een daadwerkelijk mislukte opdracht. BLOCKED/NOT RUN betekent dat een voorwaarde ontbreekt.
- Host/ARM-QEMU-tests bewijzen **geen** echte Miyoo-FPS of fysieke werking.
- Een echte desktopvergelijking is alleen mogelijk als desktopconfiguratie en runnerinformatie apart beschikbaar zijn.
- `data.grf`, gegenereerde assets en credentialbestanden worden **niet** in het rapport opgenomen.
- De scriptuitvoer is alleen een lokaal diagnoseverslag; logs kunnen paden/metadata bevatten. Controleer ze voordat je ze deelt.
