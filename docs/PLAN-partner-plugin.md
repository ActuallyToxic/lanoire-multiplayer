# Plan: a plugin that moves the partner

Written 2026-12-29. **Steps 0 to 2 are done: our code can place the partner. Step 3 works in a short test: the partner stays put while held. Step 4 passed once at walking speed, running is still too far off. Step 5 has its own plan, [PLAN-second-pc.md](PLAN-second-pc.md), and has run eight times on two PCs.** This page is the start of the work on one PC. What is true today is in that plan. Labels are the same as in [MAP.md](MAP.md).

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

### 0. Get ready (done 2026-12-29)
- Back up the saves folder (about 250 KB) and compare the copies.
- Get a C++ compiler that can build 32-bit plugins. Unpack it as `compiler/`.
  Used: llvm-mingw `20261215`, `msvcrt-x86_64.zip`, 165 MB, from github.com/mstorsjo/llvm-mingw. It is a zip, no installer.

### 1. A plugin that only watches (passed 2026-12-29)
Source in `plugin/`, build with `plugin/build.sh`. Tested outside the game: calls pass through unchanged, counts are
exact, and it does nothing in a program that is not this build.

Loads, checks the build, finds a spot that runs once per frame, and logs. It does not move anything.
- Version 1 watched methods 1, 2 and 3 of the `LANoire` class (`0x9E9A80`, `0x9EE910`, `0x9EEEE0`). TESTED 2026-12-29:
  it ran over 5 minutes of play with V-Patch and no crash, but the first two ran once each and the third never ran.
  None of them is the frame update.
- Version 2 watched three outside functions through the game's import table. TESTED 2026-12-29, over 10 minutes of play
  with V-Patch and no crash:
  - `SteamAPI_RunCallbacks` (one call, at `0x9E7CA6`): about 60 a second at a 60 FPS limit, always the same thread. **We use this one.**
  - `PeekMessageA`: same thread, 60 to 210 a second.
  - FMOD `EventSystem::update`: about 60 a second, but it jumps between threads.
- **Pass:** one of them runs about once per frame, always on the same thread, for 5 minutes, with V-Patch on and no crash.

**A second spot, once for every drawn frame:**
- **PASSED in the game, 2026-12-29** (`plugin/watcher.cpp`, build 2675.1, DirectX 11, V-Patch 2.0, free roam): 41985 calls in 304
  seconds, one thread, frame times add up to 99.0% of real time, no crash. The first 20 seconds or so were in the menu.
- The spot is method 126 of the graphics engine (`0xD4C0F0`). It gets the frame time, so the log can prove it runs once
  per frame: the frame times must add up to real time.
- The first idea, methods 1, 2 and 3 of the `LANoire` class, does not work: start-up, the loop itself (called once), and
  shut-down. See "The main loop" in [MAP.md](MAP.md).
- Build and test it: `python -I plugin/build.py <llvm-mingw folder> --test --check "<game folder>/LANoire.exe"`
- Use it: put `plugin/out/lanoire-watcher.asi` in the game's `plugins` folder, play for 5 minutes, read the `.log` next to it.
- **Pass:** it runs once per frame, always on the same thread, for 5 minutes, with V-Patch on and no crash.

### 2. Move the partner once (passed 2026-12-29, short distance only)
**Result:** 14 presses, no crash. The function put the partner exactly on the spot each time, and they were still there
3 seconds later, on the ground. The user saw the same. What this did not test: the first press moved them only 0.5 m,
and the other 13 sent them to where they already stood, because the player never moved. So longer moves, walking
afterwards, and whether the game pulls them back when the player walks away are all still open.

Built as `build/move/twoladders.asi`. It refuses, and logs why, unless both people exist, both are on foot and they are
within 50 metres. It logs where the partner is 0.1, 1, 3 and 10 seconds later.

