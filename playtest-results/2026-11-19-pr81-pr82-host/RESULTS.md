> Historical pre-fix dossier. Latest direct hostcheck proof: [hostcheck fix](../2026-11-19-hostcheck-fix/RESULTS.md). Original attempts below are unchanged.

# PR #81/#82 — Linux/WSL host acceptance dossier

Functional candidate: a6534743b013651868047fbac09f9dd679499120; tree aa3975e311c5a2bcd9a2ab47eb902c0efe85b232.
Reservation: issue #85. This dossier and documentation follow-up change no engine/tool/data/build/CI code; the exact tree comparison is recorded separately in publication.json.

## Executed

- GCC and Clang standard/strict suites: PASS, exit 0; includes existing core/regression/gfx/gameplay/jobs/UI-window/Python sub-suites. These are overlapping collection commands, not additive unique test totals.
- Six explicit decor tests: PASS after approved private NumPy/Pillow installation. Initial dependency failures retained in executions.json; not misreported as test assertions.
- ShellCheck, toolchain pins, Python evidence/startup/device-harness parsers, board tests/check and host Python syntax: PASS.
- Assets stage, host build/smoke, all 14-map content checks (199/199), shops, real UI (32/32) and eight synthetic golden comparisons: PASS.
- Eleven added-map startup/render smoke runs: PASS. Combined with the original-map host/UI runs, all 14 maps were exercised; not every possible route/gameplay sequence was tested.
- Performance host snapshot: all 24 original-map/yaw cells ran; worst draw **0.45 ms/frame**, peak VmHWM **45448 kB**. Host-only result; does not establish Miyoo frame cost or device memory.
- Raw hostcheck: **FAIL, exit 1**, original putenv declaration error retained. GCC and Clang external -D_DEFAULT_SOURCE/-Werror wrapper runs: PASS, exit 0. A workaround is not a raw-command PASS or an upstream code fix.
- ARM/QEMU: **SKIPPED, exit 77**, toolchain/qemu unavailable. No installation attempted.
- Native Windows/MSYS2: **BLOCKED**, original environment unavailable. Main and #81 headless suites passed with both Linux compilers; the Windows UCRT replacement failure was isolated separately in issue #84. All 26 original Windows failures are not proven explained.
- Physical Miyoo/subjective visual acceptance: **NOT RUN**, deferred; three 640x480 host frames captured for review. They do not prove client-perfect geometry. The direct prt_in startup frame includes map-edge void; do not label visual correctness automatically PASS.
- GitHub Actions: budget-blocked statuses remain separate; local evidence does not turn those checks green.

## Decision

**NEEDS OWNER REVIEW**. Executable required Linux/WSL functional coverage is green after approved dependency retries. Raw hostcheck, native Windows, ARM and device limitations remain explicitly open. No main merge and no closure of physical acceptance performed. No automatic billing change. Existing primary WSL and Windows repositories were not modified by the candidate tests.

See coverage.json for final logical coverage and executions.json for ALL attempts with exact argv, cwd, environment, timestamps, exitcodes, timeouts and log hashes. stdout.log/stderr.log preserve the captured output. No repeated full-suite run; only dependency-triggered retries and subsequent map/performance/static work packages.
