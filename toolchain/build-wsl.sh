#!/usr/bin/env bash
# build-wsl.sh — build the static SDL2 family for the Miyoo Mini Plus, then run
# the M0 gate (an ARM hard-float ELF that links the full family).
#
# Works under WSL (Arch) against the prebuilt toolchain at /opt/miyoomini-toolchain/.
# The identical steps run inside toolchain/Dockerfile (the canonical M0 image).
#
# Usage:
#   build-wsl.sh <WORKDIR> [INSTALL_PREFIX]
#     WORKDIR          dir containing steward/ (sdl2 + mini + prebuilt + dependency)
#     INSTALL_PREFIX   where to install static libs + headers (default: <WORKDIR>/install)
#
# Layout expected under WORKDIR:
#   steward/sdl2/                 Miyoo mini-port SDL2 source (steward-fu/sdl2)
#   steward/mini/lib/             MI GFX SDK shared libs (libmi_*.so, libshmvar.so)
#   steward/prebuilt/640x480/     EGL/GLES link-time stubs (PC only)
#   steward/dependency/           SDL2_image/mixer/ttf + json-c tarballs
#
# Produces in INSTALL_PREFIX/lib:
#   libSDL2.a  libSDL2_image.a  libSDL2_mixer.a  libSDL2_ttf.a  libjson-c.a
# and gate binaries in <WORKDIR>/out/.
#
# Inputs are pinned (toolchain/pins.sh): the steward-fu/sdl2 commit, json-c 0.15, the three tarball sha256s and an
# empty install prefix. Any mismatch stops the build before it starts. VERIFY_ONLY=1 checks the inputs and exits.
# <WORKDIR>/out/inputs-manifest.txt records inputs, tool versions and the sha256 of every produced library/ELF.

set -euo pipefail

WORKDIR="${1:?usage: build-wsl.sh <WORKDIR> [INSTALL_PREFIX]}"
PREFIX="${2:-$WORKDIR/install}"
# Toolchain location. Defaults match the union/Onion toolchain layout; override
# for other layouts, e.g. steward-fu's mini_toolchain:
#   MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf-
#   MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot
TC="${MIYOO_TC:-/opt/miyoomini-toolchain}"
CROSS="${MIYOO_CROSS:-$TC/usr/bin/arm-linux-gnueabihf-}"
SYSROOT="${MIYOO_SYSROOT:-$TC/usr/arm-linux-gnueabihf/sysroot}"

STEWARD="$WORKDIR/steward"
SDL2_SRC="$STEWARD/sdl2"
MINI_LIB="$STEWARD/mini/lib"
PREBUILT="$STEWARD/prebuilt/640x480"
DEPS="$STEWARD/dependency"
OUT="$WORKDIR/out"

CROSS_BIN="$(dirname "$CROSS")"
export PATH="$CROSS_BIN:$PATH"
export CC="${CROSS}gcc"
export CXX="${CROSS}g++"
export AR="${CROSS}ar"
export AS="${CROSS}as"
export LD="${CROSS}ld"
export RANLIB="${CROSS}ranlib"

# Compiler/linker flags inherited from the calling shell leak into every configure and CMake step (CMake turns
# LDFLAGS into its initial linker flags). A host-only flag such as LDFLAGS=-fuse-ld=mold is unknown to GCC 8.2.1, so
# CMake's compiler check fails at the first CMake step (json-c). Clear them here and record what was cleared; every
# step below sets its own flags.
CLEARED_ENV=""
for v in CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS CMAKE_TOOLCHAIN_FILE PKG_CONFIG_PATH PKG_CONFIG_LIBDIR; do
  if [ -n "${!v+x}" ]; then CLEARED_ENV="$CLEARED_ENV $v=${!v}"; unset "$v"; fi
done

# shellcheck source=toolchain/pins.sh
. "$(dirname "$0")/pins.sh"
mkdir -p "$OUT"
MANIFEST="$OUT/inputs-manifest.txt"
echo "# build-wsl.sh inputs, $(date -u +%Y-%m-%dT%H:%M:%SZ)" > "$MANIFEST.tmp"
if ! pin_verify_inputs "$STEWARD" "$DEPS" "$PREFIX" >> "$MANIFEST.tmp"; then
  rm -f "$MANIFEST.tmp"
  echo "build-wsl.sh: input check failed, nothing built" >&2
  exit 3
fi
{
  echo "tool cc $("$CC" --version 2>/dev/null | head -n1 || echo missing)"
  echo "tool sysroot $SYSROOT"
  echo "tool cmake $(cmake --version 2>/dev/null | head -n1 || echo missing)"
  echo "env cleared:${CLEARED_ENV:- none}"
} >> "$MANIFEST.tmp"
mv "$MANIFEST.tmp" "$MANIFEST"
cat "$MANIFEST"
if [ "${VERIFY_ONLY:-0}" = 1 ]; then echo "VERIFY_ONLY: inputs match the pins"; exit 0; fi
mkdir -p "$PREFIX"