On foot, in the open, standing still. Press F8: place the partner 2 metres to the player's side, using the game's function.
Keep value 8 at 0. If it is 1, the function can go into a waiting loop of its own that also handles window messages
(READ, `0x960E20`). For the player that loop can start by itself on longer moves, for the partner it does not (READ).
In 25 of the 59 calls the game sets value 2 (reset state) to 1, so try that if the partner looks wrong.
Values to start with: `matrix, 0, 0, 1, 1, 0, 0, 0`. At least six of the game's own calls use this set (READ).
- **Pass:** the partner appears there, on the ground, can walk after, and 10 presses in a row do not crash.

### 3. Stop the game's own control (works, short test only, 2026-12-29)
**Result:** no crash. F8 put the partner on the spot 10 metres ahead on all 10 presses, and without a hold they walked back.
Held while standing still, the partner did not move at all (0.00 m) while the player walked from 3.7 to 20.7 metres away.
That hold lasted 22 seconds by the clock, part of it with the game paused, so the 60 second mark is not met yet.
**Known limit:** if they are already walking when F9 is pressed, they keep walking for a while (up to 4.6 m in 3 seconds).
THEORY: they finish the walk they had started. Fix built, not run yet: call the game's stop function (`0x5FB9E0`) once the partner behaviour has ended.

How the game decides (READ): it asks each behaviour "do you want to run for this person?". `PartnerBehavior` answers yes
for whoever is in the partner slot (`0x6B5B40`, third entry of the method table at `0x1156A8C`). `IdleBehavior` always
answers yes, so it looks like the fallback (THEORY).

What we do: swap that one table entry. While a person is held, our function answers no for them, and passes every
other question on. No game code is edited, and letting go puts the game's own answer back.

Built as `build/move/twoladders.asi`. F8 sends the partner 10 metres ahead. F9 holds the partner, F9 again lets go.
The log says every 2 seconds where they are, how far from the spot, and if the partner behaviour is still running.

Test, on foot in a wide, flat, open place:
1. F8 without holding, then wait 10 seconds. Shows if a long move works and if they walk back.
2. F9, then walk 20 to 30 metres away for 60 seconds.
3. F9 again. They should start following you again.
- **Pass:** while held, the partner stays within 0.5 metres for 60 seconds, and follows again after letting go. No crash.

If they still walk: place them again when they drift, or use a `FollowController` or `DestinationController` order.

### 4. Copy a recorded walk
Run 1 (2026-12-29): no crash, but the copy itself never played. Recording ended by itself at 20 seconds and the F7 press
4 seconds later cancelled it. In those 4 seconds the held partner did move toward the start of the path. F8 then left them
half in the ground (the user saw it): it used the player's height on sloping ground (THEORY for the cause).
Run 2, same plugin: an 11.6 second walk of 18.5 metres. The partner reached the start in 4.5 seconds and followed for about
5 seconds, at most 1.6 metres off in the once-a-second lines. Then they stopped at -1836.64, 92.01, 3357.14 and stayed there.
Average 3.71 metres off, worst 11.32, so it did not pass. Read live afterwards: an order was stored but there was no path.
First theory: that ground is not on the game's walking map.

Run 3, same plugin, flat ground: 14.5 seconds, 22.6 metres. They got stuck after about 3 seconds and stayed there, average
9.11 metres off, worst 19.20. So a slope is not needed to get stuck, and the cause is NOT known.
Run 4, version 2, flat ground: 20 seconds, 33.6 metres. They ended 1.84 metres from the last spot, but only because the plugin
put them back on the path 8 times. They walked about 1 second, then got stuck. Turning the walking map off did not help.
Average 1.89 metres off, worst 4.03. So step 4 is NOT passed.
Pattern: in runs 2, 3 and 4 they stop about 8 to 10 seconds after the hold starts, however long they had been walking.
READ: with the hold on, the game's IdleBehavior is next in line. Its start (`0x6A8DE0`) stops walking and starts the
FeatureAnimationsSystem at `ActorInstance +0x1620` (seen live, with limits of 10 and 20 seconds). THEORY: a fidget from it
blocks walking. The moves list at `ActorInstance +0xEB8` has on/off bytes: 7 is WalkMove, 8 StandMove.

