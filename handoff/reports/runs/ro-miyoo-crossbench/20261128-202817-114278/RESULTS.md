# RO Miyoo — cross-model real-source Aider benchmark

- Source commit: `5ef21efac7679952c05834e5ed1ca60d00135220`
- Duration: 32.2 minutes; status: **COMPLETE_MIN_DURATION**
- Only PKG-007 host startup telemetry; NO device, gameplay or private assets.
- Tests: existing `tools/test_startup_gate.py` + trusted failing regression, normal and Python `-O` in offline verifier.
- Coder: Swift IQ3_S only. AI reviewer: Qwen2.5-Coder 14B.
- No GitHub actions, no commits, no merges. Output patches require human inspection and full build gates.

| Coder | Trials | Verified candidates | Qwen review accepted |
|---|---:|---:|---:|
| swift | 19 | 15 | 15 |

## Trial outcomes

| ID | Status | Seconds |
|---|---|---:|
| r01-D01-swift | PASS_REVIEWED | 94.6 |
| r01-D02-swift | PASS_REVIEWED | 101.9 |
| r01-D03-swift | PASS_REVIEWED | 119.7 |
| r01-D04-swift | PASS_REVIEWED | 54.0 |
| r01-D05-swift | VERIFY_FAIL | 78.8 |
| r01-D06-swift | PASS_REVIEWED | 59.8 |
| r02-D01-swift | PASS_REVIEWED | 97.0 |
| r02-D02-swift | PASS_REVIEWED | 78.2 |
| r02-D03-swift | PASS_REVIEWED | 102.4 |
| r02-D04-swift | PASS_REVIEWED | 117.5 |
| r02-D05-swift | VERIFY_FAIL | 97.7 |
| r02-D06-swift | PASS_REVIEWED | 94.8 |
| r03-D01-swift | PASS_REVIEWED | 157.2 |
| r03-D02-swift | PASS_REVIEWED | 157.9 |
| r03-D03-swift | MODEL_TIMEOUT | 150.7 |
| r03-D04-swift | PASS_REVIEWED | 90.1 |
| r03-D05-swift | VERIFY_FAIL | 123.5 |
| r03-D06-swift | PASS_REVIEWED | 73.9 |
| r04-D01-swift | PASS_REVIEWED | 80.3 |
