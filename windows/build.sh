#!/bin/bash
# Builds windows/Longboard.exe (run inside WSL).  "build.sh test" makes test.exe, which prints text
set -e
cd "$(dirname "$0")"
MODE="-mwindows"; OUT=Longboard.exe
[ "$1" = "test" ] && MODE="" && OUT=test.exe
x86_64-w64-mingw32-g++-posix -O2 -std=c++17 -Wall -Wextra -Wno-missing-field-initializers -Wno-misleading-indentation -Wno-unused-function ../src/main.cpp -I../lib -L../lib/windows -lraylib -lopengl32 -lgdi32 -lwinmm -lshell32 -static $MODE -o $OUT
echo "built windows/$OUT"
