#!/usr/bin/env bash
# Host orchestrator; --dry-run never contacts a device.
set -euo pipefail
exec python3 "$(dirname "$0")/devtest.py" "$@"
