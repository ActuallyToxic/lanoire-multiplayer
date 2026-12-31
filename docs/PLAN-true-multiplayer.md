# Plan: true multiplayer, one shared world

Written 2026-12-29. The code is on `the-two-ladders`, new work starts on the branch `the-two-ladders-clue-test`. **Tests 1, 2 and 3 passed in the game, and test 5 as far as one PC can show. On two PCs the host's time of day, cars and people on the street are shared (tests with two, see [PLAN-second-pc.md](PLAN-second-pc.md)). Clues, objectives and cases are not sent to a second PC yet.**
Labels are the same as in [MAP.md](MAP.md): READ, TESTED, THEORY. REPORTED means another project's page says so.

## Who does what (2026-12-31)
So we do not build the same thing twice. Change this list when it is no longer right.

| Who | What | Where |
|---|---|---|
| ActuallyToxic | How the second player's body moves on foot, fences and ladders | `the-two-ladders`, [partner plan](PLAN-partner-plugin.md) |
| Abtrifunyun | The shared world: cars, the street, time, the menu, then clues and objectives through the game's own save code | `the-two-ladders-clue-test`, this plan |

Both are in one plugin since 2026-12-30, `build/together`, and use the same connection.
Only one plugin at a time for now. Both take over the same Steam call. Keys: F11 notebook test (was F5 until 2026-12-30), F6 car test. ActuallyToxic's: F2, F3, F4, F5, F7, F8, F9.

## Why a second plan
The [partner plan](PLAN-partner-plugin.md) sends positions only. The two people line up, but each PC still runs its own
traffic, pedestrians, clues and case. Those drift apart and nothing pulls them back together.

**The rule in this plan: one PC, the host, owns the world. The guest shows a copy of it.**
When the two differ, the host is right and the guest gets corrected.

## What we can take from Seamless Co-op
Elden Ring was sold with online co-op (REPORTED, Wikipedia). L.A. Noire was not, and no player-to-player code was found
in it. So we can copy the ideas, not the method.

| Idea | Where | Use it here |
|---|---|---|
| One host, and the host's progress counts | Seamless docs | Yes |
| Same game version and mod version for everyone | Seamless docs | Yes, check it when joining |
| A separate save file for co-op | Seamless settings | Yes, a guest must never write over their own save |
| Story flags are the weak spot, quests can go wrong | Seamless docs | Expect it. Send full state again, not only changes |

Closer to our case is Skyrim Together. Skyrim had no multiplayer either. REPORTED by its wiki:
- Position, animation and inventory are sent for every character. One PC owns each character, the others get updates.
- A party leader decides dialogue and weather.
- Several menus no longer pause the game. Random encounters can still differ between players.
- Crashes and broken quests are still there after years of work.

## What the game already has
| Part | What was found | Known by |
|---|---|---|
| Save code per object | 332 classes come from `SaveObject`, and 231 of them have their own save and load code. Method 4 writes one object, method 5 reads it back. List: `map/save_objects.csv` | READ |
| One shared stream | The pointer to it is at `0x13F1264`. 200 of the save functions and 218 of the load functions use it directly | READ |
| It is plain memory | While saving or loading, the game points it at a `StaticContinuousMemoryStream` (table `0x11AF5CC`), then sets it back to 0. See `0x870770` and `0x870FC0` | READ |
| Story objects are covered | `Clue`, `CaseClue`, `CaseScene`, `CaseVehicle`, `Actor`, `ObjectiveNotebookEntry`, `Trigger`. Not `Door`, which has no save code of its own | READ |
| Names for objects | Paths such as `root.cases.homicide.AH003.Acts...`. The same name on both PCs could be the object's ID | READ, use is THEORY |
| Mission steps | 285 classes come straight from `Action`. Method 2 runs the step (seen in `TeleportActorAction`, `0x906380`) | READ |
| A way to connect | The game's `steam_api.dll` exports `SteamNetworking`. The game does not use it (READ). Our plugin connects two PCs with it | TESTED |

