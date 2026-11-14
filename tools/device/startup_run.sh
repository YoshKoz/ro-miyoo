#!/bin/sh
# Usage: startup_run.sh <map.rmap> <duration-ms>
#
# One isolated runtime/startup attempt (QA-017). The case directory is single use (session.sh refuses an existing
# one), the save belongs to the case and is created fresh with --new, and the game bounds itself with --run-ms while
# session.sh enforces the hard deadline and proves cleanup. The caller judges the log with tools/startgate.py.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
# shellcheck source=tools/device/session.sh
. "$HERE/session.sh"
session_begin
export LD_LIBRARY_PATH="$RO_APP/lib:/config/lib:/customer/lib:${LD_LIBRARY_PATH:-}"
map=$1
duration=$2
: "${RO_BINARY_SHA:?}"
[ "$(sha256sum ./ro_miyoo | cut -d' ' -f1)" = "$RO_BINARY_SHA" ] || exit 1
[ ! -e "$RO_CASE/game.log" ] || exit 125
# Never inherit a save: this attempt creates its own under the case directory.
[ ! -e "$RO_CASE/save.dat" ] || exit 125
printf 'run: %s\n' "$RO_RUN_ID" > "$RO_CASE/game.log"
session_spawn ./ro_miyoo --assets "$RO_APP/assets" --map "$map" --save-path "$RO_CASE/save.dat" --new \
    --run-ms "$duration" >> "$RO_CASE/game.log" 2>&1
game=$CHILD
printf '%s %s\n' "$game" "$(proc_start "$game")" > "$RO_CASE/game.pid"
rc=0
session_wait "$game" || rc=$?
printf 'exit code: %s\n' "$rc" >> "$RO_CASE/game.log"
# The candidate may not change under us; a swapped binary invalidates the attempt.
[ "$(sha256sum ./ro_miyoo | cut -d' ' -f1)" = "$RO_BINARY_SHA" ] || exit 1
cat "$RO_CASE/game.log"
exit "$rc"
