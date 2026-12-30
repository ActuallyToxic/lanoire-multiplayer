# Map of LANoire.exe

Made 2026-12-29 by reading the file on disk, then checked the same day in the running game with read-only tools.

File: 18,817,432 bytes, SHA-256 `47faed877e2561187b391aee0781d4695e4371e1de2d27861878fa4a0a8b3681`.
Addresses assume the program loads at `0x400000`. Windows can load it elsewhere, so a mod must use
`real address = module base + (address - 0x400000)`. Other builds will have other addresses.

## Labels
- **READ**: read straight from the file
- **TESTED**: seen in the running game, build 2675.1, one PC, one play session
- **THEORY**: fits what is in the file, not tested

## The basics (READ)
- 32-bit, compiled with Visual C++ 2008 (it uses MSVCR90). Most of the main code is readable in the file, but some
  functions are scrambled there and only make sense in the running game (seen at `0x401870` and `0x4F26D0`).
- C++ class names are still inside: 7,493 method tables for 6,886 classes.
- Physics and animation text is from Havok, newest version string 5.5.0-r1. Sound is FMOD, video is Bink.
- No text in the file contains "multiplayer". It does use Windows sockets and web calls, but no
  player-to-player system was found. Only names and text were searched for this.
- Settings and mission objects register their fields by name: 10,349 fields found, 9,976 tied to a class.

## Managers
Each is a single object. The global address holds a pointer to it. The class and vtable are READ.
The global address is TESTED: of 259 found, 230 pointed at exactly the right class, 5 at a more specific
version of it (for example `LANoireInputManager` for `InputManager`), and 24 were empty at the time. Check: `tools/live.py`.

| Manager | Global | Vtable | Loads in code |
|---|---|---|---|
| PlayableCharacterManager | `0x1526508` | `0x11F9790` | 2073 |
| ActorManager | `0x152652C` | `0x1126D20` | 269 |
| VehicleManager | `0x1526530` | `0x1218078` | 305 |
| CaseManager | `0x1526570` | `0x11E4110` | 276 |
| PedestrianManager | `0x15265F0` | `0x1128B70` | 134 |
| TrafficManager | `0x1526690` | `0x11F9710` | 92 |
| InputManager | `0x152650C` | `0x125EECC` | not counted |
| GameApplication | `0x1526548` | `0x12555EC` | not counted |
| StreamingSystem | `0x1526678` | `0x12475E4` | not counted |

## Finding the player (TESTED)
    PlayableCharacterManager = *(0x1526508)
    player ActorInstance     = *(PlayableCharacterManager + 0x10)
    partner ActorInstance    = *(PlayableCharacterManager + 0x14)

`ActorInstance` is the live body in the world. `Actor` holds the setup (outfit, weapon, faction).

| Offset in ActorInstance | What | Known by |
|---|---|---|
| `+0xC8` | pointer to its `Actor` | TESTED |
| `+0x150` | pointer to `Character` | TESTED |
| `+0x168` | pointer to `hkpRigidBody` (physics body) | TESTED |
| `+0x18C` | pointer to what they are doing now, one of the state objects inside the same `ActorInstance` | TESTED for driving |
| `+0x190`, `+0x194` | pointers to `AnimationGroup` | TESTED |
| `+0x1A0` | position and rotation, 4x4 decimal numbers, newest | TESTED |
| `+0x1E0` | the same, usually slightly behind. THEORY: the previous frame | see left |

Inside the block at `+0x1A0`: x is `+0x1D0`, height is `+0x1D4`, z is `+0x1D8`, and the third row (`+0x1C0`) is
the facing direction. Units look like metres (THEORY): two people in a car read 0.6 apart.
How it was tested: the numbers followed player and partner walking to a car, getting in and driving.
Travel matched the third row at 0.86 out of 1. Check: `tools/watch.py`.

