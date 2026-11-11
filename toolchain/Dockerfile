# Miyoo Mini Plus cross-toolchain image (M0).
#
# Produces:
#   * the armv7-a hard-float (EABI5) cross compilers + Miyoo sysroot
#   * the static SDL2 family (SDL2 mini port, SDL2_image, SDL2_mixer, SDL2_ttf)
#   * a gate ELF (out/hello) proving an ARM hard-float SDL2 binary links
#
# NOTE: Docker is not available on the dev host (Windows). The identical build
# was executed under WSL (Arch) against the prebuilt toolchain at
# /opt/miyoomini-toolchain/. See toolchain/build-wsl.sh and docs/progress.md.
#
# Build context must contain:
#   miyoomini-toolchain.tar.xz   (~279 MB, the Miyoo cross toolchain)
#   steward/                     (sdl2 mini-port source + mini/ + prebuilt/ + dependency/)
#   toolchain/                   (this directory: cmake files + build-wsl.sh)

FROM debian:bookworm-slim

# Host tools needed to cross-compile the SDL2 family.
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake ninja-build make \
        wget ca-certificates xz-utils file binutils-arm-linux-gnueabihf \
    && rm -rf /var/lib/apt/lists/*

# The Miyoo Mini Plus cross toolchain (GCC 8.3, armv7-a hard-float, EABI5)
# and its sysroot, extracted to /opt/miyoomini-toolchain.
COPY miyoomini-toolchain.tar.xz /tmp/
RUN mkdir -p /opt \
    && tar -xJf /tmp/miyoomini-toolchain.tar.xz -C /opt \
    && rm -f /tmp/miyoomini-toolchain.tar.xz

ENV TC=/opt/miyoomini-toolchain
ENV PATH=/opt/miyoomini-toolchain/usr/bin:$PATH
ENV MI_SYSROOT=/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot

# SDL2 (mini port) + MI GFX libs + EGL/GLES stubs + family sources + build scripts.
COPY steward/    /opt/sdlc/steward/
COPY toolchain/  /opt/sdlc/toolchain/

WORKDIR /opt/sdlc

# Build the static SDL2 family against the Miyoo toolchain, then run the gate.
RUN bash toolchain/build-wsl.sh /opt/sdlc /opt/sdlc/install \
    && file out/hello out/fulltest \
    && readelf -h out/fulltest | grep -E 'Class|Machine|Flags'
