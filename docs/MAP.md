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
`Actor_Seated +0x1B60`, `Actor_Ledge +0x1950`, `Actor_OnGround +0x1B10`, `Actor_PlayAnimation +0x1B18`, `Actor_Tackle +0x1BE0`. `+0x1CD4` is a 2-byte link to the car: player and partner in one car had the same value (TESTED once).

`+0x60` also holds a 4x4 block, but its numbers jump around. What it is for is not known.

## Cars and how they are saved
A car the story knows is a `CaseVehicle`. The car on the street is a `VehicleInstance`. READ, unless it says TESTED.

| In `CaseVehicle` | What |
|---|---|
| `+0xC` | pointer to its name, for example `Kelsos_Chevrolet`. TESTED |
| `+0x28` | link to its `VehicleType`. TESTED |
| `+0x138` | link to the `VehicleInstance`, `0xFFFF` when it is not in the world. TESTED |
| `+0x13E` | 1 while the game is still fetching it |
| `+0x150` | starting position and rotation, 4x4 decimal numbers. TESTED |
| `+0x190` | 1 if it should be in the world. TESTED |

- `VehicleInstance +0xFE0` is where the car is now, 4x4, position at `+0x1010`. TESTED: it matched the player sitting in it.
- **A link** is 2 bytes. The object is at `[[0x15264D4] + 8] + 8 * link + 4`. TESTED
- **List of all `CaseVehicle`:** `TrafficManager` (`0x1526690`) `+0x174` first, `+0x178` end. TESTED: 13 in Traffic free roam, one of
  them in the world. The car the player drove there was not one of them. Their link: `PlayableCharacterManager +0x2C76`. TESTED
- **What a save holds:** 65 bytes, `+0x150` and `+0x190`. Not the speed, the damage or where the car is now. TESTED live: a car's
  starting position stayed the same while the car itself was a kilometre away.
- The game's teleport action moves the car and writes the new spot to `+0x150` as well.

| Function | What it does | How it is called |
|---|---|---|
| `0xB44470` | puts a vehicle somewhere, on the ground. 14 callers. TESTED from our plugin | `eax` matrix, `ecx` `VehicleInstance` |
| `0x95C7C0` | fetches a `CaseVehicle` into the world. TESTED | two values: the car, force. Cleans the stack |
| `0x95C970` | takes it out of the world. TESTED | the same |

**How a car moves (READ, and used with two PCs since run 4):**
| In `VehicleInstance` | What |
|---|---|
| `+0x115C` | its body, `hkpRigidBody`. `+0x110` position, `+0x1A0` speed, `+0x1B0` spin, `+0xD8` kind of motion (7 cannot move, 6 has no gravity and keeps its speed, see below), `+8` is 0 when it is not in the physics world |
| `+0x134C` | its wheels and engine, `CarDynamicsInstance`. `+0x754` speed as one number |
| `+0x12D0`, `+0x12D4`, `+0x12D8`, `+0x12DC` | gas, brake, handbrake, steering. THEORY, from how the driving code fills them. For a car without a driver the game does not use them |

| Function | What it does | How it is called |
|---|---|---|
| `0xE25930` | wakes a body and sets its speed | `eax` 4 numbers, stack: address of the pointer to the body. Cleans the stack |
| Table of the motion (`body + 0xD0`) `+0x44` | sets its spin | `ecx` = `body + 0xD0`, stack: 4 numbers |
| `0xE5FAE0` | tells wheels and engine about the new speed. The game calls it after every change | stack: `CarDynamicsInstance`. Cleans the stack |
| `0xB45BA0` | gives a car a speed in the direction it goes, does all three steps itself | `ecx` car, stack: metres a second |

**Simple and full physics (READ, checked with the numbers in both logs of run 5):** every car has two ways to move. The number is at `VehicleInstance +0x10DE`.

| `+0x10DE` | What | Kind of motion |
|---|---|---|
| 2 | simple: it only follows the speed it is given. No gravity, no ground, nothing can push it. The game uses it where the street around the car is not loaded | 6 |
| 0 | full: weight, springs, wheels | asked for as 1. The logs show 4 then, a body with weight (THEORY: the physics library picks 4 by the shape) |

- `0xB46560` changes it: `eax` = pointer to the number, `esi` = car. `0xB4AE40` does that by itself every frame: full when the street is loaded there (`+0x1158` bit 2), simple when it is not.
- `0xB470F0` keeps a car simple: `eax` = car, `cl` = 1. The mark is `+0x135B` bit 1. `cl` = 0 lets it go again. The game does this itself for scenes.
- The game's own text calls that mark "Immobile": the car "cannot be moved by impact and cannot be driven by the player, but can take damage and can be driven by NPCs" (READ at `0x1211520`, and `0xAF10E0` never gives such a car full physics).
  Every street car we made for the guest had it, all the time. In runs 6 and 7 the guest got into none of them with the normal key (SEEN), in run 5, before the shared street, into several. THEORY: this is the cause.
  The function that offers a car to the player, `0x42D220`, is scrambled in the file. `Street::Loosen` takes the mark off a standing car within 6 m of the guest and puts it back at 9 m, or for 2 s when the car is pushed over 1 m away. TESTED in run 8: the guest got into a police car on the street with the normal key, twice.
- `+0x135B` bit value 2 means **driveable** (READ). `0xB40BE0` fills it from the kind of car. The game's text for the opposite (`0x1211478`): "An undriveable vehicle cannot be entered".
- `+0x1358` counts "unbreakable", `+0x1359` counts "constrain damage". The vehicle controller `0xB326D0` sets all of these (READ).
- `[0x1526918]+0x10` is the car the game's own hints pick as the one near the player, filled by `0x91FE10` about 4 times a second (READ). The mod only reads it, for the log.
- `0x601350` is the check of the move "get in a car": speed, seat, who has the door, distance (READ). The file is scrambled from `0x401000` to `0x4FAFFF`, so `0x42D220` was not read.
- A simple car needs its height and slope given too, and a speed of 0 when it should stand.
- **We had these two the wrong way round until 2026-12-30:** the notes said 4 is the one without gravity. So the height was given to the car with weight and not to the one without.