# --- CMake toolchain files (generated so PREFIX/sysroot are correct) ---
cat > "$WORKDIR/.tc-arm.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER   ${CROSS}gcc)
set(CMAKE_CXX_COMPILER ${CROSS}g++)
set(CMAKE_SYSROOT      $SYSROOT)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_C_FLAGS_INIT  "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard")
set(CMAKE_CXX_FLAGS_INIT "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard")
EOF
cat "$WORKDIR/.tc-arm.cmake" > "$WORKDIR/.tc-family.cmake"
echo "set(CMAKE_FIND_ROOT_PATH $PREFIX)" >> "$WORKDIR/.tc-family.cmake"
ARM_TC="$WORKDIR/.tc-arm.cmake"
FAMILY_TC="$WORKDIR/.tc-family.cmake"

# --- 1. json-c (static; required by SDL2) ---
if [ ! -f "$PREFIX/lib/libjson-c.a" ]; then
  [ -d "$DEPS/json-c" ] || pin_clone_jsonc "$DEPS/json-c"
  mkdir -p "$DEPS/json-c/build"
  ( cd "$DEPS/json-c/build" && \
    cmake -DCMAKE_TOOLCHAIN_FILE="$ARM_TC" \
          -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX="$PREFIX" \
          -DBUILD_SHARED_LIBS=OFF \
          -DCMAKE_POLICY_VERSION_MINIMUM=3.5 .. \
      && make -j"$(nproc)" && make install )
fi

# --- 2. SDL2 (Miyoo mini video + audio, static) ---
if [ ! -f "$PREFIX/lib/libSDL2.a" ]; then
  # Drop the unused SDL_image.h include that creates a circular dependency.
  sed -i '/#include "SDL_image.h"/d' "$SDL2_SRC/src/video/mini/SDL_video_mini.c"
  # The steward-fu tree ships configure.ac only; generate configure once.
  [ -x "$SDL2_SRC/configure" ] || ( cd "$SDL2_SRC" && ./autogen.sh )
  # Configure in-tree: the port's configure.ac links the MI libs via the
  # relative path ../mini/lib, which only resolves from the sdl2/ directory.
  ( cd "$SDL2_SRC" && \
    CFLAGS="-I$PREFIX/include -I$STEWARD/mini/inc" LDFLAGS="-L$MINI_LIB" \
      ./configure --host=arm-linux-gnueabihf --prefix="$PREFIX" \
      --disable-shared --enable-static \
      --enable-video-mini --enable-audio-mini \
      --disable-oss --disable-alsa \
      --disable-video-opengl --disable-video-opengles --disable-video-opengles2 \
      --disable-joystick-virtual --disable-jack --disable-power \
      --disable-ime --disable-dbus --disable-fcitx --disable-hidapi --disable-libudev \
      --disable-video-x11 --disable-video-kmsdrm --disable-video-vulkan \
      --disable-video-wayland --disable-video-dummy \
      --disable-sndio --disable-diskaudio --disable-pulseaudio \
      --disable-dummyaudio --disable-pipewire \
    && make -j"$(nproc)" && make install )
  # the configured port must carry the Miyoo "Mini" drivers and no dummy/offscreen/X11 fallback
  pin_sdl_backend "$PREFIX/include/SDL2/SDL_config.h"
fi

# --- 3. SDL2_image (PNG via vendored stb_image) ---
if [ ! -f "$PREFIX/lib/libSDL2_image.a" ]; then
  [ -d "$DEPS/SDL2_image-2.8.1" ] || tar -xf "$DEPS/SDL2_image-2.8.1.tar.gz" -C "$DEPS"
  mkdir -p "$DEPS/SDL2_image-2.8.1/build"
  ( cd "$DEPS/SDL2_image-2.8.1/build" && \
    cmake -DCMAKE_TOOLCHAIN_FILE="$FAMILY_TC" \
          -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX="$PREFIX" \
          -DCMAKE_PREFIX_PATH="$PREFIX" \
          -DBUILD_SHARED_LIBS=OFF \
          -DSDL2IMAGE_PNG=ON -DSDL2IMAGE_BACKEND_STB=ON \
          -DSDL2IMAGE_BMP=OFF -DSDL2IMAGE_JPEG=OFF -DSDL2IMAGE_TIF=OFF \
          -DSDL2IMAGE_WEBP=OFF -DSDL2IMAGE_TGA=OFF -DSDL2IMAGE_LBM=OFF \
          -DSDL2IMAGE_PCX=OFF -DSDL2IMAGE_XPM=OFF \
          -DSDL2IMAGE_INSTALL=ON -DSDL2IMAGE_SAMPLES=OFF .. \
      && make -j"$(nproc)" && make install )
fi

