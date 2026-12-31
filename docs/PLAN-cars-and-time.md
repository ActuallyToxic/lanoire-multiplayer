# Plan: the same time of day, and cars you both see

Written 2026-12-30, right after the first 10 minutes on two PCs. Labels are the same as in [MAP.md](MAP.md): READ, TESTED, THEORY.
Time of day works in the game, and so do your friend's car, riding along and the same street (TESTED with two PCs, 2026-12-30). In run 8 the guest took a car off the host's street for the first time.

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
There are two different cases:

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
C2 to C5 are built together since 2026-12-30, so that two players can try them in one session. If something breaks, go back to the single steps.

| # | Step | PCs | Pass | If it fails |
|---|---|---|---|---|
| C1 | **Replay a drive.** You drive, the plugin writes down the road, 20 spots a second. Then the empty car drives it again by itself. Built 2026-12-30 | 1 | It looks like driving, stays within 1 metre, no crash | Let the game's own driver steer |
| C2 | **Someone in the seat.** The same replay with the partner at the wheel | 1 | They sit in it, and get out alive | Use the game's own way of getting in |
| C3 | **You as passenger.** You sit next to the driver while the plugin drives | 1 | The camera is fine and you can get out | Keep each player in their own car |
| C4 | **On two PCs.** The host drives, the guest rides along | 2 | 5 minutes together, the car within 2 metres, no crash | Lower speed, more messages |
| C5 | **Each in their own car**, and swapping who drives | 2 | Both see each other drive | - |

### Cars on two PCs, as built
Source: `plugin/ride.cpp`, tests with two made-up PCs in `plugin/test_ride.cpp`. The message is 64 bytes, 20 times a second, only while someone sits in a car: which seat, where the car
is and how it is turned, and the name of its type.

| What your friend does | What your PC does |
|---|---|
| Gets in a car and drives | Takes an empty car near them, the same kind if there is one, and puts it there. The partner sits at the wheel. The car follows 0.15 s behind |
| Presses F6 next to your car | On their PC they sit down beside you. On yours the partner does |
| Gets out | The partner opens the door and gets out at the same time, then walks after them again |
| Is held up on your PC by a car that they do not have | A street car is taken off the street. Anything else: their car is put past it |
| Is silent | The car stops. After a minute the partner gets out |
| Is over 400 m away | No car. The partner is moved along with them, and has a car again when you are within 350 m |

- Each PC only moves its own copy. Whoever sits at the wheel decides where the car is.
- You stand where the car has to go: it waits until you step aside.
- An older version can still connect, but shows no cars. The log says so.

**First try with two, 2026-12-30:** the messages came, but no car was used. The plugin skipped every car that stood still, because it took "stands on its wheels" for "lies on its roof".
Fixed the same day. Also new:
- If there is no empty car within 200 m of your friend, the game is asked for one of the story's own cars, and it is given back at the end. That is the call from the save test (TESTED there). If the game saves while
  such a car is out, the save has the car at that spot (THEORY).
- The log counts the cars near your friend and says why each one could not be used.

**Second try with two, 2026-12-30 (run 4):** driving works when nothing is in the way: 39 s, 0.10 m off on average, 0.69 m at most (TESTED). The table of what went wrong is in
[PLAN-second-pc.md](PLAN-second-pc.md). Changed after it, NOT TESTED in the game:
- **Story cars.** The game puts its own driver (`+0x1340`) in every story car when it appears (`0x95C328`). A story car that stands still is used now. Sitting down at the wheel takes that
  driver out (`0x5E0239`, READ). If one comes back on the way, the plugin takes it out with `0xAF3D30`.
- **Parked cars.** A car that a player drove and left stands in the same place on both PCs. The one who drove it says every 2 seconds where it stands: the same message, seat 4. The other PC
  moves its copy there: it rolls the last few metres, and is only put there at once when it is over 8 m off and you are not next to it. After a restart it takes another car of the same kind.
- An older version does not understand seat 4 and leaves it out.
- **Distance.** Cars are shown up to 400 m away, parked cars match up to 300 m. A car the game gave us can vanish when you are far from it (TESTED: at 268 m in run 4). It is given back then, and a new one
  is asked for. A car next to you is never taken away for it, unless it is the same kind.

**Third version, 2026-12-30. Getting out by the door is TESTED. If the traffic part does what it should was not looked at:**
- **Getting out.** In run 4 the partner was on foot from one frame to the next ("he poofed out of the car"). Now the game's own getting out is used, with the door. It starts when your friend opens the door,
  about half a second later. If he is not getting out after 4 seconds, he is put next to the car as before. If the car is not standing still, he waits for it. More than 100 m from you nobody sees it, so he is put there at once.
- **Traffic.** When your friend's car is more than 1.5 m behind for almost half a second, the nearest street car within 7 m is taken off the street. It is never a car somebody sits in or uses, a story car, or one whose
  driver the game needs. If there is none and it is still held up after 0.8 seconds, the car is put past what is in the way. The spot where their car is put is cleared the same way.

