#!/bin/sh
# Sourced by device wrappers. Only registered children of this fresh case are signalled.
proc_start() { sed 's/.*) //' "/proc/$1/stat" 2>/dev/null | awk '{print $20}'; }
proc_live() {
    [ -n "$2" ] && [ "$(proc_start "$1")" = "$2" ] || return 1
    [ "$(sed 's/.*) //' "/proc/$1/stat" 2>/dev/null | cut -d' ' -f1)" != Z ]
}
session_cleanup() {
    status=$?
    trap - EXIT HUP INT TERM
    bad=0
    # Cover a signal arriving between fork and registration, using only our direct children.
    children=''
    read -r children < "/proc/$$/task/$$/children" || :
    for kid in $children; do
        [ -e "$RO_CASE/pids/$kid" ] && continue
        stamp=$(proc_start "$kid")
        if [ -n "$stamp" ]; then
            printf '%s %s %s\n' "$kid" "$stamp" "$$" > "$RO_CASE/pids/$kid"
        elif kill -0 "$kid" 2>/dev/null; then bad=1; fi
    done
    # Children register before their parent continues; nested wrappers share the registry.
    for entry in "$RO_CASE"/pids/*; do
        [ -f "$entry" ] || continue
        read -r pid born parent < "$entry"
        [ "$SESSION_ROOT" = 1 ] || [ "$parent" = "$$" ] || continue
        if proc_live "$pid" "$born"; then kill -TERM "$pid" 2>/dev/null || :; fi
    done
    for _ in 1 2 3 4 5; do
        live=0
        for entry in "$RO_CASE"/pids/*; do
            [ -f "$entry" ] || continue
            read -r pid born parent < "$entry"
            [ "$SESSION_ROOT" = 1 ] || [ "$parent" = "$$" ] || continue
            if proc_live "$pid" "$born"; then live=1; fi
        done
        [ "$live" = 1 ] || break
        sleep 1
    done
    for entry in "$RO_CASE"/pids/*; do
        [ -f "$entry" ] || continue
        read -r pid born parent < "$entry"
        [ "$SESSION_ROOT" = 1 ] || [ "$parent" = "$$" ] || continue
        if proc_live "$pid" "$born"; then kill -KILL "$pid" 2>/dev/null || :; fi
    done
    for entry in "$RO_CASE"/pids/*; do
        [ -f "$entry" ] || continue
        read -r pid born parent < "$entry"
        [ "$SESSION_ROOT" = 1 ] || [ "$parent" = "$$" ] || continue
        if proc_live "$pid" "$born"; then bad=1; fi
    done
    [ ! -e "$RO_CASE/unidentified" ] || bad=1
    if [ "$bad" = 0 ]; then wait 2>/dev/null || :; fi
    if [ "$SESSION_ROOT" = 1 ]; then
        if [ -n "$UI_PID" ] && proc_live "$UI_PID" "$UI_START"; then
            kill -CONT "$UI_PID" 2>/dev/null || bad=1
        fi
        ps > "$RO_CASE/ps-after.txt"
        # No claim of cleanup success if ownership is lost or a child cannot be stopped.
        [ ! -e "$RO_CASE/unidentified" ] || bad=1
        if [ "$bad" = 0 ] && [ "$(cat "$RO_LOCK/owner" 2>/dev/null)" = "$RO_LOCK_TOKEN" ]; then
            rm "$RO_LOCK/owner" && rmdir "$RO_LOCK" || bad=1
        else bad=1; fi
        if [ "$bad" = 0 ]; then printf 'cleanup: OK\n' >> "$RO_CASE/status"; fi
    fi
    [ "$bad" = 0 ] || status=125
    exit "$status"
}
session_begin() {
    umask 077
    : "${RO_APP:?}" "${RO_CASE:?}" "${RO_RUN_ID:?}"
    RO_LOCK=${RO_LOCK:-/tmp/ro-device.lock}
    SESSION_ROOT=0 UI_PID='' UI_START=''
    cd "$RO_APP" || exit 2
    if [ -n "${RO_LOCK_TOKEN:-}" ]; then
        [ "$(cat "$RO_LOCK/owner" 2>/dev/null)" = "$RO_LOCK_TOKEN" ] || exit 125
        proc_live "$RO_OWNER_PID" "$RO_OWNER_START" || exit 125
        [ -d "$RO_CASE/pids" ] || exit 125
    else
        # A case directory is single use, including after a failed attempt.
        mkdir "$RO_CASE" || exit 125
        mkdir "$RO_CASE/pids" || exit 125
        mkdir "$RO_LOCK" 2>/dev/null || { echo 'BLOCKED: device lock held' >&2; exit 125; }
        SESSION_ROOT=1
        RO_OWNER_PID=$$ RO_OWNER_START=$(proc_start "$$")
        RO_LOCK_TOKEN="$RO_RUN_ID:$$:$RO_OWNER_START"
        RO_DEADLINE=$(($(date +%s) + ${RO_CASE_SECONDS:-180}))
        printf '%s\n' "$RO_LOCK_TOKEN" > "$RO_LOCK/owner"
        printf 'run: %s\n' "$RO_RUN_ID" > "$RO_CASE/status"
    fi
    export RO_LOCK RO_LOCK_TOKEN RO_OWNER_PID RO_OWNER_START RO_APP RO_CASE RO_RUN_ID RO_DEADLINE
    trap session_cleanup EXIT
    trap 'exit 129' HUP
    trap 'exit 130' INT
    trap 'exit 143' TERM
    if [ "$SESSION_ROOT" = 1 ]; then
        ps > "$RO_CASE/ps-before.txt"
        # A lock does not exclude old/manual games. Never kill them or run beside them.
        if pidof ro_miyoo ro_dbg >/dev/null 2>&1; then echo 'BLOCKED: game already running' >&2; exit 125; fi
        UI_PID=$(pidof MainUI 2>/dev/null || :)
        if [ -n "$UI_PID" ]; then
            case "$UI_PID" in *[!0-9]*) echo 'BLOCKED: ambiguous MainUI' >&2; exit 125;; esac
            UI_START=$(proc_start "$UI_PID")
            if ! [ "$UI_PID" -gt 1 ] || ! proc_live "$UI_PID" "$UI_START"; then
                UI_PID=''
                echo 'BLOCKED: invalid MainUI identity' >&2
                exit 125
            fi
            case "$(sed 's/.*) //' "/proc/$UI_PID/stat" | cut -d' ' -f1)" in
                T|t) UI_PID=''; echo 'BLOCKED: MainUI was already stopped' >&2; exit 125 ;;
            esac
            kill -STOP "$UI_PID" || exit 125
        fi
        # Never kill/restart audioserver or reboot. SSH audio remains a separate gate.
    fi
}
session_spawn() {
    "$@" &
    CHILD=$!
    born=$(proc_start "$CHILD")
    if [ -n "$born" ]; then
        printf '%s %s %s\n' "$CHILD" "$born" "$$" > "$RO_CASE/pids/.$CHILD.$$"
        mv "$RO_CASE/pids/.$CHILD.$$" "$RO_CASE/pids/$CHILD"
    elif kill -0 "$CHILD" 2>/dev/null; then
        # Do not release a lock when a live child could not be identified.
        printf 'unidentified child %s\n' "$CHILD" >&2
        touch "$RO_CASE/unidentified"
        exit 125
    fi
}
session_wait() {
    target=$1
    stamp=$(proc_start "$target")
    while proc_live "$target" "$stamp"; do
        [ "$(date +%s)" -lt "$RO_DEADLINE" ] || return 124
        sleep 1
    done
    wait "$target"
}
