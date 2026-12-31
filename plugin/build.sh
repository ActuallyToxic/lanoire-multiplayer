#!/bin/sh
# Builds the plugins and their tests into build/. Needs llvm-mingw unpacked in compiler/.
#   build/watch/secondbadge.asi   only watches
#   build/move/secondbadge.asi    F8 sends the partner 10 m ahead, F9 stops them following, F7 copies your walk, F5 swaps your looks, F2 live mirror
#   build/world/secondbadge.asi   F6 saves and restores a car, F11 keeps your notebook in a file and loads it after a restart
#   build/link/secondbadge.asi    F3 says hello to one friend through Steam. Changes nothing in the game
#   build/together/secondbadge.asi  two PCs, both walk: Multiplayer in the pause menu, or F8 lets a Steam friend join, F5 looks, F9 lets the partner go, F6 ride along in the friend's car, or alone: a rehearsal. Old way: F3 host, F4 guest
# The file name comes from plugin/name.h.
# Another compiler folder: CXX=/path/to/i686-w64-mingw32-clang++ sh plugin/build.sh
cd "$(dirname "$0")/.." && mkdir -p build/watch build/move build/world build/link build/together
N=$(sed -n 's/^#define MOD "\([a-z-]*\)".*/\1/p' plugin/name.h)
[ -n "$N" ] || { echo "No name in plugin/name.h"; exit 1; }
CXX=${CXX:-compiler/bin/i686-w64-mingw32-clang++}
F="-std=c++17 -O2 -Wall -Wextra -static"
S="plugin/support.cpp plugin/watch.cpp plugin/place.cpp plugin/hold.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/look.cpp plugin/message.cpp plugin/mirror.cpp plugin/follow.cpp plugin/disguise.cpp plugin/attach.cpp"
P=
"$CXX" $F -shared -o build/watch/$N.asi plugin/main.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -shared -o build/move/$N.asi plugin/move.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -shared -o build/world/$N.asi plugin/world_main.cpp plugin/world.cpp plugin/car.cpp plugin/notes.cpp plugin/notes_file.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -shared -o build/link/$N.asi plugin/link_main.cpp plugin/friend.cpp plugin/lobby.cpp plugin/invite.cpp plugin/link.cpp plugin/hello.cpp plugin/focus.cpp plugin/place.cpp plugin/support.cpp plugin/watch.cpp -ladvapi32 & P="$P $!"
"$CXX" $F -shared -o build/together/$N.asi plugin/together_main.cpp plugin/status.cpp plugin/lobby.cpp plugin/tag.cpp plugin/alone.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/events_watch.cpp plugin/together.cpp plugin/clock.cpp plugin/party.cpp plugin/menu.cpp plugin/invite.cpp plugin/focus.cpp plugin/front.cpp plugin/friend.cpp plugin/link.cpp plugin/hello.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -o build/test_together.exe plugin/test_together.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/watch.cpp plugin/link.cpp plugin/hello.cpp plugin/follow.cpp plugin/disguise.cpp plugin/message.cpp plugin/mirror.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/place.cpp plugin/clock.cpp & P="$P $!"
"$CXX" $F -o build/test_ride.exe plugin/test_ride.cpp plugin/alone.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/watch.cpp plugin/link.cpp plugin/hello.cpp plugin/follow.cpp plugin/disguise.cpp plugin/message.cpp plugin/mirror.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/place.cpp plugin/clock.cpp & P="$P $!"
"$CXX" $F -o build/test_street.exe plugin/test_street.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/watch.cpp plugin/link.cpp plugin/hello.cpp plugin/follow.cpp plugin/disguise.cpp plugin/message.cpp plugin/mirror.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/place.cpp plugin/clock.cpp & P="$P $!"
"$CXX" $F -o build/test_party.exe plugin/test_party.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/watch.cpp plugin/link.cpp plugin/hello.cpp plugin/follow.cpp plugin/disguise.cpp plugin/message.cpp plugin/mirror.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/place.cpp plugin/clock.cpp & P="$P $!"
"$CXX" $F -o build/test_status.exe plugin/test_status.cpp plugin/status.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/watch.cpp plugin/link.cpp plugin/hello.cpp plugin/follow.cpp plugin/disguise.cpp plugin/message.cpp plugin/mirror.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/place.cpp plugin/clock.cpp & P="$P $!"
"$CXX" $F -o build/test_lobby.exe plugin/test_lobby.cpp plugin/lobby.cpp & P="$P $!"
"$CXX" $F -municode -o build/test_menu.exe plugin/test_menu.cpp plugin/menu.cpp plugin/status.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/watch.cpp plugin/link.cpp plugin/hello.cpp plugin/follow.cpp plugin/disguise.cpp plugin/message.cpp plugin/mirror.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/place.cpp plugin/clock.cpp & P="$P $!"
"$CXX" $F -o build/test_clock.exe plugin/test_clock.cpp plugin/drive.cpp plugin/ride.cpp plugin/street.cpp plugin/street_words.cpp plugin/calm.cpp plugin/events.cpp plugin/watch.cpp plugin/link.cpp plugin/hello.cpp plugin/follow.cpp plugin/disguise.cpp plugin/message.cpp plugin/mirror.cpp plugin/walk.cpp plugin/trick.cpp plugin/puppet.cpp plugin/place.cpp plugin/clock.cpp & P="$P $!"
"$CXX" $F -municode -o build/test_tag.exe plugin/test_tag.cpp plugin/tag.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test_link.exe plugin/test_link.cpp plugin/link.cpp plugin/hello.cpp plugin/message.cpp & P="$P $!"
"$CXX" $F -o build/test_focus.exe plugin/test_focus.cpp plugin/focus.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -municode -o build/test_front.exe plugin/test_front.cpp plugin/front.cpp plugin/focus.cpp plugin/watch.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -municode -o build/test_events.exe plugin/test_events.cpp plugin/events.cpp plugin/events_watch.cpp plugin/watch.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test_drive.exe plugin/test_drive.cpp plugin/drive.cpp plugin/events.cpp plugin/watch.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test.exe plugin/test.cpp plugin/watch.cpp & P="$P $!"
"$CXX" $F -o build/test_mirror.exe plugin/test_mirror.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -o build/test_live.exe plugin/test_live.cpp $S -ladvapi32 & P="$P $!"
"$CXX" $F -o build/test_look.exe plugin/test_look.cpp plugin/look.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test_car.exe plugin/test_car.cpp plugin/car.cpp plugin/world.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test_notes.exe plugin/test_notes.cpp plugin/notes.cpp plugin/notes_file.cpp plugin/world.cpp plugin/place.cpp & P="$P $!"
"$CXX" $F -o build/test_move.exe plugin/test_move.cpp $S -ladvapi32 & P="$P $!"
bad=0
for p in $P; do wait $p || bad=1; done
[ $bad = 0 ] && echo BUILT || { echo "BUILD FAILED"; exit 1; }
