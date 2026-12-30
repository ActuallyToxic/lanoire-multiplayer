#!/bin/sh
# Builds the plugins and their tests into build/. Needs llvm-mingw unpacked in compiler/.
#   build/watch/lanoiremp.asi   only watches
#   build/move/lanoiremp.asi    F8 sends the partner 10 m ahead, F9 stops them following, F7 copies your walk, F5 swaps your looks, F2 live mirror
#   build/car/lanoiremp.asi     F6 saves and restores a car in the middle of play
# Another compiler folder: CXX=/path/to/i686-w64-mingw32-clang++ sh plugin/build.sh
cd "$(dirname "$0")/.." && mkdir -p build/watch build/move build/car
CXX=${CXX:-compiler/bin/i686-w64-mingw32-clang++}
F="-std=c++17 -O2 -Wall -Wextra -static"
S="plugin/support.cpp plugin/watch.cpp plugin/place.cpp plugin/hold.cpp plugin/walk.cpp plugin/look.cpp plugin/message.cpp plugin/mirror.cpp"
P=
"$CXX" $F -shared -o build/watch/lanoiremp.asi plugin/main.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -shared -o build/move/lanoiremp.asi plugin/move.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -shared -o build/car/lanoiremp.asi plugin/car_main.cpp plugin/car.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -o build/test.exe plugin/test.cpp plugin/watch.cpp & P="$P $!"
"$CXX" $F -o build/test_mirror.exe plugin/test_mirror.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -o build/test_live.exe plugin/test_live.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -o build/test_look.exe plugin/test_look.cpp plugin/look.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test_car.exe plugin/test_car.cpp plugin/car.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test_move.exe plugin/test_move.cpp $S -ladvapi32 & P="$P $!"
bad=0
for p in $P; do wait $p || bad=1; done
[ $bad = 0 ] && echo BUILT || { echo "BUILD FAILED"; exit 1; }