**The main idea (THEORY):** use the game's own save code as the network format. The host saves one object into our memory,
we send the bytes, and the guest loads them into the object with the same name.

## Who owns what
| Thing | Owner | Sent |
|---|---|---|
| Your own body | You | About 20 times a second: position, facing, movement |
| Cars | The driver. Host if empty | About 20 times a second while moving |
| Partner, suspects, case people | Host | About 10 times a second |
| Clues, objectives, notebook, doors | Host | When it changes, and a full copy now and then |
| Interviews and cutscenes | Host starts them for both | Start, choice, end |
| Traffic and pedestrians | Host. Built and TESTED on two PCs, see [PLAN-cars-and-time.md](PLAN-cars-and-time.md) | A moving car 10 times a second, a person 5 times |
| Time and weather | Host. Time is TESTED on two PCs, weather is not built | Every 2 seconds |

The numbers are starting points to try, not measured.

## How a desync gets fixed
1. The host makes a short check number from each story object's saved bytes and sends the list every few seconds.
2. The guest does the same and compares.
3. If one differs, the guest asks for that object and loads the host's bytes.
4. If that fails, the guest loads the host's whole case state.

Every mismatch is logged with the object's name, so we can see what drifts.

## What the guest must stop doing
Starting its own mission steps, spawning its own traffic and pedestrians, and saving. Without this the guest's game keeps
making its own story. How to turn each one off is not known yet.

## Tests, in order
Each step has to pass before the next one. The safety rules in the partner plan apply here too.

| # | Test | Pass | If it fails |
|---|---|---|---|
| 0 | No code. Load the same save on both PCs | Same case, objective and clues on both | Look at what differs first |
| 1 | The watcher plugin from the partner plan | One spot runs every frame on one thread | Try other spots |
| 2 | Save one object (a `CaseVehicle`) into our memory, twice | Same bytes both times, no crash | Check when the game itself calls it |
| 3 | Move that car, load the bytes back, let the game apply them | The car returns within 0.5 metres, no crash | Try during a load screen, then only story objects |
| 4 | Send the bytes to the second PC and load them there | The car moves on the other PC | Compare names and bytes of both |
| 5 | Same with a clue and an objective | The guest's notebook matches the host's | Send the mission step instead of the state |
| 6 | Stop the guest's own mission steps | 10 minutes in one case, no mismatch in the log | Log which step still ran |
| 7 | A body for the second player that is not the partner | Both players and the partner in one scene | Use the partner for now |
| 8 | One short case from start to end | Both reach the same ending | Fix what the log names |

### Test 5, clues and objectives: PASSED on one PC, 2026-12-29 23:44
The whole notebook can be saved and loaded in one call, see "The notebook" in [MAP.md](MAP.md). Source `plugin/notes.cpp`.
Press F11 (F5 when it was run) on foot in a real case. The game quietly adds one clue and one objective that were not found yet, and saves the notebook:
that plays the host. Then the old notebook is loaded, so both are gone, and then the host's bytes, so both are there again.
The normal pop-up shows it. The same key again puts the old notebook back.
- **Pass:** both show up in the notebook from bytes only, and are gone after the second press. No crash.
- **Result:** one run, case `AT002`. The whole notebook, 17 clues and 8 objectives, is 927 bytes. The clue `01_dewey_bros_wrench` and the
  objective `02_discover_deweys` came from the host's 987 bytes, and were gone after the second press. No crash while it ran.
  The player says the clue showed up on screen.
- **Not shown:** a second PC, a longer look at the notebook's pages (the second press came 2 seconds after the first), and whether the case
  itself reacts to a clue that was given this way, for example with a new question or a new step.