Run 5, version 2, same place: 19.3 seconds, 15.7 metres with a stop in the middle and turns back. The partner did all of it on
their own: average 0.57 metres off, worst 1.84, 0.03 metres from the last spot, put back 0 times, no crash. This is a PASS at
walking speed. Difference from runs 2 to 4: the partner had already been held for about 3 minutes, not taken straight from following.
So getting stuck seems to happen only soon after a hold starts (THEORY, one good run). Jogging is not tested.

Run 6, version 3, the partner taken straight from following: 20.1 seconds, 53.3 metres, partly running (up to about 6 metres a
second). They did the whole path on their own: 0 put-backs, 0.48 metres from the last spot, no crash, never stuck, so no cure
was needed or tested. Average 2.06 metres off, worst 5.28. In the once-a-second lines the walking part (first 13 seconds) was
1.28 off on average and the part with running 3.36. So it finishes, but misses the 1.5 metre mark when the player runs.
This shows that getting stuck does NOT happen every time after following. The cause is still not known.
One difference: when stuck in run 4, bit 0x08 of `ActorInstance +0x1005` was set, in run 6 it was clear all the way. THEORY that it matters.

Version 3: When the partner gets stuck it tries, 0.6 seconds apart: 1) stop and order
again, 2) the idle behaviour's own ending step (`0x6A8EC0`), stop, order again, 3) put them on the path. The log names the cure
after which they walked a metre on their own, and shows the movement and idle state each second.

Do not open the game from outside while it starts: with the recorder already running it crashed 3 times in a row within about
a second, then reset its settings to 1280x720. The same crash happened earlier with the borderless script already running.
Likely cause, not proven by a run without it. The recorder now waits until the game has been up for a minute (not tested).
`tools/record_partner.py` saves the partner's movement data during the next run to find it. Version 2 tries without the map, and if they still do not move it
puts them on the path every half second.

What the user saw, most likely in run 2 (the log has no later run): the partner walked like them, then after the second F7 ran
off, paused and came back. The log fits: they only follow as usual during recording, then run to the start, then copy. After F9
they went back to following. The user says he walked normally, with no sliding (2026-12-29).

Version 2 ignores F7 and F8 during a copy (F9 stops it), and F8 only uses spots the player has walked over.

Version 2 is built as `build/move/twoladders.asi` and tested outside the game only. F7 records the player 10 times a second, for up to
20 seconds. F7 again ends it. The partner is then held, walks to the start of the path, and follows it with the same timing.
They walk with the game's own go-to-a-point function, 5 orders a second at most, so their legs move (the user saw normal walking in run 2).
If they fall more than 1.5 metres behind they go one speed up. The log gives the distance from the right spot each second,
and the average and worst at the end. A sound plays when recording starts, when it ends, and when the copy is done.

Speeds are picked from metres a second: walk under 2.2, jog under 3.8, run under 5.5. Those limits are guesses.
- **Pass:** they walk the whole path with moving legs, on average within 1.5 metres of the right spot. No crash.

### 5. Second PC
It has its own plan: [PLAN-second-pc.md](PLAN-second-pc.md). Built, and run once on two PCs on 2026-12-30.

## What could go wrong
| Problem | What we do |
|---|---|
| Crash | Read the log, go back one step. The plugin file can be deleted |
| Partner snaps back | Step 3 |
| Partner slides without walking | Find the animation state, still an open question in the map |
| A save goes bad | Restore the backup. Cloud saves may copy a bad one back, so check that too |
| Partner missing in some scenes | Do nothing until they are back |

## Not planned yet
Shooting, and two players far apart. Joining over the internet is in [PLAN-second-pc.md](PLAN-second-pc.md), cars and cases are in
[PLAN-true-multiplayer.md](PLAN-true-multiplayer.md).
V-Patch's code has a non-commercial licence. We only read it to see how plugins load, and copy none of it.
