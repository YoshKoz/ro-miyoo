#!/bin/sh
# Onion OS launcher for RO Miyoo. Runs from the app folder, logs to log.txt.
# Pauses MainUI; lib/ holds the bundled libs (libEGL/libGLESv2 only because libSDL2.a links them).
cd "$(dirname "$0")" || exit 1
export LD_LIBRARY_PATH="$PWD/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH"
{
    echo "=== $(date) ==="
    echo "cpu governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)"
    echo "cpu freq kHz: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)"
    grep -E '^(MemTotal|MemAvailable|SwapTotal|SwapFree):' /proc/meminfo
} > log.txt 2>&1
MAINUI=$(pidof MainUI)
[ -n "$MAINUI" ] && kill -STOP "$MAINUI"
./ro_miyoo >> log.txt 2>&1
echo "exit code: $?" >> log.txt
[ -n "$MAINUI" ] && kill -CONT "$MAINUI"
sync
