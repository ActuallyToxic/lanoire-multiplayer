#!/bin/sh
# Builds the plugins and their tests into build/. Needs llvm-mingw unpacked in compiler/.
#   build/watch/lanoiremp.asi   only watches
#   build/move/lanoiremp.asi    F8 sends the partner 10 m ahead, F9 stops them following, F7 copies your walk
cd "$(dirname "$0")/.." && mkdir -p build/watch build/move
CXX=compiler/bin/i686-w64-mingw32-clang++
F="-std=c++17 -O2 -Wall -Wextra -static"
S="plugin/support.cpp plugin/watch.cpp plugin/place.cpp plugin/hold.cpp plugin/walk.cpp"
$CXX $F -shared -o build/watch/lanoiremp.asi plugin/main.cpp $S -ladvapi32 &&
$CXX $F -shared -o build/move/lanoiremp.asi plugin/move.cpp $S -ladvapi32 &&
$CXX $F -o build/test.exe plugin/test.cpp plugin/watch.cpp &&
$CXX $F -o build/test_move.exe plugin/test_move.cpp $S -ladvapi32 && echo BUILT
