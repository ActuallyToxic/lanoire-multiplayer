# Map of LANoire.exe

Made 2026-12-29 by reading the file on disk. **Nothing here has been tested in the running game yet.**

File: 18,817,432 bytes, SHA-256 `47faed877e2561187b391aee0781d4695e4371e1de2d27861878fa4a0a8b3681`.
Addresses assume the program loads at `0x400000`. Windows can load it elsewhere, so a mod must use
`real address = module base + (address - 0x400000)`. Other builds will have other addresses.

## Labels
- **READ**: read straight from the file
- **THEORY**: fits what is in the file, not tested

## The basics (READ)
- 32-bit, compiled with Visual C++ 2008 (it uses MSVCR90). The main code is readable, not encrypted.
- C++ class names are still inside: 7,493 method tables for 6,886 classes.
- Physics and animation text is from Havok, newest version string 5.5.0-r1. Sound is FMOD, video is Bink.
- No text in the file contains "multiplayer". It does use Windows sockets and web calls, but no
  player-to-player system was found. Only names and text were searched for this.
- Settings and mission objects register their fields by name: 10,349 fields found, 9,976 tied to a class.

## Managers
Each is a single object. The global address holds a pointer to it. The class and vtable are READ.
The global address is a strong THEORY: it is written where the object is built, and code loads it often.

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

## Finding the player (THEORY)
    PlayableCharacterManager = *(0x1526508)
    current player Actor     = *(PlayableCharacterManager + 0x10)   read in 1046 places
    partner Actor            = *(PlayableCharacterManager + 0x14)   read in 90 places

Both lead to the same kind of object: code then reads the same offsets from each (`+0x18C`, `+0xC8`, `+0x194`, `+0x1668`).
`Actor` holds the setup (outfit, weapon, faction). `ActorInstance` looks like the live body in the world:
it is tied to character physics, collisions and the navigation mesh. **Where the position is kept is not known yet.**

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

Best first idea (THEORY): take over the partner. The game already spawns, animates, seats and moves them.

## Not known yet
- Where position, facing and animation state sit in memory
- How to call the actions above safely, and from which thread
- Whether two bodies far apart work, since the city loads around one player
- What the 373 fields without an owner belong to

## Next tests, in order
1. Read only: follow the player pointer in the running game and check it lands on an `Actor`.
2. Read only: walk around and find which numbers change with position.
3. Same for the partner slot, with a partner present.
4. Only then try to move the partner from code.

## Field type codes
Guesses from the names: 3 decimal number, 4 yes/no, 5 vector, 7 position and rotation, 30 pointer, 40 link to another object.
