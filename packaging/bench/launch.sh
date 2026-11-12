#!/bin/sh
# Onion OS launcher for the device benchmark (bench/). Writes results.txt and
# bench_log.txt here. Runs the software 2D benches first (robench, about 55 s),
# then the GLES2/SwiftShader baseline (robench_gl, about 45 s).
cd "$(dirname "$0")" || exit 1
export LD_LIBRARY_PATH="$PWD/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH"
MAINUI=$(pidof MainUI)
[ -n "$MAINUI" ] && kill -STOP "$MAINUI"
{
    echo "=== $(date) ROBench ==="
    echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)" \
         "freq_khz: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)"
    ./robench
    echo "robench exit: $?"
    ./robench_gl
    echo "robench_gl exit: $?"
} > bench_log.txt 2>&1
[ -n "$MAINUI" ] && kill -CONT "$MAINUI"
sync
