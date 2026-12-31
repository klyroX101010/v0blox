#!/usr/bin/env bash
# Builds the Windows executables (v0blox_server.exe and v0blox_client.exe) on Linux
# with a MinGW-w64 cross toolchain (llvm-mingw or GCC MinGW-w64).
#
# Usage: scripts/build-windows.sh [toolchain-bin-dir]
#   toolchain-bin-dir defaults to $MINGW_BIN, or an llvm-mingw folder found in ~/.local/opt.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

BIN_DIR="${1:-${MINGW_BIN:-}}"
if [ -z "$BIN_DIR" ]; then
  for candidate in "$HOME"/.local/opt/llvm-mingw-*/bin; do
    if [ -x "$candidate/x86_64-w64-mingw32-g++" ]; then BIN_DIR="$candidate"; fi
  done
fi
if [ -z "$BIN_DIR" ] || ! [ -x "$BIN_DIR/x86_64-w64-mingw32-g++" ]; then
  echo "error: MinGW-w64 cross compiler not found. Pass its bin directory or set MINGW_BIN." >&2
  echo "       Install llvm-mingw or 'g++-mingw-w64-x86-64' first." >&2
  exit 1
fi
export PATH="$BIN_DIR:$PATH"

cmake -S . -B build-windows -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64.cmake \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-windows --target v0blox_server v0blox_client

echo
echo "Built:"
ls -la build-windows/v0blox_server.exe build-windows/v0blox_client.exe
