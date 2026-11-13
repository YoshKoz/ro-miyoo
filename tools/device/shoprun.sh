#!/bin/sh
# Usage: shoprun.sh <fixture> <duration-ms> [keytap args...]
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
# shellcheck source=tools/device/session.sh
. "$HERE/session.sh"
session_begin
fixture=$1; duration=$2; map=$3; shift 3
cp "$fixture" "$RO_CASE/save.dat"
cp "$fixture" "$RO_CASE/input.dat"
session_spawn "$HERE/run_camera.sh" "$map" "$duration" 0
camera=$CHILD
sleep "${RO_START_DELAY:-14}"
if [ "$#" -gt 0 ]; then
    session_spawn ./keytap 600 "$@"
    keys=$CHILD
    session_wait "$keys" || exit $?
fi
session_spawn ./keytap 600 97
keys=$CHILD
session_wait "$keys" || exit $?
rc=0
session_wait "$camera" || rc=$?
exit "$rc"