# --- 4. SDL2_mixer (MP3 via dr_mp3, OGG via vendored stb_vorbis) ---
if [ ! -f "$PREFIX/lib/libSDL2_mixer.a" ]; then
  [ -d "$DEPS/SDL2_mixer-2.6.3" ] || tar -xf "$DEPS/SDL2_mixer-2.6.3.tar.gz" -C "$DEPS"
  mkdir -p "$DEPS/SDL2_mixer-2.6.3/build"
  ( cd "$DEPS/SDL2_mixer-2.6.3/build" && \
    cmake -DCMAKE_TOOLCHAIN_FILE="$FAMILY_TC" \
          -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX="$PREFIX" \
          -DCMAKE_PREFIX_PATH="$PREFIX" \
          -DBUILD_SHARED_LIBS=OFF \
          -DSDL2MIXER_MP3=ON -DSDL2MIXER_OGG=ON -DSDL2MIXER_VORBIS=STB \
          -DSDL2MIXER_FLAC=OFF -DSDL2MIXER_MOD=OFF -DSDL2MIXER_MIDI=OFF \
          -DSDL2MIXER_OPUS=OFF \
          -DSDL2MIXER_INSTALL=ON -DSDL2MIXER_SAMPLES=OFF .. \
      && make -j"$(nproc)" && make install )
fi

# --- 5. SDL2_ttf (Freetype; harfbuzz OFF) ---
if [ ! -f "$PREFIX/lib/libSDL2_ttf.a" ]; then
  [ -d "$DEPS/SDL2_ttf-2.20.2" ] || tar -xf "$DEPS/SDL2_ttf-2.20.2.tar.gz" -C "$DEPS"
  mkdir -p "$DEPS/SDL2_ttf-2.20.2/build"
  ( cd "$DEPS/SDL2_ttf-2.20.2/build" && \
    cmake -DCMAKE_TOOLCHAIN_FILE="$FAMILY_TC" \
          -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_INSTALL_PREFIX="$PREFIX" \
          -DCMAKE_PREFIX_PATH="$PREFIX" \
          -DBUILD_SHARED_LIBS=OFF \
          -DSDL2TTF_HARFBUZZ=OFF \
          -DSDL2TTF_VENDORED=OFF \
          -DSDL2TTF_INSTALL=ON \
          -DSDL2TTF_SAMPLES=OFF .. \
      && make -j"$(nproc)" && make install )
fi

# --- 6. M0 gate: hello (SDL2 only) + fulltest (full family) ---
cat > "$OUT/hello.c" <<'EOF'
#include <SDL2/SDL.h>
#include <stdio.h>
int main(void) {
    SDL_version v;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    SDL_GetVersion(&v);
    printf("SDL %d.%d.%d\n", v.major, v.minor, v.patch);
    SDL_Quit();
    return 0;
}
EOF
cat > "$OUT/fulltest.c" <<'EOF'
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_ttf.h>
#include <stdio.h>
int main(void) {
    SDL_version v;
    SDL_GetVersion(&v);
    printf("SDL   %d.%d.%d\n", v.major, v.minor, v.patch);
    printf("Image %d.%d.%d\n", IMG_Linked_Version()->major, IMG_Linked_Version()->minor, IMG_Linked_Version()->patch);
    printf("Mixer %d.%d.%d\n", Mix_Linked_Version()->major, Mix_Linked_Version()->minor, Mix_Linked_Version()->patch);
    printf("TTF   %d.%d.%d\n", TTF_Linked_Version()->major, TTF_Linked_Version()->minor, TTF_Linked_Version()->patch);
    return 0;
}
EOF

"${CROSS}gcc" "$OUT/hello.c" \
  -I"$PREFIX/include" \
  "$PREFIX/lib/libSDL2.a" \
  -L"$PREFIX/lib" -ljson-c \
  -L"$MINI_LIB" -lmi_gfx -lmi_sys -lmi_common -lmi_ao -lshmvar \
  -L"$PREBUILT" -lEGL -lGLESv2 \
  -L"$SYSROOT/usr/lib" -lm -lpthread -ldl -lrt \
  -o "$OUT/hello"

"${CROSS}gcc" "$OUT/fulltest.c" \
  -I"$PREFIX/include" \
  "$PREFIX/lib/libSDL2.a" "$PREFIX/lib/libSDL2_image.a" \
  "$PREFIX/lib/libSDL2_mixer.a" "$PREFIX/lib/libSDL2_ttf.a" \
  -L"$PREFIX/lib" -ljson-c \
  -L"$MINI_LIB" -lmi_gfx -lmi_sys -lmi_common -lmi_ao -lshmvar \
  -L"$PREBUILT" -lEGL -lGLESv2 \
  -L"$SYSROOT/usr/lib" -lfreetype -lm -lpthread -ldl -lrt \
  -o "$OUT/fulltest"

# --- Verify the gate ---
file "$OUT/hello" "$OUT/fulltest"
"${CROSS}readelf" -h "$OUT/fulltest" | grep -E 'Class|Machine|Flags'
{
  echo "# outputs"
  ( cd "$PREFIX/lib" && sha256sum libSDL2.a libSDL2_image.a libSDL2_mixer.a libSDL2_ttf.a libjson-c.a )
  ( cd "$OUT" && sha256sum hello fulltest )
} >> "$MANIFEST"
echo "M0 gate build complete: $OUT/hello, $OUT/fulltest (manifest: $MANIFEST)"
