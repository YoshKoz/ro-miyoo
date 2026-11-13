#!/usr/bin/env bash
# devtest.sh: deterministic Miyoo device tests. No model in the loop; every verdict comes from a fixed comparison.
#
#   tools/devtest.sh [--dry-run] <preflight|yaw|shops|route|all>
#
# One executor at a time: it refuses to start while another agent harness runs on this laptop or a game/test runs on
# the device, and holds /tmp/ro-device.lock on the device while it works. It uses its own save copies (--save-path),
# never save.dat. Verdicts: PASS, FAIL, NOT RUN, BLOCKED (+ reason). Logs and results.csv go to
# playtest-results/<date>-devtest/<run id>/.
#
# Needs: ssh alias $DEV_HOST, on the device $APP with ro_miyoo, lib/, assets/, a known-good save $BASE_SAVE and an ARM
# keytap (build tools/device/keytap.c with the Miyoo toolchain). Audio is not restored here: it needs a device restart.
set -euo pipefail

DEV_HOST=${DEV_HOST:-miyoo}
APP=${APP:-/mnt/SDCARD/App/ROMiyoo}
BASE_SAVE=${BASE_SAVE:-save.dat.rotbak}
YAW_MS=${YAW_MS:-75000}
LOCK=/tmp/ro-device.lock
ROOT=$(cd "$(dirname "$0")/.." && pwd)
RUN_ID=$(date -u +%Y%m%dT%H%M%SZ)
OUT=${OUT:-$ROOT/playtest-results/$(date -u +%Y-%m-%d)-devtest/$RUN_ID}
DRY=0
HAVE_LOCK=0
FAILS=0
INCOMPLETE=0

say() { printf '%s\n' "$*"; }
rsh() { ssh -o BatchMode=yes -o ConnectTimeout=8 "$DEV_HOST" "$@"; }

# record <step> <verdict> <detail>: one CSV row, one line on screen
record() {
    local step=$1 verdict=$2 detail=$3
    printf '%s,%s,"%s"\n' "$step" "$verdict" "${detail//\"/\'}" >> "$OUT/results.csv"
    say "$verdict  $step  $detail"
    case $verdict in PASS) ;; FAIL) FAILS=$((FAILS + 1)) ;; *) INCOMPLETE=$((INCOMPLETE + 1)) ;; esac
}

cleanup() {
    if [ "$HAVE_LOCK" = 1 ]; then rsh "rmdir $LOCK" >/dev/null 2>&1 || true; fi
}
trap cleanup EXIT

blocked() {
    record "$1" BLOCKED "$2"
    say "devtest stopped: $2"
    exit 2
}

preflight() {
    # 1. no other agent harness on this laptop (they raced the device before)
    local others
    others=$(pgrep -af 'deepseek-harness|apps/cli/src/bin\.ts|codex app-server|opencode serve' | grep -v pgrep || true)
    if [ -n "$others" ]; then blocked preflight "other agent harness running: $(printf '%s' "$others" | head -n1 | cut -c1-80)"; fi
    # 2. device reachable and idle
    rsh 'echo up' >/dev/null 2>&1 || blocked preflight "device unreachable via ssh $DEV_HOST"
    local busy
    busy=$(rsh "ps | grep -E '[r]o_miyoo|[r]o_dbg|[k]eytap|[r]un_camera|[s]hoprun' | wc -l")
    [ "$busy" = 0 ] || blocked preflight "$busy game/test processes already running on the device"
    if [ "$DRY" = 1 ]; then record preflight "NOT RUN" "dry run, lock not taken"; return; fi
    rsh "mkdir $LOCK" 2>/dev/null || blocked preflight "device lock $LOCK held"
    HAVE_LOCK=1
    # 3. identity and prerequisites
    rsh "cd $APP && sha256sum ro_miyoo && ls $BASE_SAVE keytap >/dev/null && ps && uptime && pidof audioserver MainUI" \
        > "$OUT/device-identity.txt" 2>&1 || blocked preflight "device prerequisites missing (ro_miyoo, $BASE_SAVE, keytap); see device-identity.txt"
    BIN_SHA=$(head -n1 "$OUT/device-identity.txt" | cut -d' ' -f1)
    record preflight PASS "idle device, lock taken, ro_miyoo sha256 ${BIN_SHA:0:12}"
}