**Pedals (READ):** method 15 of `CarDynamicsInstance` (`0xE52390`) takes the pedals and fills these. For a car without a driver it gets nothing and leaves them as they are.
`+0x24` steering, `+0x28` gas, `+0x2C` how fast the gas works, `+0x30` brake from 0 to 1, `+0x22` = 1 parked with the hand brake on. `+0x21` does nearly the same. Gas over 0.15 or brake over 0.5 takes both off.

**The kind of a car (READ):** a `VehicleType` has its name at `+0xC` and its model at `+0x24`. All of them are in the list at `VehicleManager +0x18` to `+0x1C`. A `CaseVehicle` has a link to its kind at `+0x28`.
`0x95C7C0`, which lets it appear, reads that link once, at the start. So it can point to another kind for that one call. `+0xE5` says if there is something extra at `+0x60` for its own kind.

**Seats (READ, and used with two PCs since run 4):**
- `VehicleInstance +0x11D0`, 36 bytes for each of 4 seats. `+0xC` bit 2: there is such a seat. `+0xE`: link to who sits in it, `0xFFFF` when empty. Seat 0 is the wheel.
- Person `+0x1CD8`: the number of their seat, when they are in a car.
- `VehicleInstance +0x1340` is not 0 when the game's own driver has the car. That is an `AIVehicle`. `0xAF3C90` gives a car one, `0xAF3D30` takes it out (`ecx` = the manager at `0x1526744`, stack: car, `al` 0. Cleans the stack).
  A `CaseVehicle` gets one when it appears (`0x95C328`). It goes when a person sits down in seat 0 (`0x5E0239`).

| Function | What it does | How it is called |
|---|---|---|
| `0x53D110` | puts a person in a seat at once. The game does it with the player (seat 0) and the partner (seat 1) itself, at `0xA3B8B7`. `al` = 0 when the seat is taken | `eax` person, stack: car, seat, 1, 0. Cleans the stack |
| `0x53D000` | back on foot at once. Leaving the car frees the seat | `eax` person |

A car without a driver is still simulated every frame (`0xB4B1BE`), as long as its body is in the physics world.

**Getting out with the animation (READ, and TESTED with two PCs: he gets out by the door):** the part of a person that sits in cars is at person `+0x1CC4`. Its `+0x1C` (person `+0x1CE0`) says what they do: 8 sit, 2 get out.
They still count as in the car while the animation plays (TESTED: both event logs of run 4 go from "Vehicle" straight to "OnFoot").
- `+0x40` (person `+0x1D04`) counts down to getting out. No countdown is the largest float there is. The game's own `ExitVehicleAction` (`0x8DE500`) only writes 0 there, and bit 4 of `+0x32` when the door has to be closed.
- At 0 the game tries every frame (`0x5E0370`) until the car is slow enough and stands on its wheels (`VehicleInstance +0x10DD` = 1), then the animation starts (`0x5E0990`).

**Taking a car off the street (READ, not tried in the game yet):** `VehicleInstance +0x10DC` is the kind: 1 its own or the story's, 2 street traffic, 3 bus, 4 and 5 trolley.
- `0xB61610` (`eax` = the car) gives it back to whoever made it. For traffic that is `0xA58B20`, which takes out the driver first.
- The game does this itself for a scene (`ClearInconvenientVehiclesAction`, `0x8D3B30`) and for cars far away (`0xA58765`). It leaves these alone: `+0x1356` not 0 (somebody uses it), `+0x1344` (a story car),
  `+0x1348`, and a car whose driver is needed: `0x6727F0` (`eax` = the `AIVehicle` at `+0x1340`) gives `al` = 0. We leave the same ones alone.

**Saving into our own memory:** `0x13F1264` points at the stream everything saves to, and is 0 when nobody saves. Point it at a
`TB::StaticContinuousMemoryStream` (table `0x11AF5CC`, data `+8`, size `+0xC`, position `+0x10`), then call the object's method 4
to save or method 5 to load. The game's own save code does exactly this. TESTED from our plugin, in the middle of play.

## The notebook and how it is saved (READ. Saving, loading and adding an entry are TESTED from our plugin)
| In a `NotebookEntry` (clue, place, person, objective) | What |
|---|---|
| `+0xC` | pointer to its name |
| `+0x4C` | link to its case |
| `+0x50` | 1 when it is expired |
| `+0x51` | its number in the notebook, 255 when it was not found yet |
| `+0x54`, `+0x58` | which text it shows |

- A saved entry is 10 bytes: `+0x50`, `+0x51`, `+0x54`, `+0x58`. An objective is the same. Clues, places and people add some more.
- **The whole notebook is one object**, `NotebookEntryCollection` (table `0x11E4ACC`). The way there: `CaseManager` (`0x1526570`) `+0x5C`
  link to the case, case `+0x100` link to the list. In it: clues `+0x3C`, places `+0x4C`, people `+0x5C`, objectives `+0x6C`, all
  entries `+0x24`. Its method 4 saves everything at once, method 5 loads it. Free roam has none. TESTED
- **Links are saved as names, not as addresses** (`0xCD9E10` save, `0xCDA250` load). So saved bytes should mean the same on another PC. THEORY
- **If a name is not found on load**, the game puts the link on a waiting list and goes on (`0x1418A68` end of the list, 0x34 bytes each). The list
  keeps the address of the link itself (READ). So check that all names in the host's bytes exist here before loading them. THEORY: if the object is
  gone when the name turns up, the game writes into memory that is no longer its own.
