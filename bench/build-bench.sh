#!/bin/bash
# Build the M1 ROBench ELF for the Miyoo Mini Plus (armv7-a hard-float).
# Run from WSL:  bash /mnt/c/Development/ro-miyoo/bench/build-bench.sh
set -e

export PATH=/opt/miyoomini-toolchain/usr/bin:$PATH
export CC=arm-linux-gnueabihf-gcc

BENCH=/mnt/c/Development/ro-miyoo/bench
SDL=/tmp/sdlc/install
MI=/tmp/sdlc/steward/mini/lib
PRE=/tmp/sdlc/steward/prebuilt/640x480
SYSROOT=/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot

$CC \
  -DSDL_USE_BUILTIN_OPENGL_DEFINITIONS \
  $BENCH/meminfo.c $BENCH/gles.c $BENCH/main.c \
  -I$SDL/include \
  $SDL/lib/libSDL2.a \
  -L$SDL/lib -ljson-c \
  -L$MI -lmi_gfx -lmi_sys -lmi_common -lmi_ao -lshmvar \
  -L$PRE -lEGL -lGLESv2 \
  -L$SYSROOT/usr/lib \
  -lm -lpthread -ldl -lrt \
  -o $BENCH/robench

echo "=== file ==="
file $BENCH/robench
echo "=== readelf -d (NEEDED) ==="
arm-linux-gnueabihf-readelf -d $BENCH/robench | grep -E 'NEEDED|TAG' || true
echo "=== size ==="
ls -l $BENCH/robench