push_helpers() {
    local f
    for f in run_camera.sh shoprun.sh; do
        rsh "cat > $APP/$f && chmod +x $APP/$f" < "$ROOT/tools/device/$f"
    done
    rsh "mkdir -p $APP/testsave $APP/devtest"
    local name
    for f in "$ROOT"/tools/device/fixtures/*.dat; do
        name=$(basename "$f")
        rsh "cat > $APP/testsave/$name" < "$f"
    done
}

# yaw: every angle once, same start save, >= 60 s active after the first 10 s window; pass needs rc 0, no crash,
# fps >= 30 and peak VmHWM < 48 MiB
yaw() {
    local y log fps_min windows rc hwm
    for y in 0 1 2 3 4 5 6 7; do
        rsh "cd $APP && cp $BASE_SAVE testsave/yaw$y.dat && ./run_camera.sh devtest/yaw$y.log --save-path testsave/yaw$y.dat --yaw $y --run-ms $YAW_MS >/dev/null 2>&1; true"
        log="$OUT/yaw$y.log"
        rsh "cat $APP/devtest/yaw$y.log" 2>/dev/null | tr -d '\0' > "$log" || true
        windows=$(grep -c '^perf t=' "$log" || true)
        fps_min=$(grep '^perf t=' "$log" | awk -F'[= ]' '{ t = $3 + 0; if (t >= 20) { for (i = 1; i <= NF; i++) if ($i == "fps") { f = $(i + 1) + 0; if (m == "" || f < m) m = f } } } END { print m }')
        rc=$(sed -n 's/^exit code: //p' "$log" | tail -n1)
        hwm=$(grep '^perf t=' "$log" | sed -n 's/.* VmHWM=\([0-9]*\) kB.*/\1/p' | sort -n | tail -n1)
        if grep -q 'Segmentation' "$log"; then record "yaw$y" FAIL "segfault, see yaw$y.log"
        elif [ "${rc:-x}" != 0 ]; then record "yaw$y" FAIL "exit code ${rc:-none}"
        elif [ "$windows" -lt 7 ]; then record "yaw$y" FAIL "only $windows perf windows (< 60 s active)"
        elif [ -z "$hwm" ]; then record "yaw$y" FAIL "no VmHWM in perf lines"
        elif [ "$hwm" -ge 49152 ]; then record "yaw$y" FAIL "peak VmHWM ${hwm} kB >= 48 MiB"
        elif awk -v f="$fps_min" 'BEGIN { exit !(f >= 30) }'; then record "yaw$y" PASS "min fps ${fps_min} over $((windows - 1)) windows after warm-up, peak VmHWM ${hwm} kB"
        else record "yaw$y" FAIL "min fps ${fps_min} < 30"; fi
    done
}

# game_ok <run.txt>: the game itself exited 0 (run_camera.sh logs "exit code: N"; shoprun.sh prints the log tail)
game_ok() { grep -q 'exit code: 0' "$1" && ! grep -q 'Segmentation' "$1"; }
# fresh <before> <after>: the game rewrote the save. A save the game never wrote is a byte copy of its input, and its
# dump would still match an expectation that equals the input (S01, S05, S07), so that must not count as PASS.
fresh() { [ -s "$2" ] && ! cmp -s "$1" "$2"; }

# shops: fixtures next to the Tool Dealer, real UI keys through /dev/input/event0, result read from the game's own save
shops() {
    command -v gcc >/dev/null || { record shops BLOCKED "no host gcc for savetool"; return; }
    mkdir -p "$OUT/shop"
    gcc -std=gnu99 -O1 -I"$ROOT/engine" -o "$OUT/savetool" "$ROOT/engine/core.c" "$ROOT/engine/assets.c" "$ROOT/tools/device/savetool.c" -lm \
        || { record shops BLOCKED "savetool build failed"; return; }
    # Fields use !, not |: read would strip the final | from S05's inv=| assertion.
    # name ! fixture ! map ! keys (B 29, A 57, UP 103, DOWN 108, RIGHT 106) ! expected substrings of the save dump
    # followed by "|" (the end of the dump), so "inv=|" means an empty inventory
    local rows=(
        "S01!shop!prt_in!29 29!zeny=1000 hp=44/44;inv=0:501x3 "
        "S02!shop!prt_in!29 108 108 57 57 29!zeny=900 hp=44/44;inv=0:501x5 "
        "S03!field!prontera!29!zeny=100 hp=44/44;inv=0:501x1 "
        "S04!shop!prt_in!29 106 57 29!zeny=1025 hp=44/44;inv=0:501x2 "
        "S05!poor!prt_in!29 108 108 57 29!zeny=10 hp=44/44;inv=|"
        "S06!full!prt_in!29 108 108 57 103 103 57 29!zeny=4960;611x2"
    )
    local row id fx map keys expect out part ok
    for row in "${rows[@]}"; do
        IFS='!' read -r id fx map keys expect <<< "$row"
        # shellcheck disable=SC2086  # $keys is a deliberate word list
        rsh "cd $APP && RO_LOCK_HELD=1 ./shoprun.sh devtest-$id testsave/fx-$fx.dat $keys" > "$OUT/shop/$id.run.txt" 2>&1 || true
        rsh "cat $APP/shop/devtest-$id.dat" > "$OUT/shop/$id.dat" 2>/dev/null || true
        out=$("$OUT/savetool" dump "$OUT/shop/$id.dat" "$ROOT/assets/maps/$map.rmap" 2>&1 || true)
        printf '%s\n' "$out" > "$OUT/shop/$id.dump.txt"
        ok=1
        IFS=';' read -ra parts <<< "$expect"
        for part in "${parts[@]}"; do case "$out|" in *"$part"*) ;; *) ok=0 ;; esac; done
        if ! game_ok "$OUT/shop/$id.run.txt"; then record "$id" FAIL "game did not exit 0, see shop/$id.run.txt"
        elif ! fresh "$ROOT/tools/device/fixtures/fx-$fx.dat" "$OUT/shop/$id.dat"; then record "$id" FAIL "save missing or not rewritten by the game"
        elif [ "$ok" = 1 ]; then record "$id" PASS "$out"; else record "$id" FAIL "expected [$expect] got [$out]"; fi
    done
    # S07: relaunch from the S02 save, save again, the dump must be identical
    rsh "cd $APP && RO_LOCK_HELD=1 ./shoprun.sh devtest-S07 shop/devtest-S02.dat" > "$OUT/shop/S07.run.txt" 2>&1 || true
    rsh "cat $APP/shop/devtest-S07.dat" > "$OUT/shop/S07.dat" 2>/dev/null || true
    # the relaunch must rewrite the save (tick advances, so the bytes differ) and give the same dump
    if ! game_ok "$OUT/shop/S07.run.txt"; then record S07 FAIL "game did not exit 0, see shop/S07.run.txt"
    elif ! fresh "$OUT/shop/S02.dat" "$OUT/shop/S07.dat"; then record S07 FAIL "save missing or not rewritten by the relaunch"
    elif [ "$("$OUT/savetool" dump "$OUT/shop/S07.dat" "$ROOT/assets/maps/prt_in.rmap")" = "$(cat "$OUT/shop/S02.dump.txt")" ]; then
        record S07 PASS "reload from the S02 save gives the same state"
    else record S07 FAIL "state differs after relaunch"; fi
}

