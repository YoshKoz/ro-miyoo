#!/bin/sh
# Onion OS launcher for RO Miyoo. Runs from the app folder, logs to log.txt (earlier sessions: log.<n>.txt).
# Pauses MainUI; lib/ holds the shared libraries the firmware does not supply, including the EGL loader stub.
# Sound: the SDL port plays through MI_AO directly, which Onion's audioserver holds while an app runs, so the
# audioserver is stopped for the game and restarted afterwards the way .tmp_update/runtime.sh starts it.
cd "$(dirname "$0")" || exit 1
export LD_LIBRARY_PATH="$PWD/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH"
# Keep the previous session's log and evidence trace: a relaunch after a crash or a save/reload test must
# not erase them. The trace is what a hand-play pass leaves behind for QA-001..003 and DEV-004..006.
n=1
while [ -f "log.$n.txt" ]; do n=$((n + 1)); done
[ -f log.txt ] && mv log.txt "log.$n.txt"
[ -f trace.jsonl ] && mv trace.jsonl "trace.$n.jsonl"
{
    echo "=== $(date) ==="
    echo "cpu governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)"
    echo "cpu freq kHz: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)"
    grep -E '^(MemTotal|MemFree|MemAvailable|Buffers|Cached|SwapTotal|SwapFree):' /proc/meminfo
} > log.txt 2>&1
MAINUI=$(pidof MainUI)
[ -n "$MAINUI" ] && kill -STOP "$MAINUI"
AUDIOSERVER=$(pidof audioserver)
if [ -n "$AUDIOSERVER" ]; then
    kill "$AUDIOSERVER"
    sleep 0.3
fi
./ro_miyoo --trace trace.jsonl >> log.txt 2>&1
rc=$?
{
    echo "=== post-exit meminfo ==="
    grep -E '^(MemTotal|MemFree|MemAvailable|Buffers|Cached|SwapTotal|SwapFree):' /proc/meminfo
} >> log.txt 2>&1
echo "exit code: $rc" >> log.txt
if [ -n "$AUDIOSERVER" ] && [ -z "$(pidof audioserver)" ]; then
    # same volume formula as start_audioserver in runtime.sh
    defvol=$(/customer/app/jsonval vol | awk '{ printf "%.0f\n", 48 * (log(1 + $1) / log(10)) - 60 }')
    /mnt/SDCARD/miyoo/app/audioserver "$defvol" > /dev/null 2>&1 &
fi
[ -n "$MAINUI" ] && kill -CONT "$MAINUI"
sync
