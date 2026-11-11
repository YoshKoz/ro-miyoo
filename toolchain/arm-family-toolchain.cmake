# CMake toolchain file for cross-building the SDL2 family (SDL2_image,
# SDL2_mixer, SDL2_ttf) against our static libSDL2.a and the sysroot's
# prebuilt codec libs (libpng, libogg, libvorbis, libfreetype, libharfbuzz).
#
# The sysroot mirrors what the Miyoo Mini Plus OS provides at runtime, so
# codec libs found here are safe to link as shared objects.
#
# Usage:
#   cmake -DCMAKE_TOOLCHAIN_FILE=<this file> [options] <srcdir>

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Cross compilers (Miyoo Mini Plus toolchain, GCC 8.3, armv7-a hard-float).
set(CMAKE_C_COMPILER   /opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER /opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-g++)
set(CMAKE_AR           /opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-ar)
set(CMAKE_RANLIB       /opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-ranlib)
set(CMAKE_STRIP        /opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-strip)

# Sysroot = the device's runtime libraries.
set(CMAKE_SYSROOT /opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot)

# Search BOTH the sysroot (codec libs) and our install prefix (libSDL2.a,
# SDL2 headers, sdl2-config).
set(CMAKE_FIND_ROOT_PATH
    /opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot
    /tmp/sdlc/install)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# armv7-a, NEON + VFPv4, hard-float ABI (EABI5).
set(CMAKE_C_FLAGS_INIT   "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard -O2")
set(CMAKE_CXX_FLAGS_INIT "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard -O2")