# route: needs the rod driver on the device (reads the live world, presses keys). Without it the step is BLOCKED, not skipped silently.
route() {
    if ! rsh "test -x $APP/rod" 2>/dev/null; then record route BLOCKED "driver $APP/rod missing (build tools/device/rod.c with the Miyoo toolchain)"; return; fi
    # "cd && x &" would background the cd too and leave ./rod in the home directory
    rsh "cd $APP || exit 1
         ./run_camera.sh devtest/route.log --new --save-path testsave/route.dat --run-ms 150000 >/dev/null 2>&1 &
         sleep 14
         printf 'attach\nst\ngo 134 170 warp\nst\nnear 126 123 2\nst\n' | ./rod" > "$OUT/route.rod.txt" 2>&1 || true
    rsh "cd $APP; for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do pidof ro_miyoo >/dev/null || break; ./keytap 600 97 >/dev/null 2>&1; sleep 4; done; true"
    # warp smoke only: every driver step must report ok and the last state must be prt_in
    if grep -q 'no ro_miyoo world' "$OUT/route.rod.txt"; then record route BLOCKED "rod cannot find the live world (layout mismatch), see route.rod.txt"
    elif grep -q '"ok":0' "$OUT/route.rod.txt"; then record route FAIL "a driver step failed, see route.rod.txt"
    elif tail -n1 "$OUT/route.rod.txt" | grep -q '"map":"prt_in"'; then record route PASS "warp smoke: reached prt_in through (134,170); see route.rod.txt"
    else record route FAIL "did not reach prt_in, see route.rod.txt"; fi
}

report() {
    {
        say "# devtest $RUN_ID"
        say ""
        say "Binary sha256: ${BIN_SHA:-unknown}. Host: $(hostname). Device host alias: $DEV_HOST."
        say ""
        say "| step | verdict | detail |"
        say "|---|---|---|"
        while IFS=, read -r step verdict detail; do say "| $step | $verdict | ${detail//|/\\|} |"; done < "$OUT/results.csv"
    } > "$OUT/RESULTS.md"
    say "results: $OUT/RESULTS.md"
}

main() {
    local phase=''
    while [ $# -gt 0 ]; do
        case $1 in --dry-run) DRY=1 ;; *) phase=$1 ;; esac
        shift
    done
    [ -n "$phase" ] || { sed -n '2,13p' "$0"; exit 64; }
    mkdir -p "$OUT"
    : > "$OUT/results.csv"
    preflight
    if [ "$DRY" = 1 ]; then report; return; fi
    push_helpers
    case $phase in
        preflight) ;;
        yaw) yaw ;;
        shops) shops ;;
        route) route ;;
        all) yaw; shops; route ;;
        *) blocked args "unknown phase $phase" ;;
    esac
    report
    # BLOCKED and NOT RUN are not a pass either
    [ "$FAILS" = 0 ] || exit 1
    [ "$INCOMPLETE" = 0 ] || exit 3
}

main "$@"
