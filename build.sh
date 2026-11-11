#!/usr/bin/env bash
# Build ro-miyoo inside WSL. Usage: ./build.sh [assets|host|test|arm|package|all]
# Needs: data.grf extracted via tools (see docs), /opt/miyoomini-toolchain, /tmp/sdlc (toolchain/build-wsl.sh).
set -euo pipefail
cd "$(dirname "$0")"

SRC="engine/core.c engine/atlas.c engine/render.c engine/main.c"
CFLAGS="-std=c99 -O2 -Wall -Wextra -Iengine"
CROSS=/opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-
SDLC=/tmp/sdlc
SYSROOT=/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot

assets() {
    mkdir -p assets/sprites assets/maps assets/fonts
    cp data/conv/sprites/*.png data/conv/sprites/*.rspr assets/sprites/
    for m in prt_fild08; do
        cp "data/conv/maps/$m.rmap" "data/conv/maps/$m.rgnd" "data/conv/maps/${m}_ground.png" assets/maps/
    done
    [ -f assets/fonts/LiberationSans-Regular.ttf ] || cp /usr/share/fonts/liberation/LiberationSans-Regular.ttf assets/fonts/
    cp data/conv/icon.png assets/icon.png
    du -sh assets
}

host() {
    mkdir -p build
    # shellcheck disable=SC2086
    gcc $CFLAGS -o build/ro_host $SRC $(pkg-config --cflags --libs sdl2 SDL2_ttf glesv2) -lm
    echo "host: build/ro_host"
}

test_() {
    mkdir -p build
    gcc -std=c99 -O1 -Wall -Wextra -Iengine -o build/ro_test engine/core.c engine/test_headless.c -lm
    ./build/ro_test
}

arm() {
    mkdir -p build
    # shellcheck disable=SC2086
    ${CROSS}gcc $CFLAGS -I$SDLC/install/include -I$SDLC/steward/sdl2/src/video/khronos \
        -o build/ro_miyoo $SRC \
        $SDLC/install/lib/libSDL2_ttf.a $SDLC/install/lib/libSDL2.a \
        -L$SDLC/install/lib -ljson-c \
        -L$SDLC/steward/mini/lib -lmi_gfx -lmi_sys -lmi_common -lmi_ao -lshmvar \
        -L$SDLC/steward/prebuilt/640x480 -lEGL -lGLESv2 \
        -L$SYSROOT/usr/lib -lfreetype -lm -lpthread -ldl -lrt
    ${CROSS}strip build/ro_miyoo
    file build/ro_miyoo
}

package() {
    local out=build/ROMiyoo
    rm -rf "$out"
    mkdir -p "$out/lib"
    cp build/ro_miyoo "$out/"
    cp -r assets "$out/"
    for l in libfreetype.so.6 libpng16.so.16 libz.so.1; do cp -L "$SYSROOT/usr/lib/$l" "$out/lib/"; done
    cp $SDLC/steward/prebuilt/640x480/libEGL.so $SDLC/steward/prebuilt/640x480/libGLESv2.so "$out/lib/"
    sed 's/\r$//' packaging/launch.sh > "$out/launch.sh"
    cp packaging/config.json "$out/"
    cp assets/icon.png "$out/icon.png"
    chmod +x "$out/launch.sh" "$out/ro_miyoo"
    (cd build && rm -f ROMiyoo.zip && zip -qr ROMiyoo.zip ROMiyoo)
    du -sh "$out" build/ROMiyoo.zip
}

case "${1:-all}" in
    assets) assets ;;
    host) host ;;
    test) test_ ;;
    arm) arm ;;
    package) package ;;
    all) assets; test_; host; arm; package ;;
    *) echo "unknown target $1" >&2; exit 2 ;;
esac
