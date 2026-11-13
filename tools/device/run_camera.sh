#!/bin/sh
# Device-side run wrapper for the camera round.
# args: <logfile> [ro_miyoo args...]
# Same launcher policy for every angle: pause MainUI, stop audioserver, run the
# installed candidate, restore. The header records governor/frequency/memory.
logf=$1; shift
cd /mnt/SDCARD/App/ROMiyoo || exit 1
export LD_LIBRARY_PATH="$PWD/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH"
{
    echo "=== $(date) ==="
    echo "cpu governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)"
    echo "cpu freq kHz: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)"
    echo "launch: ./ro_miyoo $*"
    grep -E '^(MemTotal|MemAvailable|SwapTotal|SwapFree):' /proc/meminfo
} > "$logf" 2>&1
MAINUI=$(pidof MainUI)
# never leave MainUI stopped (a frozen menu) when this wrapper is interrupted or its ssh session drops
trap '[ -n "$MAINUI" ] && kill -CONT "$MAINUI" 2>/dev/null' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
[ -n "$MAINUI" ] && kill -STOP "$MAINUI"
AUDIOSERVER=$(pidof audioserver)
if [ -n "$AUDIOSERVER" ]; then kill "$AUDIOSERVER"; sleep 0.3; fi
./ro_miyoo "$@" >> "$logf" 2>&1
rc=$?
echo "exit code: $rc" >> "$logf"
if [ -n "$AUDIOSERVER" ] && [ -z "$(pidof audioserver)" ]; then
    defvol=$(/customer/app/jsonval vol | awk '{ printf "%.0f\n", 48 * (log(1 + $1) / log(10)) - 60 }')
    /mnt/SDCARD/miyoo/app/audioserver "$defvol" > /dev/null 2>&1 &
fi
sync
exit $rc
