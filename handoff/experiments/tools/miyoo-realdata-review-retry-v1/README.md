# Review-only rescue for v2 real-data agent run

This version **does not rerun Swift or Podman**. It uses Inkling via the same llama.cpp b12845 setup to review the candidate.patch that already passed the v2 real-data oracle and regression tests.

## Why

Two deliberate bugs were rejected correctly. The positive `good_gate` failed because the original prompt did not specify the types/provenance of `identity`, `runtime`, and `startup`. The revised *input contract* explicitly says these are `bool` results of independent trusted probes; the gate only aggregates results, and it does not itself perform device startup. It expects `APPROVE` for correct AND logic; the two negative controls remain unchanged.

## Existing run

`/home/g14/miyoo-realdata-agent-runs/swift-20261130-132604-6376b2`

## Commands

Unzip in the home directory, then run:

```bash
bash ~/miyoo-realdata-review-retry-v1/retry-review.sh "$HOME/miyoo-realdata-agent-runs/swift-20261130-132604-6376b2"
```

`retry-review.sh` blocks if port 8091 is occupied, the run isn't a failed v2 calibration, or any of the five trusted checks did not PASS. It owns and stops only the Inkling server it launches. It checks hashes of the existing candidate and patch before review.

The original `reviewer_controls.json` and `state.json` are backed up to `reviewer_controls_original.json` and `state_before_review_retry.json` before the new reviewer calibration. It makes a single review-only attempt; no automatic commit or approval is possible if controls fail. If controls pass, Inkling then reviews Swift's actual patch. A reviewer APPROVE is **not** a device test or a production merge approval.

A successful review ends in `HOST_ACCEPTED_REVIEWED_DEVICE_NOT_RUN` and a request for changes ends in `INKLING_REQUESTS_CHANGES`. Both outcomes retain logs and the original evidence.
