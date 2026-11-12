#!/bin/bash
# Superseded: the benchmark is built by build.sh (robench + robench_gl).
#   MIYOO_CROSS=... MIYOO_SYSROOT=... SDLC=... ./build.sh bench
set -euo pipefail
cd "$(dirname "$0")/.." && exec ./build.sh bench