States inside `ActorInstance` (TESTED that they are there): `Actor_OnFoot +0x1A60`, `Actor_Vehicle +0x1CC4`, `Actor_Brawling +0x1690`,
`Actor_Climbing +0x16D0`, `Actor_Cover +0x1760`, `Actor_Shooting +0x1804`, `Actor_Dead +0x1830`, `Actor_Falling +0x1860`,
`Actor_Seated +0x1B60`. `+0x1CD4` is a 2-byte link to the car: player and partner in one car had the same value (TESTED once).

`+0x60` also holds a 4x4 block, but its numbers jump around. What it is for is not known.

## Pieces multiplayer could use
The game's missions already do these things, so a mod may be able to call them. Fields are READ, using them is THEORY.

| Need | Game class | Useful fields |
|---|---|---|
| Second body | `Actor`, `ActorInstance`, `PartnerSpawnController` | `Partner +0x24`, `InitiallySpawn +0x30`, `InitialTransform +0x40` |
| Put it somewhere | `TeleportActorAction` | `Actor +0xC`, `Location +0x10`, `SnapToGround +0x54` |
| Make it walk | `DestinationController` | `MoveSpeed +0x24`, `Destinations +0x34`, `CanStrafeAndShoot +0x7D` |
| Follow a player | `FollowController` | `Actor +0x28`, `ActorToFollow +0x2A`, `DistanceToTarget +0x2C` |
| Play set actions | `ScriptedController` | `Actor +0x28`, `ScriptedActions +0x2C` |
| Change who you play | `SwitchPlayerCharacterAction` | `NewPlayerCharacter +0xC`, `SpawnPoint +0x10` |
| Move cars | `TeleportVehicleAction` | `CaseVehicle +0x54`, `Transform +0x10` |

The game's own function for placing a person is at `0x541340` (59 callers). TESTED: calling it from our plugin moves the partner. Details and the plan to use it:
[PLAN-partner-plugin.md](PLAN-partner-plugin.md).

Behaviour controllers (READ): `+0x24` is on or off, `+0x25` is off for good. Method 7 of the table switches one on, method 8
switches it off. This is what the game's `SetBehaviorControllerStateAction` does. Whether someone acts as the partner
does not depend on a controller, only on being in the partner slot (`0x6B5B40`).

### Walking
Each person has a movement part at `ActorInstance +0xE40`. Its first value points back to the person (TESTED for player and
partner). It keeps walking on its own after the behaviour that started it has ended (TESTED).

| Function | What | How it is called (READ) |
|---|---|---|
| `0x5FDC40` | go to a point | `esi` = movement part, 9 stack values: point, 0, 0, 0, stop distance, path profile, use navigation mesh, 0, 0.3. Cleans up (ret 0x24) |
| `0x5FC0C0` | set the speed | `ecx` = speed, `al` = 0, stack: movement part, 1.0. Cleans up (ret 8) |
| `0x5FB9E0` | stop walking | `ecx` = movement part, `al` = 1 |

Calling these from the plugin makes the partner walk with normal leg movement (TESTED, seen by the user 2026-12-29).

Speeds, from the game's own text: -2 stand, 0 walk, 1 jog, 2 run, 3 sprint.

Best first idea (THEORY): take over the partner. The game already spawns, animates, seats and moves them.

## Not known yet
- Where the current animation sits in memory
- Whether writing to the position moves the body, or the game puts it straight back
- How to call the actions above safely, and from which thread
- Whether two bodies far apart work, since the city loads around one player
- What the 373 fields without an owner belong to

## Next tests, in order
1. Read only: find the current animation or movement state, and the car a person is in.
2. Change the game for the first time: a small plugin that moves the partner. Back up saves first.
3. Drive the partner from recorded movement, then from a second PC.

## Field type codes
Guesses from the names: 3 decimal number, 4 yes/no, 5 vector, 7 position and rotation, 30 pointer, 40 link to another object.
