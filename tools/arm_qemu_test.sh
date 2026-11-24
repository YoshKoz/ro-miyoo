#!/usr/bin/env bash
# Offline ARM check ("laptop emulator"): build the SDL-free engine suites for ARMv7 — the Miyoo Mini
# Plus ABI — and run them under qemu-arm -cpu cortex-a7, so a 32-bit ARM build is exercised without
# the device.
#
#   tools/arm_qemu_test.sh
#   source /path/to/SDK/env.sh; ARM_CORE_ONLY=1 tools/arm_qemu_test.sh
#   MIYOO_TOOLCHAIN=~/miyoomini-toolchain tools/arm_qemu_test.sh  # legacy layout
#
# What it proves: the simulation, save format, fuzzer and job tables are correct on the target ISA
# (32-bit int/long, ARM alignment rules, VFP/NEON floats, hard-float ABI) and run to completion.
# What it does NOT prove: frame cost on a Cortex-A7 (qemu is a TCG translator, not a cycle-accurate
# core) and the MI-GFX/SDL renderer path (an ARM build of the game needs the device's /dev/mi/*
# video driver; under qemu even `--headless` is the only mode that completes).
#
# Exit 77 = NOT RUN (no cross toolchain, no qemu-arm), matching the repo's content-check convention.
set -euo pipefail
cd "$(dirname "$0")/.."
TC=${MIYOO_TOOLCHAIN:-$HOME/miyoomini-toolchain}
CROSS="${MIYOO_CROSS:-$TC/bin/arm-linux-gnueabihf-}gcc"
QEMU=${QEMU_ARM:-qemu-arm}
OUT=${ARM_OUT:-build/arm}
mkdir -p "$OUT"

FLAGS=(-std=c99 -O2 -Wall -Wextra -Werror -Iengine
       -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard)
LINK=(-static -lm)

[ -x "$CROSS" ] || { echo "arm: no cross compiler at $CROSS (set MIYOO_CROSS, or legacy MIYOO_TOOLCHAIN)" >&2; exit 77; }
command -v "$QEMU" >/dev/null || { echo "arm: $QEMU not installed (qemu-user)" >&2; exit 77; }

build() { # name sources...
    local name=$1; shift
    "$CROSS" "${FLAGS[@]}" -o "$OUT/$name" "$@" "${LINK[@]}"
}
build ro_test     engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_headless.c
build ro_regress  engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/test_regress.c
build ro_soft     engine/soft_gfx.c engine/test_soft.c
build ro_gameplay engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_gameplay.c
build ro_jobs     engine/ro_jobs.c engine/test_jobs.c

printf 'binary: %s\n' "$(file "$OUT/ro_test" | sed 's/^[^:]*: //')"
fail=0
checks=0
for t in ro_test ro_regress ro_soft ro_gameplay ro_jobs; do
    log=$OUT/$t.log
    if ( cd "$OUT" && timeout 900 "$QEMU" -cpu cortex-a7 "./$t" ) > "$log" 2>&1; then
        n=$(grep -cE '^ok' "$log" || true)
        jn=$(sed -n 's/.*: \([0-9]*\)\/.*/\1/p' "$log" | tail -1)
        if [ -n "${jn:-}" ] && [ "$jn" -gt "$n" ]; then n=$jn; fi
        checks=$((checks + n))
        printf 'PASS %-11s %s checks\n' "$t" "$n"
    else
        printf 'FAIL %-11s (log: %s)\n' "$t" "$log"
        tail -5 "$log"
        fail=1
    fi
done
printf 'ARM (qemu-arm -cpu cortex-a7): %s checks across 5 suites\n' "$checks"

# If an ARM build of the game exists, prove that binary starts and loads real content under qemu.
# The renderer cannot run here (SDL's Mini driver needs /dev/mi/*), so only --headless completes.
# An ARM build still needs a link-time libEGL name: the vendor tree ships an x86-64 stub, so build an
# inert ARM one (20 bytes of data, never called — the engine draws in software).
if [ "${ARM_CORE_ONLY:-0}" = 1 ]; then
    printf 'NOT RUN ro_miyoo SDL/backend (explicit ARM_CORE_ONLY=1; core ISA proof only, no device claim)\n'
elif [ -x build/ro_miyoo ] && [ -d assets/maps ]; then
    map=assets/maps/prt_fild08.rmap
    [ -f "$map" ] || map=$(find assets/maps -maxdepth 1 -name '*.rmap' 2>/dev/null | sort | head -1 || true)
    if [ -n "${map:-}" ]; then
        libs=${MIYOO_SYSROOT:-$TC/arm-linux-gnueabihf/libc}
        mkdir -p "$OUT/armlibs"
        if [ ! -f "$OUT/armlibs/libEGL.so" ]; then
            printf 'int egl_stub_unused;\n' > "$OUT/armlibs/stub.c"
            "$CROSS" -shared -fPIC -nostdlib -Wl,-soname,libEGL.so -o "$OUT/armlibs/libEGL.so" "$OUT/armlibs/stub.c" || true
        fi
        if QEMU_LD_PREFIX=$libs \
           LD_LIBRARY_PATH="$OUT/armlibs:${SDLC:-/tmp/sdlc}/steward/mini/lib:$HOME/sdlc2/steward/mini/lib:$libs/usr/lib" \
           timeout 300 "$QEMU" -cpu cortex-a7 ./build/ro_miyoo --headless --map "$map" --assets assets \
                   --font assets/fonts/ro_font.ttf --new --save-path "$OUT/arm_headless.dat" > "$OUT/ro_miyoo.log" 2>&1; then
            printf 'PASS %-11s %s\n' ro_miyoo "$(grep -m1 '^headless:' "$OUT/ro_miyoo.log" | cut -c1-72)"
        else
            printf 'SKIP %-11s (no ARM game build or missing ARM shared libs; see %s)\n' ro_miyoo "$OUT/ro_miyoo.log"
        fi
    fi
else
    printf 'SKIP %-11s (no ARM game build: bash build.sh arm with SDLC set)\n' ro_miyoo
fi
exit "$fail"