- `SetCaseClueInspectedAction` (`0x8F36D0`) sets the clue's bytes `+0x32` and `+0x33`. When its own byte `+0xE` is set, it also calls the
  trophy code (`0x945F50`, `TrophyManager`). Loading the notebook from bytes does not use this step (READ). Not known: if a case goes on
  after a clue that came from bytes.
- Every group in a save starts with a check number of its contents. If it does not match, the game skips that group.
- `0x9D5440` adds an entry: `ecx` entry, then quiet, quiet question, also when expired. Quiet means no pop-up. `0xC146B0` shows the pop-up.
- `0x9CE190` refreshes the notebook's pages: `esi` is the `Notebook` (`0x1526578`), one value.
- The case itself keeps a full save of the last checkpoint: `+0x104` bytes, `+0x108` room for 81920. `0x948D20` writes it, `0x948E00` loads it.
  THEORY: that is what a guest needs when they join.

## Leaving the window (READ)
| Address | What |
|---|---|
| `0x9F1860` | the window's own message function. `WM_ACTIVATEAPP` goes to `0x9F1B20`, then it catches the mouse (`0x9F1F00`) or lets it go |
| `0x9F1B20` | the window got or lost the front. **First it paints the window black** (`BitBlt` with `BLACKNESS`, `0x9F1B4C`), both ways and always. Then it opens the pause menu, mutes the sound, tells the engine. Stack: window, 1 or 0. Cleans the stack |
| `0x1394598`, bit 2 | `-ignorefocus` was given. Then `0x9F1B20` does nothing, unless the window is fullscreen |
| `0x15269A4` | pointer to the window: `+0x10` fullscreen, `+0x20` is in front |
| `0x9EEDFA` | the main loop asks `+0x20`. When it is 0 it skips `0x9E7BA0`, so no world, no picture and **no Steam** (`SteamAPI_RunCallbacks` is called there, `0x9E7CA8`). It still handles window messages |
| `0xC6BBE0` | the same kind of waiting, but only for the films at the start (`logos.bik`) |
| `0x9F1F00` | puts the mouse in the middle (`0x9F1CC0`) and locks it in the window (`ClipCursor`, `SetCapture`). Also called when the window changes size, in front or not |
| `0x9EA094` | start-up asks for the `Fullscreen` setting. The answer goes to the window and to the engine |
| `0x152657C` | pointer to the input devices: list at `+0`, end at `+4`, window at `+0x2C` |
| Device `+0x14`, `+0x18` | state now and before, 0x48 bytes each. Keyboard: 256 bits. Mouse: buttons `+0`, place `+0x20`, movement `+0x28` |

`PCKeyboard` (table `0x1238988`) and `PCMouse` (`0x123899C`) keep the last state when they cannot be read.

## The pause menu and the yes or no box (READ, used by `plugin/menu.cpp`)
Every open screen is in a list: manager at `0x1526684`, first at `+0x74`, end at `+0x78`. Its function `0xC6AB50` runs them from the top one down. A screen's state is
at `+0xB0`: 1 opening, 2 open, 3 closing, 0 gone. Method 12 opens it, method 15 is its frame (seconds, input). A frame that answers yes keeps the input from the screens below.

| What | Where |
|---|---|
| The pause menu | `UIPauseMenu`, table `0x12319FC`, pointer at `0x15267D4` |
| Its tabs | 8 from `+0xE0`, 0x24 bytes each: Map, Log, Outfits, Statistics, **Social Club (`+0x170`)**, Options, Restart, Quit. The first 2 bytes link to the label, byte 2 says if it can be chosen |
| The chosen tab | `+0x200` |
| What happens on confirm | a list of 8 addresses at `0xBFA2D8`. Social Club's is at `0xBFA2E8` and goes to `0xBF9F76`, which only opens Rockstar's overlay. Going on at `0xBF9F8C` skips that |
| The yes or no box | `UIYesNo`, table `0x12316CC`, pointer at `0x15268D0`. Title `+0xE0`, text `+0x104`, left `+0x128`, right `+0x14C`, OK `+0x170` |
| Its kind | `+0x1F8`: 0 two buttons, 4 only OK. 2 has three, but then the text changes with the button, and we do not use it |
| Its answer | `+0x20C`: 1 left or OK, 0 right or Escape. Read it when the box has left the list |
| Own words in it | set `+0x1F7`, then the box does not look its words up. The game does this itself at `0xC045F0` |
| Write on a label | `0xC6FBE0` (label in ecx; text, 0). Text: a pointer, the length, the room. The label needs something at `+0xD0`, and shows when `+0x88` is 1 |
| Open a screen | `0xC6C9B0` (manager in eax, screen in edi). Never while it is still in the list |

## The main loop (READ)
| Address | What it does |
|---|---|
| `0x9E9A80` | `LANoire` method 1: start-up |
| `0x9EE910` | method 2: the main loop. Called once, it jumps back to its own start through `0x9EED40` and never returns |
| `0x9EEEE0` | method 3: shut-down |
| `0x9EE930` | the work of one frame. Called directly by the loop, so it is in no method table |

Inside one frame, in this order:
1. The loop waits until the job from step 4 is done, then handles window messages. `SteamAPI_RunCallbacks` comes after that
   wait, so the world is not being updated while our hook there runs.
2. `I3DEngine` method 126 (`0xD4C0F0`) is called with the frame time in seconds. `DX9_Engine` and `DX11_Engine` share it.
   TESTED on DirectX 11: once per frame, always the same thread, over 304 seconds.