### Test 5b, the restart test: first half PASSED 2026-12-30 00:21, second half not run
After a restart the game puts its objects at other addresses. So it stands in for a second PC, as far as one PC can.
1. In a real case, on foot: F11, look, F11. The host's notebook is now in `plugins/twoladders-notebook.bin`.
2. Quit the game, start it, open the same case. F11: the clue and the objective come from the file. F11 puts the old notebook back.
- The file has the notebook's bytes, plus a check sum, the case's name, and the name, address and link number of every entry.
- Before anything is loaded, the plugin checks that the case is the same and that every entry in the file exists in it.
- The log says how many entries really are at another address. If none are, the result says little about a second PC.
- **Pass:** every entry is as the host had it, from the file only, and the old notebook comes back after. No crash.
- **Result, first half:** case `AT001`, 14 clues and 9 objectives, 1027 bytes. The clue `Glasses` and the objective `obj02_interview_mrsblack`
  came from the bytes, stayed for 12 seconds and were gone after the second press. The player saw it. No crash.
  With `AT002` that makes two cases in which the notebook could be loaded in the middle of play.
- **Second half, after a restart: not run.** The user chose to go on without it. So that the bytes work at other addresses is still THEORY.
  Test 4 on a second PC will show it too. If test 4 fails, run this half first, it needs one PC.
- The same file and plugin can be used for test 4: copy the file to the second PC's `plugins` folder and press F11 in the same case.

### What tests 2 and 3 found (2026-12-29)
- **Test 1 passed.** See the partner plan.
- **A save does not hold the live state of a car** (READ, and seen live). It holds the starting spot and if the car is there. So the save
  code can make a car appear, move to a spot or disappear on the other PC, but a moving car needs our own position messages.
  Other objects have to be checked one by one: clues and objectives have no position, so they may be fine.
- **The load only changes the numbers.** The game normally builds the world after it. In the middle of play we have to call the
  fetch, move or remove function ourselves.
- Built: `build/world/twoladders.asi`, source `plugin/car.cpp`. Press F6 on foot in a wide open place. It takes `Kelsos_Chevrolet`, or
  another car the story is not using, and does all of this in about 30 seconds: appear 8 metres ahead, save twice, move 6 metres,
  load back, disappear, appear again on the saved spot, disappear. At the end the car's bytes are as they were.
- **Tests 2 and 3 PASSED in the game, 2026-12-29 23:31**, one run, Traffic free roam: all 65-byte saves were the same twice, the car came
  back within 0.001 metres 1 and 3 seconds after loading, went away, and came back from nothing on the same spot. No crash.
  Not shown by this: a second PC, a moving or damaged car, or any other kind of object.

**Test 3 decides it.** The game normally loads objects behind a load screen. If loading one in the middle of play works, this
plan is realistic. If not, we send mission steps instead, which is more work.

Test 0 copies a save file. Back up the saves on both PCs first, and switch cloud saves off for it.

## Hard parts
- **Two places at once.** The city loads around one player. Version 1: both stay in the same area.
- **Interviews.** They take over the screen. Version 1: the host asks, the guest watches.
- **Pausing.** Notebook and menus may stop the game. Then the other player's world must wait or go on without them.
- **Links between objects.** They are saved as names, not addresses (READ), so they should fit another PC. Test 4 shows it.
- **Plain bugs.** Skyrim Together still has broken quests after years. Expect the same.

## Another way, if this fails
Run one game only. The host's PC runs both bodies and sends the guest a picture. It cannot desync, because there is only one
world. The problem is that both would share one camera, unless the game can draw two views. Only class names were searched
for that, and nothing was found.

## Shared with the partner plan
The watcher plugin, and placing a body with `0x541340`. That work is useful for both, so it should stay on `the-two-ladders`.

## Sources
- Seamless Co-op: https://ersc-docs.github.io/faq/
- Skyrim Together: https://wiki.tiltedphoques.com/tilted-online/ (technical overview and features)
- Elden Ring's own online play: https://en.wikipedia.org/wiki/Elden_Ring

Skyrim Together's code is GPLv3. We take ideas only and copy no code.
