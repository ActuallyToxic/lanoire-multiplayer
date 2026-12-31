# Note on test 7

From both logs, both videos and the code. Nothing here is fixed yet. No code was changed.

READ = seen in the code or in LANoire.exe. SEEN = in a log or a video. THEORY = not proven.

## The guest cannot get into street cars

- READ: `street.cpp` puts the game's "Immobile" mark on every copied street car (`Rails(..., true)` in `MakeCar`, and again every frame in `MoveCar`). It is the car's `+0x135B`, bit value 1.
- READ: the game's own text says an immobile vehicle "cannot be driven by the player".
- READ: `Street::Show` takes the mark off only when the player already sits in the car.
- THEORY: the mark also stops the player from getting in, so that moment never comes. The code that offers a car to the player (`0x42D220`) is in the scrambled part of the file and was not read.
- Not checked: cars with a driver, simple physics, and if the key was pressed in the video.
- To try: near a standing, empty copy, take the mark off and give the car normal physics. Put it back when the player walks away. Write it in the log.

## Fence jumps are never copied

- READ and SEEN: the landing spot in the jump message is an offset from the person, and the check takes it for a place in the world, so it refuses it.
- SEEN: the partner is then moved through the fence, flickers, and does his own jump about 1.4 seconds late.
- To try: send the person's spot plus the offset. If a jump is still not copied, do not push him through the fence.

## The guest's street is thrown away when the host climbs

- READ and SEEN: on a ladder the host counts as loading, so nothing about the street is sent. After 5 seconds the guest drops it. This happened 3 times.
- To try: do not count climbing as a load.

## The second try on a ladder

- READ and SEEN: the partner gets on only once for each climb. If he comes off, he does not get on again. This happened once.
- To try: let him on again while the friend is still on the same ladder.
