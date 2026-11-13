#!/usr/bin/env bash
# Host-only review probes. Never invoke main(), SSH, device helpers or the game.
set -euo pipefail
PROJECT=${PROJECT:?Set PROJECT to the reviewed checkout}
source_file=$PROJECT/tools/devtest.sh
[ "$(tail -n1 "$source_file")" = 'main "$@"' ] || exit 64
OUT=$(mktemp -d "$PROJECT/build/devtest-review-XXXXXXXX")
# shellcheck disable=SC1090
source <(sed '$d' "$source_file")
ROOT=$PROJECT
HAVE_LOCK=0
mode=memory
rsh() {
    case "$1" in
        "cat "*"/devtest/yaw"*)
            local t hwm=20480
            [ "$mode" != memory ] || hwm=99999
            for t in 10 20 30 40 50 60 70; do
                printf 'perf t=%s fps=60 VmHWM=%s kB\n' "$t" "$hwm"
            done
            printf 'prof ground cells/frame=0\nexit code: 0\n'
            ;;
        "cd "*"./run_camera.sh devtest/yaw"*) ;;
        "test -x "*"rod") ;;
        *"printf 'attach"*)
            if [ "$mode" = driver-reject ]; then
                printf '{"ok":0}\n{"ok":1,"map":"prt_in"}\n'
            else
                printf '{"ok":1,"map":"prt_in"}\n'
                return 1
            fi
            ;;
        *"pidof ro_miyoo"*) ;;
        *) printf 'Unexpected mocked transport call: %s\n' "$1" >&2; return 97 ;;
    esac
}
reset_case() {
    FAILS=0
    INCOMPLETE=0
    : > "$OUT/results.csv"
}
reset_case
yaw
[ "$FAILS" = 8 ] || exit 1
printf 'CONFIRMED FIX: eight excessive-VmHWM samples rejected.\n'
mode=zero-ground
reset_case
yaw
[ "$FAILS" = 0 ] || exit 1
[ "$(grep -c ',PASS,' "$OUT/results.csv")" = 8 ] || exit 1
printf 'KNOWN LIMIT: eight zero-ground fixtures still pass the timing parser; not render acceptance.\n'
mode=driver-reject
reset_case
route
[ "$FAILS" = 1 ] || exit 1
printf 'CONFIRMED FIX: explicit driver ok=0 rejected despite final prt_in.\n'
mode=driver-exit
reset_case
route
[ "$FAILS" = 0 ] || exit 1
printf 'KNOWN DEFECT: driver exit 1 with plausible final prt_in still passes.\n'
reset_case
record example BLOCKED 'mocked missing prerequisite'
[ "$INCOMPLETE" = 1 ] || exit 1
printf 'CONFIRMED FIX: BLOCKED increments INCOMPLETE; main checks this before success.\n'
row=$(sed -n 's/^ *"\(S05.*\)"$/\1/p' "$source_file")
delimiter=$(sed -n "s/ *IFS='\(.\)' read -r id fx map keys expect.*$/\1/p" "$source_file")
IFS="$delimiter" read -r id fx map keys expect <<< "$row"
[ "$expect" = 'zeny=10 hp=44/44;inv=|' ] || exit 1
empty='zeny=10 hp=44/44 inv='
nonempty='zeny=10 hp=44/44 inv=0:501x1 '
part='inv=|'
case "$empty|" in *"$part"*) ;; *) exit 1 ;; esac
case "$nonempty|" in *"$part"*) exit 1 ;; *) ;; esac
printf 'CONFIRMED FIX: S05 delimiter matches empty inventory, rejects nonempty.\n'
printf 'REVIEW COMPLETE: no device transport executed. Known defects are observations, not passing acceptance.\n'
