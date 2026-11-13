#!/bin/sh
# Usage: run_camera.sh <map> <duration-ms> <yaw> [fixture]
set -eu
# shellcheck source=tools/device/session.sh
. "$(dirname "$0")/session.sh"
session_begin
export LD_LIBRARY_PATH="$RO_APP/lib:/config/lib:/customer/lib:${LD_LIBRARY_PATH:-}"
map=$1; duration=$2; yaw=$3; fixture=${4:-}
if [ -n "$fixture" ]; then
    cp "$fixture" "$RO_CASE/save.dat"
    cp "$fixture" "$RO_CASE/input.dat"
fi
[ -s "$RO_CASE/save.dat" ] || exit 1
: "${RO_BINARY_SHA:?}"
[ "$(sha256sum ./ro_miyoo | cut -d' ' -f1)" = "$RO_BINARY_SHA" ] || exit 1
[ ! -e "$RO_CASE/game.log" ] || exit 125
printf 'run: %s\n' "$RO_RUN_ID" > "$RO_CASE/game.log"
session_spawn ./ro_miyoo --assets "$RO_APP/assets" --map "$map" --save-path "$RO_CASE/save.dat" --run-ms "$duration" --yaw "$yaw" >> "$RO_CASE/game.log" 2>&1
game=$CHILD
printf '%s %s\n' "$game" "$(proc_start "$game")" > "$RO_CASE/game.pid"
rc=0
session_wait "$game" || rc=$?
printf 'exit code: %s\n' "$rc" >> "$RO_CASE/game.log"
[ "$(sha256sum ./ro_miyoo | cut -d' ' -f1)" = "$RO_BINARY_SHA" ] || exit 1
cat "$RO_CASE/game.log"
exit "$rc"