3. Triggers, props, actors, cinematics and vehicles get their direct calls.
4. A job with the function `0x9E8B50` is handed out, then drawing starts (`I3DEngine` methods 5 and 6).

THEORY: the job is the world update and runs on another thread while the picture is drawn. Then step 2 is the safest
moment to change something, because the last update is finished and the next one has not started.
Steps 2 to 4 are skipped while the game window is not active (THEORY, from a yes/no it checks first).

## Everything that happens (READ, used by the event log)
| What | Where |
|---|---|
| All people | `ActorManager` (`0x152652C`) `+0x38` first, `+0x60` how many. Each is an `ActorInstance` |
| All cars | `VehicleManager` (`0x1526530`) `+0x20C` first, `+0x210` end. Each is a `VehicleInstance`, its type at `+0xB0` |
| Can not be hurt | `Actor +0x1D9`, the `Actor` is at person `+0xC8`. Asked at `0x52B860` (hurt by anyone) and `0x52B8D0` (hurt by the player), first thing in `0x569390`. READ |
| Health of a person | `ActorInstance +0x9E0` now, `+0x9DC` most. `0x569040` sets it (`esi` = person `+ 0x9D0`), `0x569390` takes some away |
| Number of the state | first 4 bytes after the table of the state object: 1 brawling, 2 dead, 7 on foot, 10 in a car, 11 falling, 13 climbing, 14 shooting |
| Damage of a car | `VehicleInstance +0xF54`. `+0x10DD`: 0 it moves, 1 it stands on its wheels, 2 it lies on its roof, 3 to 6 on a side or an end (READ at `0xB4B3B7`). Before 2026-12-30 it said here that 1 is the roof, that was wrong |
| Signs others react to: has fired, is aiming, siren on, car collision, explosion | `InterestingEventManager` (`0x1526648`) `+0x10` first, `+0x14` end. Bits at `+0x68` and `+0x6C` of each. A person's own one is the link at `+0x1DB2`, a car's at `+0x1354` |
| An action of a mission | 298 kinds, all with the same table: `+8` does it, `ecx` = the action |
| What somebody has in mind | 44 kinds of `Behavior`: `+0x24` begins, `+0x28` ends, both with person and data. `+0x30` gives its name |
| A screen of the game | every `UILayer` has its state at `+0xB0`: 0 gone, 2 showing, 1 and 3 in between |
| Conversations going on | `ConversationManager` (`0x1526584`) `+0x1C8` first, `+0x1CC` end |
| The cutscene going on | link at `CinematicLANoireManager` (`0x1526664`) `+8` |

## Free roam and the debug menu
- No test map was found. `out.wad.pc` names 65 cases, all of them story, street crime, tutorial or free roam. (READ)
- Free roam is a normal case, one per desk except Patrol: `root.cases.traffic.trafficfreeroam`, and the same for `homicide`,
  `vice` and `arson`. The game's own text says finishing a desk unlocks it. (READ)
- The developers' debug menu is still in the game: classes `DebugMenu` and `DebugMenuItem...`, and its item list in
  `out.wad.pc`. No key for it was found in `out.wad.pc`. (READ)
- Help text mentions a `--case` launch option. It was not found among the options the game registers. Not tried yet.

| Debug item | Code (READ) | Use (THEORY) |
|---|---|---|
| Unlock All Cases For Replay | `0x7F1D90`, calls `0x7F57D0` | makes free roam available. That function leads to save code, so it probably writes to the save |
| Generate a partner | `0x7A9800`, calls `0xA39BF0` with `PlayableCharacterManager` in edi and 0 in ecx | a body for the second player |

The list also has a police car, god mode, time of day, weather and "always incognito". All of it is untested in the game.

## The street: cars and people (READ, used by `plugin/street.cpp`, worked in the game in run 6)
The first bytes of all of these are compared with the program before anything is called.

| Where | What |
|---|---|
| `VehicleManager` (`0x1526530`) `+0x1EC`, `+0x1FC`, `+0x20C` | lists: free cars, cars in use, cars in the world. The end of each is 4 further |
| `VehicleInstance +0x1356` | how many use it. Not 0: the game does not take it away |
| `VehicleInstance +0x1348`, `+0x19C4`, `+0x19C6` bit 0x20 | its parking spot, its colour, is it in the world |
| `VehicleInstance +0x19C4` | the number of its paint in the list of its kind. 0xFF: a paint of its own, outside the list (story cars, put on by `0xB4C710`) |
| the kind (`VehicleInstance +0xB0`) `+0x74`, `+0x78` | the list of paints, 0x80 bytes each |
| `VehicleInstance +0x140`, `+0x24C` | the paint it wears now, and the second look that goes with it |
| `VehicleInstance +0x11D0`, 36 bytes a seat | the first 10 bytes are the look of who should sit there. The person is only made when the car is close |
| `PedestrianManager` (`0x15265F0`) `+0x14` to `+0x18` | people in the world |
| `PedestrianManager +0xC4` | 0: everybody nobody uses is taken away and nobody new comes. Looked at every frame (`0x5839AC`) |
| `0x15266C8` `+0x1C` to `+0x20` | all heads, name at `+0xC` |
| `0x15267C4` | the queue for loading a kind of car |
| `0x152696C` `+0x68`, `+0x6C` | how many kinds of car and how many cars may be there |

The game had at most 75 cars and 100 people at a time (TESTED, log of run 5).

