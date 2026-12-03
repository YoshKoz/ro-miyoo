# RO Miyoo — cross-model real-source Aider benchmark

- Source commit: `5ef21efac7679952c05834e5ed1ca60d00135220`
- Duration: 5.3 minutes; status: **PILOT_PIPELINE_OK**
- Only PKG-007 host startup telemetry; NO device, gameplay or private assets.
- Tests: existing `tools/test_startup_gate.py` + trusted failing regression, normal and Python `-O` in offline verifier.
- Reviewers: Qwen and Swift cross-review; Gemma used where coder is Qwen or Swift.
- No GitHub actions, no commits, no merges. Output patches require human inspection and full build gates.

| Coder | Trials | Verified candidates | Both reviews accepted |
|---|---:|---:|---:|
| qwen | 1 | 0 | 0 |
| swift | 1 | 1 | 1 |
| deepseek | 1 | 0 | 0 |

## Trial outcomes

| ID | Status | Seconds |
|---|---|---:|
| r01-C01-deepseek | INVALID_EDIT | 93.0 |
| r01-C01-qwen | INVALID_EDIT | 31.6 |
| r01-C01-swift | PASS_REVIEWED | 188.5 |
