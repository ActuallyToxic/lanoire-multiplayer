# Plan: a plugin that moves the partner

Written 2026-12-29. **Nothing here is built yet.** Labels are the same as in [MAP.md](MAP.md).

**The question to answer:** can our code put the partner where we want, and do they stay there without a crash?
If yes, a second player can control that body.

## What we build on
- Plugins load from the game's `plugins` folder through `dinput8.dll`, the same way V-Patch does. TESTED for V-Patch only.
- The game has its own function that places a person, at `0x541340`. It is called from 59 places. READ
- The running game has the same code there, shifted by the load address. TESTED (first 16 bytes)

How the game calls it, from its own `TeleportActorAction` (`0x906380`):

    this (ecx) = ActorInstance, 8 values on the stack, the function cleans them up (ret 0x20)
    1 pointer to a 4x4 position and rotation, on a 16-byte boundary
    2 reset state             (ResetActorState, or forced on for longer moves)
    3 move their car too      (TeleportVehicle)
    4 always 1 there          meaning not known
    5 always 1 there          only looked at when the player is the one being placed (READ)
    6 ClearPerceptionEvents
    7 SkipConstrainedMove
    8 ForceWaitForStreaming

The order is READ. The names come from the action's fields, so what each one really does is THEORY.

## Rules for every step
- One change at a time. The next step starts only when the last one passed.
- Check the file's SHA-256 before doing anything. Wrong build: write that to the log and do nothing.
- Check that the partner exists and is an `ActorInstance` before every use. The pointer can go away at any time.
- Do game calls only on the game's own main thread.
- Write a log file next to the plugin.
- Do not edit the game's code bytes, so it cannot clash with V-Patch. Swap one method table entry instead, and only
  if it still holds the expected address.
- Never save the game during a test.
- To remove it: quit the game and delete our one `.asi` file.

## Steps

### 0. Get ready
- Back up the saves folder (about 250 KB) and compare the copies.
- Get a C++ compiler that can build 32-bit plugins. None is installed.
  Pick: llvm-mingw `20261215`, `msvcrt-x86_64.zip`, 165 MB, from github.com/mstorsjo/llvm-mingw. It is a zip, no installer.

### 1. A plugin that only watches
Loads, checks the build, finds a spot that runs once per frame, and logs. It does not move anything.
- **PASSED in the game, 2026-12-29** (`plugin/watcher.cpp`, build 2675.1, DirectX 11, V-Patch 2.0, free roam): 41985 calls in 304
  seconds, one thread, frame times add up to 99.0% of real time, no crash. The first 20 seconds or so were in the menu.
- The spot is method 126 of the graphics engine (`0xD4C0F0`). It gets the frame time, so the log can prove it runs once
  per frame: the frame times must add up to real time.
- The first idea, methods 1, 2 and 3 of the `LANoire` class, does not work: start-up, the loop itself (called once), and
  shut-down. See "The main loop" in [MAP.md](MAP.md).
- Build and test it: `python -I plugin/build.py <llvm-mingw folder> --test --check "<game folder>/LANoire.exe"`
- Use it: put `plugin/out/lanoire-watcher.asi` in the game's `plugins` folder, play for 5 minutes, read the `.log` next to it.
- **Pass:** it runs once per frame, always on the same thread, for 5 minutes, with V-Patch on and no crash.

### 2. Move the partner once
On foot, in the open, standing still. Press F8: place the partner 2 metres to the player's side, using the game's function.
Keep value 8 at 0. If it is 1, the function can go into a waiting loop of its own that also handles window messages
(READ, `0x960E20`). For the player that loop can start by itself on longer moves, for the partner it does not (READ).
In 25 of the 59 calls the game sets value 2 (reset state) to 1, so try that if the partner looks wrong.
Values to start with: `matrix, 0, 0, 1, 1, 0, 0, 0`. At least six of the game's own calls use this set (READ).
- **Pass:** the partner appears there, on the ground, can walk after, and 10 presses in a row do not crash.

### 3. Stop the game's own control
The partner's AI will probably walk them back. Try in this order:
1. Turn off or pause `PartnerController`.
2. Give them a `DestinationController` or `FollowController` order.
3. Place them again every frame. Easiest, but they may slide without walking.
- **Pass:** the partner stays where we put them for 60 seconds.

### 4. Play back a recorded walk
Record the player for 20 seconds, then make the partner follow the same path.
- **Pass:** they follow the path, and we know if the legs move or if they slide.

### 5. Second PC
Send the same data over the home network, about 20 times a second. Only planned after step 4 passes.

## What could go wrong
| Problem | What we do |
|---|---|
| Crash | Read the log, go back one step. The plugin file can be deleted |
| Partner snaps back | Step 3 |
| Partner slides without walking | Find the animation state, still an open question in the map |
| A save goes bad | Restore the backup. Cloud saves may copy a bad one back, so check that too |
| Partner missing in some scenes | Do nothing until they are back |

## Not planned yet
Cars, shooting, cases, joining over the internet, and two players far apart.
V-Patch's code has a non-commercial licence. We only read it to see how plugins load, and copy none of it.
