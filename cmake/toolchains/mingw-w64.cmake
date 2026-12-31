# Cross-compilation toolchain for 64-bit Windows .exe files from Linux.
#
# Works with llvm-mingw (x86_64-w64-mingw32-g++ is a clang wrapper) and with
# GCC MinGW-w64 (g++-mingw-w64-x86-64). The toolchain bin directory must be on PATH.
#
# Usage:
#   cmake -S . -B build-windows -G Ninja \
#     -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64.cmake \
#     -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-windows
#
# Outputs: build-windows/v0blox_server.exe and build-windows/v0blox_client.exe

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
