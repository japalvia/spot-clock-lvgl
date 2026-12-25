# CMake toolchain file for cross-compiling spot-clock-lvgl to the Raspberry Pi
# (armv7, Raspbian 13) using the existing rpi2 sysroot + Arm GNU toolchain.
#
# Mirrors the flags proven in the Slint project's build-armv7.sh:
#   --sysroot, glibc multiarch headers (-isystem), crt objects (-B) and
#   rpath-link dirs.

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR armv7l)

get_filename_component(_spotclock_toolchain_bin
    "$ENV{HOME}/dev/compilers/arm-gnu-toolchain-15.3.rel2-x86_64-arm-none-linux-gnueabihf/bin"
    ABSOLUTE)
set(_spotclock_sysroot "$ENV{HOME}/dev/sysroots/rpi2")

set(CMAKE_C_COMPILER   "${_spotclock_toolchain_bin}/arm-none-linux-gnueabihf-gcc")
set(CMAKE_CXX_COMPILER "${_spotclock_toolchain_bin}/arm-none-linux-gnueabihf-g++")
set(CMAKE_ASM_COMPILER "${_spotclock_toolchain_bin}/arm-none-linux-gnueabihf-gcc")

set(CMAKE_SYSROOT "${_spotclock_sysroot}")
set(CMAKE_FIND_ROOT_PATH "${_spotclock_sysroot}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# glibc multiarch headers are not on the default search path for this generic
# EABI toolchain; add them explicitly.  (Single strings, not CMake lists, so no
# ';' list separators leak into the command line.)
set(CMAKE_C_FLAGS_INIT "-isystem ${_spotclock_sysroot}/usr/include/arm-linux-gnueabihf")
set(CMAKE_CXX_FLAGS_INIT "-isystem ${_spotclock_sysroot}/usr/include/arm-linux-gnueabihf")

# crt objects + shared-library lookup live in the Debian multiarch lib dir.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-B${_spotclock_sysroot}/usr/lib/arm-linux-gnueabihf/ -Wl,-rpath-link,${_spotclock_sysroot}/lib/arm-linux-gnueabihf -Wl,-rpath-link,${_spotclock_sysroot}/usr/lib/arm-linux-gnueabihf")