| Function | What it does | How it is called |
|---|---|---|
| `0xA589B0` | street traffic on or off | `al`, stack: `TrafficManager` |
| `0xA58A40` | takes the parked cars away | stack: `TrafficManager` |
| `0xA4F010` | buses on or off | `edi` = `BusManager`, stack: 0 |
| `0xA6F640` | loads a kind of car | `ecx` = the kind, stack: queue, 0xC, a spot that is no spot, -1.0 |
| `0xB5B3E0` | takes a free car and makes it that kind. 0 when there is none | `eax` = `VehicleManager`, stack: the kind |
| `0xB4C7E0`, `0xB46730`, `0xB44130` | paints it, puts it in the world, shuts its doors | `esi` = car. The second: `ecx` = matrix, stack: car, 0 |
| `0xB4D3E0` | picks the second look for the paint. The game does it when it puts a car in the world, so a car that already stands needs both | `eax` = car |
| `0xB40BE0` | sets up a car that was just made. **It rolls a paint by chance** (`0xB6EDA0`, stored at `0xB41C08`) | from `0xB5B3E0` |
| `0xB47020` | uses a car, or stops using it | `eax` = car, stack: 1 or 0 |
| `0xA5E4D0` | makes the people whose looks are in the seats | stack: car, 0 |
| `0xB447B0` | everybody out of a car. People of the street are taken away | `edx` = car, stack: 1 |
| `0x5853B0`, `0x5862B0` | makes a person of the street, takes one away | see `plugin/street.cpp` |
| `0x57F0F0`, `0x57EC40` | reads somebody's look, clears a look | stack: where to, `Actor`. The second: `ecx` |
| `0x52AD10` | uses a person, or stops using them | `eax` = `Actor`, `dl` = 1 or 0 |

**What people want to do:** every kind of behaviour has a table, and the third method in it answers "do you want to run?". Each frame `0x67DB90` asks them in order and starts the first that says yes.
There are 44 kinds. For the people who come from the friend's street, 39 of them say no: all but being dead, standing around, partner, player and scripted ones. The rest of the game is not changed.

## Writing on the screen (READ 2026-12-30, used by `plugin/tag.cpp`, names seen in the game in run 7, the box in run 8)
**Signing up to draw.** `0xD4CF80` (ecx the engine at `0x15264E0`, stack: function, order) puts a function without arguments in a list at engine `+0xC4`, sorted by
order. `0xD4D080` calls them all at the end of every picture, on the main thread. All menus and hints are one such function, `0xC6B0A0`, order 1000. Order 999 comes
just under them, 1001 on top of them. Nothing of the game has to be swapped for this.

**A text** is an object of 0x80 bytes on a 16-byte boundary. Our own memory will do, the drawing only reads it. Engine method `+0x2CC` (`0xD65E00`, stack: the text) draws it.
| Text | What |
|---|---|
| `+0x00`, `+0x04` | -1 |
| `+0x10` | colour, 4 floats |
| `+0x30` | colour of a box behind it, drawn when the 4th is over 0. `+0x20` is the same colour made linear |
| `+0x40` | font |
| `+0x44`, `+0x48`, `+0x4C`, `+0x50` | left, top, width, height in real pixels |
| `+0x59` | 0 left, 1 centre, 2 right, 3 justified |
| `+0x5C`, `+0x60`, `+0x62` | the letters (16 bits each), how many, room |
| `+0x68` | size: 1 is the font's own |

**Only a box.** A text of one space with the 4th number at `+0x30` over 0 draws just the box, from left and top to left + width and top + height (`0xD64480`). With no letters at all
nothing is drawn, not even the box.

**Fonts.** The screen manager (`0x1526684`) has every `UIFont` in a list at `+0x28` to `+0x2C`. In a `UIFont`: `+0x79` loaded, `+0x7C` the font, `+0x78` always loaded,
`+0x70` spacing, copied to font `+0x28` before each drawing (`+0x74` for Japanese), `+0x24` the file. They come and go with the screens, so look every time.
In a font: `+0x14` leads to the height of a line (16 bits), `+0x1C` to the sorted list of letters, 20 bytes each, the letter first.
`0xD51680` (stack: first letter, end, font) gives the width in xmm0.

**From the world to the screen.** The camera in use is at `0x1526504`: `+0x10` view and `+0x50` lens, both finished matrices, `+0x90`, `+0xA0`, `+0xB0` side, up, ahead, `+0xC0` spot.
Spot times view times lens, the 4th number is over 0 when it is in front. They are fresh when the list above is called. Picture size: engine `+0x1D4`, `+0x1D8`,
the window `+0x1A40`, `+0x1A44`, black bars when the byte at `+0xBA8` is set.

**A joint of a body.** `0x406D40` (eax out, 16 floats on a 16-byte boundary, edx joint, stack person) gives where it is in the world. 1 hips, 60 neck, 61 head, 62 top of the head.
Only when person `+0x1668` leads to something with bit 3 set at `+0x1EC`. The function is scrambled in the file, its 25 callers are not.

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

### Who is the player and who is the partner
| Address | What | Known by |
|---|---|---|
| `0xA39960` | switch the player to another `Actor`: `eax` actor, `ecx` `PlayableCharacterManager`, stack: spot, clear notebook. 7 callers | READ |
| `0xA39A70` | put a person in the partner slot, stack: manager, person, one yes/no. Lets go of the old one first | READ |
| `Actor +0xF0` | `PlayerProfession` for the player, `PartnerProfession` for the partner | TESTED |
| `Actor +0xC` | name, for example `Player` and `ralph_dunn_partner` | TESTED |
| `Actor +0x148`, `+0x14A`, `+0x150` | links to head, new hat and outfit | READ |

