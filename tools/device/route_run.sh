#!/bin/sh
# Commands are a finite, owner-reviewed file. A state snapshot is not route acceptance.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
# shellcheck source=tools/device/session.sh
. "$HERE/session.sh"
session_begin
fixture=$1; duration=$2; commands=$3; map=$4
cp "$fixture" "$RO_CASE/save.dat"
cp "$fixture" "$RO_CASE/input.dat"
session_spawn "$HERE/run_camera.sh" "$map" "$duration" 0
camera=$CHILD
sleep "${RO_START_DELAY:-14}"
while [ ! -s "$RO_CASE/game.pid" ]; do
    [ "$(date +%s)" -lt "$RO_DEADLINE" ] || exit 124
    sleep 1
done
read -r ROD_PID ROD_START < "$RO_CASE/game.pid"
proc_live "$ROD_PID" "$ROD_START" || exit 1
export ROD_PID ROD_START
# BusyBox ash does not hand a function-call stdin redirection to the background
# child, so `session_spawn ./rod < file` gave rod an empty stdin: it answered
# nothing and exited 0, which the validator rightly rejected. Redirect inside
# the child instead; exec keeps the registered PID.
# shellcheck disable=SC2016  # $1 must be expanded by the child shell, not here.
session_spawn sh -c 'exec ./rod < "$1"' sh "$commands" > "$RO_CASE/driver.jsonl" 2> "$RO_CASE/driver.stderr"
driver=$CHILD
rc=0
session_wait "$driver" || rc=$?
printf 'driver exit: %s\n' "$rc" >> "$RO_CASE/status"
[ "$rc" = 0 ] || exit "$rc"
session_spawn ./keytap 600 97
keys=$CHILD
session_wait "$keys" || exit $?
session_wait "$camera" || exit $?
