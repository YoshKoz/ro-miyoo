# CMake toolchain file: cross-compile to Miyoo Mini (Plus)
# Target: armv7-a (dual Cortex-A7), hard-float (VFPv4 + NEON), EABI5, 32-bit
#
# Toolchain source: Miyoo Mini toolchain (GCC 8.3, arm-linux-gnueabihf),
# installed at /opt/miyoomini-toolchain (WSL) or /opt/mini (Docker, see Dockerfile).
#
# Usage:
#   cmake -S <src> -B <build> -DCMAKE_TOOLCHAIN_FILE=<this file> ...

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Cross compilers
set(CMAKE_C_COMPILER   /opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER /opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-g++)

# Sysroot / find-root
set(CMAKE_SYSROOT /opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot)
set(CMAKE_FIND_ROOT_PATH /opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Cortex-A7, NEON + VFPv4, hard-float ABI
set(CMAKE_C_FLAGS_INIT   "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard")
set(CMAKE_CXX_FLAGS_INIT "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard")