### How someone looks
| Address | What | Known by |
|---|---|---|
| `0x544640` | rebuild how a person looks. Stack: `ActorInstance`, hat on (1 or 0). Cleans up (ret 8) | READ |
| `0x71B180` | put an object in a 2-byte link and keep the counts right. `edi` link address, `edx` object or 0 | READ |
| `0x52C020` | what `SetActorAppearanceAction` calls: `ecx` `Actor`, stack: `Appearance`, keep the hat as it is. Sets `+0x152`, then rebuilds | READ |
| `Actor +0x148` | head. Read again at every rebuild | READ |
| `Actor +0x14A`, `+0x150` | own hat and own clothes | TESTED |
| `Actor +0x14C`, `+0x14E` | hat and clothes that win over everything else. Empty for both people when looked at | READ |
| `Actor +0x152` | `Appearance` (clothes at `+0x24`, hat at `+0x26`). It has no head | READ |
| `ActorInstance +0x600`, `+0x602` | clothes and hat worn right now | TESTED |
| `ActorInstance +0x164`, lowest bit | the hat is on | READ |

The player's clothes come from their profession, not from their own slot. So a swap has to use the slots that win.
The save code of `Actor` (`0x529C80`) does not write these links (READ), so a swap should not end up in a save (THEORY).

### Walking
Each person has a movement part at `ActorInstance +0xE40`. Its first value points back to the person (TESTED for player and
partner). It keeps walking on its own after the behaviour that started it has ended (TESTED).

| Function | What | How it is called (READ) |
|---|---|---|
| `0x5FDC40` | go to a point | `esi` = movement part, 9 stack values: point, 0, 0, 0, stop distance, priority, use navigation mesh, 0, 0.3. Cleans up (ret 0x24). The priority was called "path profile" here before 2026-12-30, that was wrong |
| `0x5FC0C0` | set the speed | `ecx` = speed, `al` = 0, stack: movement part, ratio. Cleans up (ret 8). The speed is multiplied by the ratio (READ). Of 132 calls in the game 108 pass 1.0, others 0.5 to 1.2 |
| `0x5FB9E0` | stop walking | `ecx` = movement part, `al` = 1 |

Is he on his way? Movement part `+0x10` is 1 from "go to a point" on, and "stop walking" sets it to 0. The path at `+0x1A0` is dropped by the stop too (READ).
The list of moves does not tell: 7 (Walk) and 8 (Stand) are both on while somebody walks (TESTED, in all the older logs that show it).

Walking on the spot (2026-12-30): when `PartnerBehavior` ends (`0x6B5C00`) it does not call the stop (READ), so his last walk goes on. We hold him first, the game ends its
behaviour a moment later, and our only stop came before that (READ). From then on he was set back on the friend's spot every frame and never got where he was sent.
That this is what was seen in run 6 is a THEORY, the host's log is missing. `Follow::Stop` looks at the two values above now and stops him again, about 3 times a second at the most.

Calling these from the plugin makes the partner walk with normal leg movement (TESTED, seen by the user 2026-12-29).

Jitter and stiff legs (run 7, both videos looked at frame by frame, SEEN). Three causes, all ours:
- He was let go within 0.12 m of the right spot and caught again at 0.5 m (0.9 m running). So he stood dead still for 8 to 13 frames and then shot ahead, again and again (SEEN and READ).
- Every "go to a point" with a new point ends move 10, Reposition, through `0x5FB0D0` and starts it anew. That is the turn on the spot before setting off (READ). We sent 5 a second,
  so he could never finish it. That this is why his legs were stiff is a THEORY.
- While he stood, the game turned him its own way about once a second and we turned him back within 0.2 s (SEEN). See "Turning" for where the game keeps that direction.

`Follow::Force` puts him on the friend's path every frame now and never lets go. `Follow::Walk` gives one order with a point up to 8 m ahead, a new one only when the way changes or he is
nearly there, and between them only the speed (`0x5FC0C0`). Outside the game: 36 of 5268 frames standing or rushing, before it 2006. In run 8 the freezing, the rushing and
the twitch were gone in the spots looked at (SEEN, frame by frame), but he still slid: his own legs did 44 to 53% of the way (log), we pushed the rest.

### Walking by a stick, without a planned path
Why he slid (READ): on a planned path the game checks every frame if he is still on it (`0x60DB10`, through `0xC46510`). If not, it puts him back with `0x542190` on the last spot that was.
We put him on the friend's spot every frame, so the two pull at him all the time. That this is the whole cause is a THEORY until run 9.

The game has several ways of moving in one person, each an object inside the person. `+0xB80` points to the one in use:

| At | Name (class name in the exe) | Method table | Used by |
|---|---|---|---|
| `+0xAE0` | PathMovementSystem | `0x110A164` | computer people on their way somewhere |
| `+0xB78` | UnconstrainedMovementSystem | `0x110A190` | your own character, and computer people who stand |
| `+0xB7C` | SplineMovementSystem | `0x110A1BC` | goes through the second one |

The second one needs no path, only two values (READ in `0x4FBAE0`, `0x4FBE80`, `0x4FC1D0`):
- `+0xB90` the pace that is wanted (-2 to 3, as below), `+0xB94` the pace he is at. When they differ the game picks the right start or stop animation itself, also by how far he has to turn.
- `+0xBB0` the direction that is wanted, x, 0, z. He turns towards it at the game's own rate, and over 90 degrees with a turning step.
- `+0xBC2`: bit 2 keeps the direction as it is, bit 8 is the "look there" of somebody who stands.
- Actor (`+0xC8`) `+0xF4`: how much faster or slower his steps go.

While a computer person stands, the Stand move (`0x618210`) writes -2 into `+0xB90` every frame, before the steps. `Lead` in puppet.cpp gives him our copy of the method table, where
"one frame of steps" (third entry, `0x4FBAE0`) first writes the friend's pace and direction and then calls the game's own. `Unhook` gives the old table back. Nothing in the game's code is changed.
Your own character uses the same function and the same fields (READ), so the friend's two values are simply read from their player and sent. NOT in the game yet.

When it does not work the log says why, and he gets orders to walk as before: "their stick does not move him", "he does not walk by their stick".