**Fourth version, 2026-12-30, TESTED in runs 6 and 8:** 0.05 and 0.03 m off on average. A car that your friend sits in and does not move still slides: 1.57 m in 31 s in run 8.
- **The car that rose and sank.** We had the game's two kinds of physics the wrong way round, see "Simple and full physics" in [MAP.md](MAP.md). Your friend's car is kept in the simple one now, with the game's own switch, as long
  as they drive it. It then goes exactly where theirs is, up and down too, and nothing on your street can push it. When they get out it has its weight back.
- **The same car on both PCs.** Every car of the shared street has a number, and the message says which one your friend sits in. See below.

## The same street
**Built 2026-12-30, TESTED in runs 6, 7 and 8.** In run 8 cars 1.30 m off on average and people 0.46 m, 41.5 and 27.1 m at most, and no room for a car 2188 times. Source: `plugin/street.cpp`, tests with two made-up cities in `plugin/test_street.cpp`.

The host's street is the real one. The guest sees a copy of it.

| | |
|---|---|
| **When** | The guest is closer than 120 m to the host. Over 170 m away the guest has their own street again. In between nothing changes |
| **On the guest's PC** | Its own traffic, parked cars, buses and people go. The host's come: the same kind, the same colour, the same driver, the same people |
| **What is sent** | Cars within 250 m and people within 130 m of the guest. A moving car 10 times a second, a person 5 times, what stands still every 2 seconds. About 11 KB a second with 75 cars and 100 people |
| **The guest takes a car from the street** | On the host's PC the driver is out of that very car, and the partner sits in it |
| **The host takes one** | The guest sees them in that very car |
| **Somebody is run over on the host's street** | They lie on the guest's too, and get up again |
| **It ends** | Leave, F9, a lost connection or 5 seconds of silence: the copies go, and the guest's own street comes back |

In the test: cars 0.15 m off on average, people 0.32 m, nothing twice, nothing left over after two and a half minutes of coming and going with every tenth message lost.

**Switch it off:** put an empty file named `twoladders-no-street.txt` in the `plugins` folder. For finding out if a crash comes from this part.

**Not shared yet:** trolleys, small events on the street, street cases, damage, lights and sirens. Somebody the guest runs over is only down on the guest's PC. People who sit on a bench on the host's PC stand on the guest's.

### Rehearsal alone
**Not a step of the plan.** Every test in the game is done by two connected players, from start to end (decided 2026-12-30). This stays in only for looking into one single mistake.
It goes through everything except the internet. Needs a partner, in free roam.
1. Get in a car, press **F6**, drive a loop of 20 to 30 seconds, stop near where you began, get out.
2. Press **F6** on foot. The partner sits down at the wheel of a car where your drive began, and waits 20 seconds.
3. Go to the car and press **F6** within 8 metres. You sit beside them, and 3 seconds later it drives.
4. At the end press **F6** to get out. The log says "RESULT ALONE".

F9 ends it at any time. Without a partner, the old C1 test runs: the empty car drives alone.

### Test with two
Both need the same version and stay connected the whole time. Do it in free roam, on a quiet street, both on foot next to each other.
1. The host gets in a car and waits 5 seconds. **The guest looks: does the partner sit at the wheel of a car?**
2. The host drives slowly around the block. The guest watches from the sidewalk.
3. The host stops next to the guest. The guest presses **F6** and rides along for 5 minutes. **The host looks: does the partner sit next to them?**
4. The host stops. The guest presses **F6** and is out.
5. The other way round: the guest drives, the host watches, then rides along.
6. Each in their own car, one behind the other.
If something looks wrong, **F9** lets the partner go, and F9 again goes on, without leaving the session. Pass: "RESULT CARS: PASS" in both logs, so 5 minutes near each other and 2 metres off at most.

### How to run C1
1. In free roam, get in a car and stand still. Press **F6**.
2. Drive a loop around the block, 20 to 30 seconds, and stop near where you began. A minute is the most.
3. Get out and step onto the sidewalk. Press **F6**. The car goes back to the start of the road and drives it again by itself.
4. F6 stops it, and F6 again starts over. The result is in `twoladders.log`.

First the plugin compares the numbers in the car's body with the real movement. If they do not fit, it moves nothing.

### Not known yet
- If the game gives a story car while its own case does not want one.
- If the front wheels turn and the engine sounds right when nobody uses the pedals.
- What happens when the car is far away from you, and loses its body.
- If a car that only you have is what stopped your friend's car in run 4 (THEORY). The log says it now: "stands in the way of your friend's car" or "something holds your friend's car up".
- If a street car vanishing in front of you looks bad. It only happens next to your friend's car.
- Damage, lights and the siren. They can wait.

## Who does it
Abtrifunyun does cars, the street and time. ActuallyToxic does the body on foot, fences and ladders, and helped with getting into street cars (c9c187e). Before a new step each one reads what the other pushed.
