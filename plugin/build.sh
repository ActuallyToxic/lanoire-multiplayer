#!/bin/sh
# Builds the plugins and their tests into build/. Needs llvm-mingw unpacked in compiler/.
#   build/watch/lanoiremp.asi   only watches
#   build/move/lanoiremp.asi    F8 sends the partner 10 m ahead, F9 stops them following, F7 copies your walk
#   build/world/lanoiremp.asi   F6 saves and restores a car, F5 keeps your notebook in a file and loads it after a restart
# Another compiler folder: CXX=/path/to/i686-w64-mingw32-clang++ sh plugin/build.sh
cd "$(dirname "$0")/.." && mkdir -p build/watch build/move build/world
CXX=${CXX:-compiler/bin/i686-w64-mingw32-clang++}
F="-std=c++17 -O2 -Wall -Wextra -static"
S="plugin/support.cpp plugin/watch.cpp plugin/place.cpp plugin/hold.cpp plugin/walk.cpp"
"$CXX" $F -shared -o build/watch/lanoiremp.asi plugin/main.cpp $S -ladvapi32 &&
"$CXX" $F -shared -o build/move/lanoiremp.asi plugin/move.cpp $S -ladvapi32 &&
"$CXX" $F -shared -o build/world/lanoiremp.asi plugin/world_main.cpp plugin/world.cpp plugin/car.cpp plugin/notes.cpp plugin/notes_file.cpp $S -ladvapi32 &&
"$CXX" $F -o build/test.exe plugin/test.cpp plugin/watch.cpp &&
"$CXX" $F -o build/test_car.exe plugin/test_car.cpp plugin/car.cpp plugin/world.cpp plugin/place.cpp &&
"$CXX" $F -o build/test_notes.exe plugin/test_notes.cpp plugin/notes.cpp plugin/notes_file.cpp plugin/world.cpp plugin/place.cpp &&
"$CXX" $F -o build/test_move.exe plugin/test_move.cpp $S -ladvapi32 && echo BUILT