The 20 moves in the list at movement part `+0x78`, by class name (TESTED, read live 2026-12-30): 0 SitDown, 1 StandUp, 2 EnterCar, 3 ExitCar,
4 EnterHiding, 5 ExitHiding, 6 ExitCover, 7 Walk, 8 Stand, 9 FleeFromCar, 10 Reposition, 11 Strafe, 12 GetUp, 13 PedestrianWander, 14 Climbable,
15 EnterTrolleyCar, 16 ExitTrolleyCar, 17 Spline, 18 ShuffleCar, 19 GetOutOfTheWay. `tools/record_climb.py` records them with the state.

Speeds, from the game's own text: -2 stand, 0 walk, 1 jog, 2 run, 3 sprint. With `al` = 0 the speed function turns sprint into run (READ),
so sprint has not been tried yet.

The path (READ 2026-12-30, not watched in the running game yet): the movement part has a pointer to it at `+0x1A0`, 0 when there is none.
Its state is at path `+0xEC`: 0 the game is still working on it, a slice each frame, 2 ready, below 0 no way was found.
Every "go to a point" with a new point drops the old path. If the old path had failed, the function first stops the person completely.
So sending someone to a spot that cannot be reached, 5 times a second, can keep them standing still (THEORY for part of the stuck moments).

### Fences and climbing (2026-12-30)
Recorded in the running game with `tools/record_climb.py`, one person playing, the partner following by himself:
- A jump over a low fence keeps the state "on foot" the whole time. Only the height shows it: 1.75 to 2.1 m up, 1.1 to 1.9 s long, and
  up to a second nearly still on top. TESTED on 13 jumps by the player and 7 by the partner.
- A drainpipe or ladder is the state `Actor_Climbing`. The partner climbs after the player by himself: 5 m in 4.7 s. TESTED.
- So the game's partner can do both. He needs no special order for it, only a spot on the other side or up there (READ and TESTED for the game's own following,
  THEORY for our orders until it is seen in the game).
- The path setting used is the number at movement part `+0x1A8` and `+0x1AC`. `PartnerBehavior` sets it when it begins (`0x6B5B70`, from its settings `+0x218`) and puts 1 there
  when it ends (`0x6B5C00`). Read live it was 1 both ways, so taking the partner over does not change it. (READ, and TESTED once)
- There are 32 `PathFinderProfile` objects (table `0x1235F94`). `+0x114` is a list of crossings to leave out: 24 climbing, 26 door, 30 window, 31 and 32 jumps.
  `Partner`, `Chase` and `Default` leave out nothing. `Patroller`, `injured` and most `Pedestrian` ones leave out jumps and climbing. (TESTED, read live.) Which one number 1 is, is not known.

- `0x5FDC40` with a new spot: ends several moves, among them 14 (climbing), and plans the way again. With exactly the same spot, while still on the way, it does nothing (READ).
- With our orders, a new spot 5 times a second, in the third run on two PCs (2026-12-30): on the host's PC the partner jumped 3 times for 29 jumps of the other player, on the
  guest's PC 10 times for 16 (TESTED, both logs, same version). So he can do it with new spots too, and why he did so much less on one PC is not known. That new spots break the
  run-up is a THEORY, and those 10 jumps speak against it as the only cause.

### Setting a spot, starting a jump, getting on a ladder (READ 2026-12-30, not seen in the game yet, used by `plugin/puppet.cpp`)
Person means `ActorInstance`. OnFoot is `person +0x1A60`, Climbing is `person +0x16D0`. `person +0x18C` points to the one in use.

| Function | What | How it is called |
|---|---|---|
| `0x542240` | put a person on a spot, the light way: bodies, grid and position | `eax` = 4 numbers on a 16 byte boundary, stack: person (ret 4). The game uses it for people who are not you |
| `0x542190` | the same again, for people on foot and on ladders. It leaves out the call to `0x406520` with the physics body, which is scrambled (THEORY: that one sets the speed) | `eax` = 4 numbers on a 16 byte boundary, stack: person, 1, 0 (ret 0xC). Used every frame since run 7 |
| `0x542080` | the same with a rotation | `ecx` = person, stack: matrix (ret 4) |
| `0xC32180` | is there something to jump over from here | `eax` = kinds, `0x28` walking or `0x3C` faster, `ecx` = direction, stack: spot, `person +0xC20`. The caller cleans up. Gives a jump or 0 |
| `0x5CC0A0` | try to jump | `ecx` = OnFoot, 5 yes or no values (ret 0x14), `al` = did it |
| `0xA1A710` | nearest end of a ladder or pipe, for somebody who walks up to it. Our plugin does not call it any more, see below | stack: value at `0x15265D8`, spot, 0 or 1 or 2 (which ends to leave out), a ladder to leave out (ret 0x10) |
| `0x685830` | get ready for it | stack: value at `person +0xC8` plus `0x30`, person (ret 8) |
| `0x5A7D40` | get on it | `eax` = the end, stack: Climbing, metres up, going up, sliding, entering (ret 0x14). With entering 0 he is on it at once |
| `0x540960` | change what a person does | `esi` = person, stack: type, 0 (ret 8). On foot is type 7 |

- Someone who is not you jumps only with: OnFoot `+0x1E` bit `0x10`, a jump waiting at `person +0x6FC`, a path at `person +0xFE0` whose state is 2, and nobody on the landing spot.
  The function that looks at the path state, `0x405D40`, is scrambled in the file. Our plugin logged its first 24 bytes in the running game (TESTED 2026-12-30), and `0x5FDC60` has the same check
  readable: path `+0x13C` with the bit of value 1 is no way (-1), with the bit of value 2 it is not a failure, and without both the answer is the number at `+0xEC` (READ).
