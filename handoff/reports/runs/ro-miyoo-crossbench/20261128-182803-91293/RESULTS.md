# RO Miyoo — cross-model real-source Aider benchmark

- Source commit: `5ef21efac7679952c05834e5ed1ca60d00135220`
- Duration: 120.1 minutes; status: **COMPLETE_MIN_DURATION**
- Only PKG-007 host startup telemetry; NO device, gameplay or private assets.
- Tests: existing `tools/test_startup_gate.py` + trusted failing regression, normal and Python `-O` in offline verifier.
- Reviewers: Qwen and Swift cross-review; Gemma used where coder is Qwen or Swift.
- No GitHub actions, no commits, no merges. Output patches require human inspection and full build gates.

| Coder | Trials | Verified candidates | Both reviews accepted |
|---|---:|---:|---:|
| qwen | 25 | 0 | 0 |
| swift | 24 | 24 | 24 |
| deepseek | 24 | 0 | 0 |

## Trial outcomes

| ID | Status | Seconds |
|---|---|---:|
| r01-C01-deepseek | INVALID_EDIT | 83.6 |
| r01-C01-qwen | INVALID_EDIT | 28.0 |
| r01-C01-swift | PASS_REVIEWED | 108.9 |
| r01-C02-deepseek | INVALID_EDIT | 76.5 |
| r01-C02-qwen | INVALID_EDIT | 25.4 |
| r01-C02-swift | PASS_REVIEWED | 92.4 |
| r01-C03-deepseek | MODEL_TIMEOUT | 180.7 |
| r01-C03-qwen | VERIFY_FAIL | 15.8 |
| r01-C03-swift | PASS_REVIEWED | 121.7 |
| r01-C04-deepseek | MODEL_TIMEOUT | 180.5 |
| r01-C04-qwen | INVALID_EDIT | 84.5 |
| r01-C04-swift | PASS_REVIEWED | 96.3 |
| r01-C05-deepseek | INVALID_EDIT | 29.7 |
| r01-C05-qwen | INVALID_EDIT | 107.4 |
| r01-C05-swift | PASS_REVIEWED | 116.4 |
| r01-C06-deepseek | INVALID_EDIT | 149.9 |
| r01-C06-qwen | INVALID_EDIT | 37.8 |
| r01-C06-swift | PASS_REVIEWED | 186.6 |
| r02-C01-deepseek | INVALID_EDIT | 82.8 |
| r02-C01-qwen | INVALID_EDIT | 29.9 |
| r02-C01-swift | PASS_REVIEWED | 101.9 |
| r02-C02-deepseek | INVALID_EDIT | 81.5 |
| r02-C02-qwen | INVALID_EDIT | 25.3 |
| r02-C02-swift | PASS_REVIEWED | 85.5 |
| r02-C03-deepseek | MODEL_TIMEOUT | 180.8 |
| r02-C03-qwen | VERIFY_FAIL | 18.5 |
| r02-C03-swift | PASS_REVIEWED | 112.4 |
| r02-C04-deepseek | MODEL_TIMEOUT | 180.5 |
| r02-C04-qwen | INVALID_EDIT | 111.0 |
| r02-C04-swift | PASS_REVIEWED | 121.4 |
| r02-C05-deepseek | INVALID_EDIT | 40.2 |
| r02-C05-qwen | INVALID_EDIT | 73.1 |
| r02-C05-swift | PASS_REVIEWED | 193.8 |
| r02-C06-deepseek | MODEL_TIMEOUT | 180.8 |
| r02-C06-qwen | INVALID_EDIT | 40.4 |
| r02-C06-swift | PASS_REVIEWED | 215.7 |
| r03-C01-deepseek | INVALID_EDIT | 94.6 |
| r03-C01-qwen | INVALID_EDIT | 41.5 |
| r03-C01-swift | PASS_REVIEWED | 120.6 |
| r03-C02-deepseek | INVALID_EDIT | 79.5 |
| r03-C02-qwen | INVALID_EDIT | 27.0 |
| r03-C02-swift | PASS_REVIEWED | 104.7 |
| r03-C03-deepseek | MODEL_TIMEOUT | 180.4 |
| r03-C03-qwen | VERIFY_FAIL | 18.7 |
| r03-C03-swift | PASS_REVIEWED | 113.0 |
| r03-C04-deepseek | MODEL_TIMEOUT | 180.5 |
| r03-C04-qwen | INVALID_EDIT | 41.8 |
| r03-C04-swift | PASS_REVIEWED | 104.5 |
| r03-C05-deepseek | INVALID_EDIT | 33.6 |
| r03-C05-qwen | INVALID_EDIT | 107.8 |
| r03-C05-swift | PASS_REVIEWED | 116.9 |
| r03-C06-deepseek | INVALID_EDIT | 148.0 |
| r03-C06-qwen | INVALID_EDIT | 39.7 |
| r03-C06-swift | PASS_REVIEWED | 175.4 |
| r04-C01-deepseek | INVALID_EDIT | 97.1 |
| r04-C01-qwen | INVALID_EDIT | 28.2 |
| r04-C01-swift | PASS_REVIEWED | 105.1 |
| r04-C02-deepseek | INVALID_EDIT | 82.0 |
| r04-C02-qwen | INVALID_EDIT | 26.8 |
| r04-C02-swift | PASS_REVIEWED | 125.7 |
| r04-C03-deepseek | MODEL_TIMEOUT | 180.5 |
| r04-C03-qwen | VERIFY_FAIL | 18.7 |
| r04-C03-swift | PASS_REVIEWED | 142.9 |
| r04-C04-deepseek | MODEL_TIMEOUT | 180.6 |
| r04-C04-qwen | INVALID_EDIT | 50.8 |
| r04-C04-swift | PASS_REVIEWED | 156.4 |
| r04-C05-deepseek | INVALID_EDIT | 35.5 |
| r04-C05-qwen | INVALID_EDIT | 33.4 |
| r04-C05-swift | PASS_REVIEWED | 168.2 |
| r04-C06-deepseek | INVALID_EDIT | 163.1 |
| r04-C06-qwen | INVALID_EDIT | 40.4 |
| r04-C06-swift | PASS_REVIEWED | 207.2 |
| r05-C01-qwen | INVALID_EDIT | 31.1 |
