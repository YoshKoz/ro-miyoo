# Batch B — five bounded tooling work packages

Reservation issue #89. Based on main d9be81ed53b16551becd1ca6abd17eaf8465c219 after reviewed merges #88/#90.

- QA-024: manifest shape, entry keys, SHA-256 format, integer byte sizes, actual size validation.
- QA-025: canonical data/raw and data/conv paths only; reject traversal and all symlink components, including internal parent links.
- QA-026: hash in 64 KiB chunks, verified with a 2.8 MB synthetic fixture that forbids Path.read_bytes.
- QA-027: local-only stager, plan by default, explicit --apply. Verify all selected source files before writing; refuse overwrites, verify hashes during streaming, atomic no-overwrite hard-link publication per file. Existing identical targets are skipped. No downloads/Git add/client inputs in this PR. This is a local trusted-directory helper, not a security boundary against hostile concurrent directory renames. A later I/O failure can leave earlier verified files staged; it reports their names and never rolls them back or deletes existing files.
- QA-028: board finish moves to review, not done; already-done cards remain unchanged. Documentation and regressions aligned.

Each checker defect and the board transition failed before its fix; the missing stager was explicitly recorded as unavailable before implementation (not an existing bug). See package-results and package logs. Final tests recorded below in executions.json and stdout/stderr, including normal/-O tooling tests, scanner regressions, GCC/Clang strict standard suites, direct hostcheck runs, board consistency and a runtime-input dry-run. No model/config/engine/gameplay/assets changed; primary repositories untouched. Physical and native Windows checks are not implied. Five cards remain review pending this PR's approved merge.

Final result: all 19 recorded collection/integration executions PASS. Checker 6 tests, board 20 tests, scanner 12 tests, stager 8 tests after extra review; each also run with Python -O. Original pre-review stager 5-test runs retained separately, not counted as current 8-test coverage. GCC/Clang standard suites -Werror PASS with no compiler warnings; both direct hostcheck runs PASS (the previously fixed putenv macro is already present on this main). No external hostcheck wrapper used or original failure hidden.

Additional stager regressions verified a source changed after preflight is rejected without publishing, a destination arriving late is never overwritten, and raw inputs require explicit --all. A real read-only plan verified the 19 existing private runtime inputs: READY, planned=19, copied=0. The absent-source refusal returned actual BLOCKED/77; its negative-test harness PASS means expected refusal, not available inputs.

Usage from repository root: python3 tools/stage_local_client_inputs.py --source /path/to/owned-input-pack (plan only). Add --apply to stage verified runtime audio locally. --all additionally selects raw reconversion inputs. Then python3 tools/check_local_client_inputs.py. Never commit private inputs.