- A jump: a point every `0x30` bytes from `+0`, how many at `+0x120`, usable at `+0x121`, sections at `+0x12C` and `+0x130`. The points are so many metres from the spot the jump was asked for, not places in the world: the game adds the person's spot to the last one
  to look if somebody stands where it lands (READ at `0x5CC80B`). Until `c9c187e` we sent the last point as a place, so every jump message of runs 5, 7 and 8 was refused (SEEN, 20 to 27 per jump). Our code adds the spot now, NOT in the game yet. What `+0x140` is for is not known. While it lasts, OnFoot `+0x1C` is 1.
- Climbing: `+0x28` the end he got on, `+0x34` metres up, `+0x20` what he does, `+0x24` what he does next: 2 still, 3 up, 4 down, 5 slide, 6 getting off at the top, 7 at the bottom.
  The bit with value 4 in `+0x8A` makes the game leave `+0x24` alone. An end has its spot at `+0x70` and its ladder at `+0x80`.
- The list of ladders and pipes: the value at `0x15265D8` points to the first and past the last of a row of pointers. Each ladder has one end at `+0x80` and one at `+0x110` (READ at `0xA1A710`).
  The game's search has an extra rule for the kind "ladder" (the number at `0x140EAB8`, made from that word at `0x1094A20`), not for drain pipes: it compares the end's `+0x84` with whether the end is higher than the spot, and leaves the end out when both are the same.
  Asked with the exact spot of the lower end, that end is left out and another ladder comes back. This fits the two ladders that always failed in runs 5 and 8 (THEORY until seen in the game). `NearestEnd` in `plugin/puppet.cpp` goes through the list itself. NOT in the game yet.

### Turning, falling, dying (READ 2026-12-30, not seen in the game yet, used by `plugin/puppet.cpp`)
- The three lines of a person's rotation are at `+0x1A0`, `+0x1B0`, `+0x1C0`. The last one is the way they look. The game's own function to set them, `0x542370`, only copies three lines.
- The way the game WANTS them to look is at movement part `+0x40` (person `+0xE80`), 0 when it wants nothing (READ). `0x6000F0` sets it: `esi` = movement part, stack: direction (ret 4), used in 80 places.
  The stand move (`0x618210`) turns them there with steps, `0x600950` ends it when they look that way, and `0x5FFE80` with 1 clears it. Setting the rotation by hand does not change what the game wants, so it turns them back.
  Something to look at, at movement part `+0x1A4`, seems to win over it when person `+0xBC2` bit 3 is set (THEORY, the log says both now). `Follow::Face` asks the game and turns him by hand only if that does not help within 1.5 s. NOT in the game yet.
- What a person does, more of the numbers for `0x540960`: 2 dead (`+0x1830`), 11 falling (`+0x1860`), 17 a small scene (`+0x1B18`). From 17 the game goes to 0 first and then to 7, see `0x53D000`.
- `0x540310` lets somebody fall. Stack: person, 0. The caller cleans up. It uses `root.global.falls.shot_default` and sets bit `0x10` at person `+0x1D72`. The next update of that person (`0x540F80`) then starts the fall.
- `0x5BCBC0` (`eax` = the falling part) is what the game calls when something hits somebody who is falling already. It looks if their health is 0 and passes that on. THEORY: with health 0 they stay down. We give it 0 for that one call, and put the health back.
- Falling and getting up takes 4.1 to 5.6 seconds for the partner and for the player (TESTED, run 5, 9 falls). What decides it is in code that is scrambled in the file.

### Someone who cannot be harmed (READ 2026-12-30, not seen in the game yet)
- `Actor +0x1D9` is `GodMode`, the game's own text: "If true, this actor cannot be harmed." The Actor is the pointer at `ActorInstance +0xC8`. `0x52B860` and `0x52B8D0` look at it (`esi` = Actor),
  and `0x569390`, which takes health away, does nothing when they say yes. `0x7A9CD0` sets it for the player. No save code that writes it was found.
- When the partner dies the case fails and the game loads. On two PCs it can happen on one alone (TESTED, run 4, both logs).
- After such a load the worn clothes are each one's own again, the link to the head stays as our swap left it (TESTED once, run 4, guest's log).

### Street events
- A street event is an `UnassignedCase`. `+0x40` points to its name, `+0xC8` is its own number: "Boxing Clever" is 12, "Gangfight" 30, "Hotel Bandits" 52. TESTED, read live.
- `CaseManager +0x5E` was the link to the event while it ran and `0xFFFF` after it. `+0x60` got that link at the end. `+0x5C` is the `AssignedCase`. TESTED once.
- `CaseManager +0x8` is the start of a list of pointers to all 70 cases.
- When "The Streets of L.A." loads, a list makes 12 events available by name: UB001, UB004, UB005, UB007, UH005, UH014, UH015, UH023, UR007, UR012, UR016 and UR017 (TESTED once, event log).
- `MakeUnassignedCaseAvailableAction` (its fields are set up at `0x8E3C70`) takes a case. Idea (THEORY): the host sends the number, the guest's game makes the same event available.

Best first idea (THEORY): take over the partner. The game already spawns, animates, seats and moves them.

## Not known yet
- Where the current animation sits in memory
- Whether writing to the position moves the body, or the game puts it straight back
- How to call the actions above safely, and from which thread
- Whether two bodies far apart work, since the city loads around one player
- What the 373 fields without an owner belong to

## Next tests
They are in the plans: [two PCs](PLAN-second-pc.md) for the bodies, [one shared world](PLAN-true-multiplayer.md) for the case.

## Field type codes
Guesses from the names: 3 decimal number, 4 yes/no, 5 vector, 7 position and rotation, 30 pointer, 40 link to another object.
