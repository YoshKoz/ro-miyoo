#!/usr/bin/env bash
# User-local Miyoo SDK bootstrap. Default action is a read-only plan.
set -euo pipefail
exec python3 "$(dirname "$0")/setup_wsl.py" "$@"
