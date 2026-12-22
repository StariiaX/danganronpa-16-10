#!/bin/sh
# Needs the 64-bit MinGW-w64 compiler (Debian/Ubuntu/WSL: sudo apt install gcc-mingw-w64-x86-64)
set -e
cd "$(dirname "$0")"
FLAGS="-O2 -Wall -Wno-misleading-indentation -s -shared -static-libgcc"
LIBS="-lgdi32 -luser32 -ldxguid -luuid"
mkdir -p build/release build/dev
x86_64-w64-mingw32-gcc $FLAGS           src/udg1610.c src/release.def -o build/release/dinput8.dll $LIBS
x86_64-w64-mingw32-gcc $FLAGS -DUDG_DEV src/udg1610.c src/dev.def     -o build/dev/dinput8.dll     $LIBS
echo "Built build/release/dinput8.dll and build/dev/dinput8.dll"
