# Plan: the same time of day, and cars you both see

Written 2026-12-30, right after the first 10 minutes on two PCs. Labels are the same as in [MAP.md](MAP.md): READ, TESTED, THEORY.
Time of day is built. Step C1 of the cars is built. None of it has run in the game yet.

## Time of day
The host's clock counts. The guest's game follows it.

| What was found | Where | Known by |
|---|---|---|
| The time is one number: seconds, days included | `CaseManager` (`0x1526570`) `+0x288` | READ |
| The game's own function to set it. It also updates the sky and the lights | `0x94FC60`, `eax` = `CaseManager`, `ecx` = where the new number is | READ |
| The clock moves on by itself each frame. A case or a scene can give it another pace, or hold it at one time | `0x950E4F`, pace from `0xA16E90` | READ |
| A save holds the time | `0x951626` | READ |

**As built** in `build/together`, source `plugin/clock.cpp` and `Together::Time`. Tests: `plugin/test_clock.cpp`.
- The host sends its time of day every 2 seconds, 12 bytes.
- The guest's game is set when it is 2 minutes of game time or more off, the shortest way round midnight. Less than that is left alone.
- Each player keeps their own date. The host's game is never touched.
- Nothing is set during a load, a scene or a fight, or in the 3 seconds after it.

**Test with two:** the guest's log says "Your friend's time of day". Then both look at the sky and the shadows. Pass: the same light on both PCs for 10 minutes.
**Not known yet:** what it does to a case that waits for a certain time. Only free roam is meant for now. The guest's next save has the host's time of day in it.

**Weather comes after it.** `WeatherManager` (`0x1526720`) holds the weather now at `+0x94`, and `0xE10EC0` changes it, with a time to blend (READ).
Both PCs need the same weather by name, because the numbers of objects can differ.

## Cars
Today the partner stands still when the other player gets in a car. There are two different cases:

| Case | What each PC has to do |
|---|---|
| **Together in one car**, one drives | The driver's PC decides where the car is. The other PC moves the same car, with both people in their seats |
| **Each in their own car** | Each PC shows the other one's car, with the partner in it |

Together in one car comes first. That is how the game's story works, and the partner already gets in with the player by themselves.

### What is there already
| Need | What was found | Known by |
|---|---|---|
| Where the car is | `VehicleInstance +0xFE0`, position at `+0x1010` | TESTED |
| Which car a person is in | person `+0x1CD4`, the game's own way is `0x5455F0`, `eax` = person | TESTED, READ |
| Put a car somewhere, on the ground | `0xB44470` | TESTED, for a standing car |
| Make a car of the story appear or vanish | `0x95C7C0` | TESTED |
| Put a person in a seat at once | `0x53D110`, used by `TeleportActorIntoVehicleAction`, with the car and the number of the seat | READ |
| Get in and out with the game's own animation | `PlayerEnterVehicleAction`, `ExitVehicleAction` | READ |

### How the other PC moves the car
It gives the car's body a speed and a spin in every frame, so that it follows the road the driver sent. The game's own physics does the rest: springs, wheels,
bumps and other cars. Only when it is more than 8 metres off, it is put on the road at once. The addresses are in [MAP.md](MAP.md), "How a car moves".

### Steps
Each one has to pass before the next.

| # | Step | PCs | Pass | If it fails |
|---|---|---|---|---|
| C1 | **Replay a drive.** You drive, the plugin writes down the road, 20 spots a second. Then the empty car drives it again by itself. Built 2026-12-30 | 1 | It looks like driving, stays within 1 metre, no crash | Let the game's own driver steer |
| C2 | **Someone in the seat.** The same replay with the partner at the wheel | 1 | They sit in it, and get out alive | Use the game's own way of getting in |
| C3 | **You as passenger.** You sit next to the driver while the plugin drives | 1 | The camera is fine and you can get out | Keep each player in their own car |
| C4 | **On two PCs.** The host drives, the guest rides along | 2 | 5 minutes together, the car within 2 metres, no crash | Lower speed, more messages |
| C5 | **Each in their own car**, and swapping who drives | 2 | Both see each other drive | - |

### How to run C1
1. In free roam, get in a car and stand still. Press **F6**.
2. Drive a loop around the block, 20 to 30 seconds, and stop near where you began. A minute is the most.
3. Get out and step onto the sidewalk. Press **F6**. The car goes back to the start of the road and drives it again by itself.
4. F6 stops it, and F6 again starts over. The result is in `secondbadge.log`.

First the plugin compares the numbers in the car's body with the real movement. If they do not fit, it moves nothing.

### Not known yet
- If the front wheels turn and the engine sounds right when nobody uses the pedals.
- What happens when the car is far away from you, and loses its body.
- If both PCs have the same car at the same spot. The player's own car could be sent by the name of its type (THEORY).
- What the other PC's traffic does. It is different on each PC, so the friend's car may drive through cars that only you see.
- Damage, lights and the siren. They can wait.

## Who does it
Abtrifunyun wants to do cars and time (2026-12-30). ActuallyToxic wrote that they would like cars too, after the walking. To be settled between the two before C1 starts.
