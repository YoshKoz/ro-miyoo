#!/usr/bin/env bash
# Per-frame cost snapshot for the software renderer: tick, draw (and its sections), copy, present,
# peak RSS — one row per map and camera yaw.
#
# This is the measurement behind docs/perf-budget.md. It is deliberately NOT a hard CI gate: a shared
# runner's noise would make an absolute threshold flaky. It exits non-zero only on a catastrophic
# result (draw time or resident memory far above budget), so it can still be used as a smoke check.
#
#   tools/perf_snapshot.sh                 # the three converted maps, yaws 0..7
#   MAPS="prontera" YAWS="0 4" tools/perf_snapshot.sh
#   PERF_RUN_MS=20000 tools/perf_snapshot.sh
#
# Needs a staged build: `bash build.sh assets && bash build.sh host`. Exit 77 = NOT RUN.
set -euo pipefail
cd "$(dirname "$0")/.."

BIN=${PERF_BIN:-build/ro_host}
ASSETS=${PERF_ASSETS:-assets}
MAPS=${MAPS:-"prontera prt_fild08 prt_in"}
YAWS=${YAWS:-"0 1 2 3 4 5 6 7"}
RUN_MS=${PERF_RUN_MS:-12000}          # the log prints a full `prof` line every 10 s; keep this > 10000
MAX_DRAW_MS=${PERF_MAX_DRAW_MS:-8}    # catastrophic-only ceilings, not budget targets
MAX_RSS_MB=${PERF_MAX_RSS_MB:-200}
SAVE=${PERF_SAVE:-/tmp/ro-perf-snapshot.dat}

if [ ! -x "$BIN" ]; then
    echo "perf_snapshot: $BIN not built (run: bash build.sh assets && bash build.sh host)" >&2
    exit 77
fi
if [ ! -d "$ASSETS/maps" ] || [ ! -d "$ASSETS/db" ]; then
    echo "perf_snapshot: no staged assets in $ASSETS (run: bash build.sh assets)" >&2
    exit 77
fi

# Headless run: the dummy video driver measures the CPU cost of a frame without a compositor or vsync.
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-dummy}
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-dummy}

worst_draw=0
worst_rss=0
bad=0

printf '| map | yaw | tick ms | draw ms | copy ms | present ms | busy_max ms | RSS kB | cells/f | sprites/f |\n'
printf '|---|---|---|---|---|---|---|---|---|---|\n'
for map in $MAPS; do
    [ -f "$ASSETS/maps/$map.rmap" ] || { echo "| $map | - | NOT CONVERTED | | | | | | | |" ; continue; }
    for yaw in $YAWS; do
        out=$("$BIN" --map "$ASSETS/maps/$map.rmap" --assets "$ASSETS" \
                    --run-ms "$RUN_MS" --yaw "$yaw" --new --save-path "$SAVE" 2>&1 || true)
        prof=$(printf '%s\n' "$out" | grep '^prof t=' | tail -1)
        perf=$(printf '%s\n' "$out" | grep '^perf t=' | tail -1)
        if [ -z "$prof" ]; then
            printf '| %s | %s | NO PROF LINE | | | | | | | |\n' "$map" "$yaw"; bad=1; continue
        fi
        read -r tick draw copy present busy rss cells sprites < <(printf '%s\n%s\n' "$prof" "$perf" | awk '
            function val(k,   i, a) {
                for (i = 1; i <= NF; i++)
                    if (index($i, k "=") == 1) { a = $i; sub("^" k "=", "", a); return a }
                return "0"
            }
            /^prof t=/ {
                tick = val("tick"); draw = val("draw"); copy = val("copy"); present = val("present");
                busy = val("busy_max"); sub(/ms$/, "", busy);
                cells = val("cells/frame"); sprites = val("sprites/frame");
            }
            /^perf t=/ { rss = val("VmHWM") }
            END { printf "%.2f %.2f %.2f %.2f %.1f %d %d %s\n", tick, draw, copy, present, busy, rss, cells, sprites }')
        printf '| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |\n' \
            "$map" "$yaw" "$tick" "$draw" "$copy" "$present" "$busy" "$rss" "$cells" "$sprites"
        worst_draw=$(awk -v a="$worst_draw" -v b="$draw" 'BEGIN { print (b > a) ? b : a }')
        worst_rss=$(awk -v a="$worst_rss" -v b="$rss" 'BEGIN { print (b > a) ? b : a }')
    done
done

rm -f "$SAVE"
printf '\nworst draw=%s ms/frame, peak VmHWM=%s kB (budget: 16.7 ms/frame, 48 MB on the device)\n' "$worst_draw" "$worst_rss"

if [ "$bad" -ne 0 ]; then
    echo "perf_snapshot: a run produced no prof line" >&2
    exit 1
fi
if awk -v d="$worst_draw" -v m="$MAX_DRAW_MS" 'BEGIN { exit !(d > m) }'; then
    echo "perf_snapshot: draw ${worst_draw} ms/frame exceeds the catastrophic ceiling ${MAX_DRAW_MS} ms" >&2
    exit 1
fi
if awk -v r="$worst_rss" -v m="$((MAX_RSS_MB * 1024))" 'BEGIN { exit !(r > m) }'; then
    echo "perf_snapshot: peak RSS ${worst_rss} kB exceeds ${MAX_RSS_MB} MB" >&2
    exit 1
fi
echo "perf_snapshot: OK (no catastrophic regression)"
