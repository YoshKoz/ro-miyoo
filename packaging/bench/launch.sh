#!/bin/sh
# Onion OS launcher for the M1 benchmark (bench/). Writes results.txt here.
cd "$(dirname "$0")" || exit 1
export LD_LIBRARY_PATH="$PWD/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH"
MAINUI=$(pidof MainUI)
[ -n "$MAINUI" ] && kill -STOP "$MAINUI"
./robench > bench_log.txt 2>&1
[ -n "$MAINUI" ] && kill -CONT "$MAINUI"
sync
