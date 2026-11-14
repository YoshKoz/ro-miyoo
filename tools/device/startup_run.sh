#!/bin/sh
# Usage: startup_run.sh <map> <fixture>
# The QA-017 startup gate: run the SDL probe, then the game for a short fixed loop, and stop.
# One isolated start; the wrapper records the ps state before/after and never retries.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
# shellcheck source=tools/device/session.sh
. "$HERE/session.sh"
session_begin
export LD_LIBRARY_PATH="$RO_APP/lib:/config/lib:/customer/lib:${LD_LIBRARY_PATH:-}"
map=$1
fixture=$2
: "${RO_BINARY_SHA:?}"

ps > "$RO_CASE/ps-before.txt" 2>&1 || true
sha_before=$(sha256sum ./ro_miyoo | cut -d' ' -f1)
[ "$sha_before" = "$RO_BINARY_SHA" ] || exit 1

# 1. Probe: version, available drivers, the driver it really opens, one uploaded frame.
session_spawn ./sdlprobe > "$RO_CASE/probe.log" 2> "$RO_CASE/probe.stderr"
probe=$CHILD
probe_rc=0
session_wait "$probe" || probe_rc=$?
printf 'probe exit: %s\n' "$probe_rc" >> "$RO_CASE/status"

# 2. The game itself, five seconds of active loop, own save in the case directory.
RO_CASE_SECONDS=90 sh "$HERE/run_camera.sh" "$map" 5000 0 "$fixture" >> "$RO_CASE/startup.stderr" 2>&1 || true
game_rc=0
if [ -s "$RO_CASE/game.log" ]; then
    game_rc=$(sed -n 's/^exit code: //p' "$RO_CASE/game.log" | tail -n1)
    [ -n "$game_rc" ] || game_rc=99
fi
printf 'game exit: %s\n' "$game_rc" >> "$RO_CASE/status"

# 3. Identity after the run, so a swapped binary cannot be reported as a startup.
sha_after=$(sha256sum ./ro_miyoo | cut -d' ' -f1)
printf 'candidate before: %s\ncandidate after: %s\n' "$sha_before" "$sha_after" >> "$RO_CASE/status"
ps > "$RO_CASE/ps-after.txt" 2>&1 || true
