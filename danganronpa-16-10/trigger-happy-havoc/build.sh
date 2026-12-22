#!/bin/sh
# Needs the 32-bit MinGW-w64 compiler (Debian/Ubuntu/WSL: sudo apt install gcc-mingw-w64-i686)
set -e
cd "$(dirname "$0")"
FLAGS="-O2 -msse2 -mfpmath=sse -mstackrealign -fno-omit-frame-pointer -fno-optimize-sibling-calls -s -shared -static-libgcc -Wl,--enable-stdcall-fixup"
mkdir -p build/release build/dev
i686-w64-mingw32-gcc $FLAGS             src/dr1610.c src/release.def -o build/release/d3dx9_43.dll -lgdi32 -luser32
i686-w64-mingw32-gcc $FLAGS -DDR1610_DEV src/dr1610.c src/dev.def     -o build/dev/d3dx9_43.dll     -lgdi32 -luser32
echo "Built build/release/d3dx9_43.dll and build/dev/d3dx9_43.dll"
