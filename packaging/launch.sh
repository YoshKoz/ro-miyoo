#!/bin/sh
# Per steward-fu/sdl2 README: ship its SwiftShader libEGL/libGLESv2 and pause MainUI while running.
cd "$(dirname "$0")"
export LD_LIBRARY_PATH="$PWD/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH"
MAINUI=$(pidof MainUI)
[ -n "$MAINUI" ] && kill -STOP $MAINUI
./ro_miyoo > log.txt 2>&1
[ -n "$MAINUI" ] && kill -CONT $MAINUI
