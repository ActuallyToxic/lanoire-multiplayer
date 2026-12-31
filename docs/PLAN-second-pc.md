# Plan: two PCs, the host is the main officer and the guest is the partner

Written 2026-12-29. **Tests A, B, D and R are built and have run, none of them has fully passed yet. The clue part is not built.** Two PCs have done eight runs by 2026-12-30, each has its own part below. Labels are the same as in [MAP.md](MAP.md): READ, TESTED, THEORY.
DOCS means Valve's own page says so (sources at the end).

**What the user wants (2026-12-29):**
1. The host is the main officer. The joining player is the partner. This is so on BOTH screens.
2. The partner must be able to find clues and investigate, not only walk along.
3. The second PC is Abtrifunyun's.

**The first question to answer:** can you see your friend walk around in your game, live, while they see you?

This is the body part. [PLAN-true-multiplayer.md](PLAN-true-multiplayer.md) (Abtrifunyun) is the shared world. Both use one
connection, so the message format below leaves room for it.

## How it works
Each PC runs its own game. Each one sends where its player is. The other one makes its **partner** walk there.
Then the guest's game swaps how the two people LOOK, so the roles are right on both screens:

| | You control | You look like | The other person looks like |
|---|---|---|---|
| Host's screen | the game's player | the main officer | the partner |
| Guest's screen | the game's player | **the partner** (swapped look) | **the main officer** (swapped look) |

    your player  -> message -> friend's PC -> friend's partner walks like you
    your partner <- message <- friend's PC <- friend's player

What this means:
- Inside the guest's game they stay in the player's place. So their controls, camera and clue inspection should work as normal (THEORY).
- The host's side needs no swap. It is right already.
- No third body is needed for the second player. That was test 7 of the true multiplayer plan.
- The guest replaces the computer's partner. What the case makes the partner do by itself (hints, driving, talk) must stop or
  be passed on. Not solved yet, so start in free roam.
- The case is not shared yet. Each PC has its own. Traffic and people are shared near the host (built 2026-12-30, NOT TESTED in the game).
- Both can go anywhere in the city. Up to 300 metres away your friend is seen walking. Further out the partner is only moved along with them, about once a second (built 2026-12-30, NOT TESTED in the game).

### Two ways to make the guest the partner
| Way | What was found | Verdict |
|---|---|---|
| **Swap the looks** | `SetActorAppearanceAction` (table `0x11B69E8`) and `Appearance`, `Outfit`, `ActorHead` and hat fields on `Actor` (READ) | **Try first.** The guest stays the player, so the game keeps working for them |
| Really switch who you play | `SwitchPlayerCharacterAction` (table `0x11B45A0`) calls `0xA39960` with a new person, a spot and "clear notebook". The debug menu has "Cycle to the next Playable Character" (READ) | Second choice. The player has a `PlayerProfession`, the partner a `PartnerProfession` (seen live), so a partner in the player's place may break things (THEORY) |

Voices and the notebook's owner stay the main officer's on the guest's screen, until someone finds how to change them.

## The partner investigates
Both can find and pick up clues. The host's game holds the truth.
1. The guest walks to a clue and inspects it in their own game, as the player there.
2. The guest's plugin sends "clue X was inspected" to the host.
3. The host marks the same clue as inspected in the host's game. Notebook and objectives then follow there.
4. The host sends the new state back, so both notebooks are the same.
5. The same goes the other way when the host finds something.

| What the game has | Known by |
|---|---|
| `SetCaseClueInspectedAction`: the game's own "mark this clue as inspected" step | READ |
| `ClueInspectedCondition`: checks if a clue was inspected | READ |
| `Clue`, `CaseClue` and `ClueNotebookEntry` have their own save and load code | READ |
| Names such as `root.cases...` could tell both PCs which clue is meant | THEORY |

Rules to settle: if both reach for one clue, the host's game decides who gets it. The other one waits.
Interviews: the host asks the questions. Whether the guest can suggest an answer is for later.
This needs both PCs in the same case with the same clues, so it comes after the walking works.

## How the PCs connect
| Way | Good | Bad |
|---|---|---|
| **Steam, through the game's own `steam_api.dll`** | Works over the internet and at home. Finds a way through routers, else uses Valve's servers (DOCS). No address to type, no port to open | Valve calls this older part outdated and may drop it from new kits (DOCS). Needs both on Steam with the game running (DOCS) |
| Plain UDP | Simple, no Steam needed | Over the internet someone must open a router port, and both see each other's address |

**Choice: Steam.** The game's `steam_api.dll` has `SteamNetworking`, version `SteamNetworking005`, and the game does not use
it (READ), so we are not in its way. It works for this game: test B connected two PCs (TESTED).
The connection is in one small file, so plain UDP can replace it if that is ever needed.

- Steam lets the other side in when it asks, or when we have sent them something ourselves (DOCS). So both PCs simply start sending.
- Use the send type that never waits for a lost message (`UnreliableNoDelay`). A late position is worthless.
  It throws messages away until the connection is up (DOCS), which is fine here.
- One message may be 1200 bytes at most for the fast types (DOCS, for the no-delay type it is implied). Ours is 36.

BUILT 2026-12-30: `plugin/link.cpp` (the connection), `plugin/hello.cpp` (test B). The order of Steam's functions was checked in public
headers of `SteamNetworking005`. The plugin does nothing if the game's Steam file has another version.

### Test B, first run 2026-12-30 00:38, Abtrifunyun's side: it connects, the 2% mark is NOT PASSED
- Both games found each other in 6 seconds, directly, not through Valve's servers. Best time there and back: 15 ms. TESTED.
- 384 seconds, 3763 messages came, 33.28% lost. Three times this game did not run our code: 30.5, 97.9 and 227.5 seconds.
  The longest silence is exactly the longest of these, so the holes were on this side and not in the connection.
- Before the long one, after 152 seconds with 97.9 seconds of standing still in it: 0.61% lost.
- The average time there and back (24.5 s) says nothing: messages that waited while the game stood still count as slow.
- The game stops when you alt-tab (READ, see "Leaving the window" below). So without that fix a player who alt-tabs stops sending,
  which rule 6 has to cover.
- ActuallyToxic's log of the same run is compared under "How to run test B".

Second run, 00:51, Abtrifunyun's side, meant to be short: 177 seconds, 2391 messages came, **0.33% lost**, direct again. The game stood still once,
27.2 seconds, in the first 38 seconds. After that it kept running and nothing was slow: about 40 ms there and back, worked out from the
averages in the log. The plugin says NOT FINISHED, because it wants 5 minutes. So the loss is under the mark, the length is not met.

### Leaving the window (alt-tab): fix works on one PC, 2026-12-30
**TESTED** on one PC, without a friend, 13:49: F3, then out of the window for 19 seconds and for 9 seconds. In 164 seconds the game never stood still for a second or more.
The person was running when the player left, and stopped by itself (the player said so).
While connected, 15:20 to 15:33: both players left the window several times, for up to 40 seconds, and the games went on (TESTED).

**Second version, 2026-12-30, NOT TESTED in the game** (`plugin/front.cpp`). It runs all the time, not only while connected. In `test_front` the game's own window code runs with it, and there it works.
- The window is not painted black any more. The last picture stays.
- Alone, the game waits while you are out of it, as before. But Steam is answered 30 times a second or so, so an invite you accept in Steam works at once, and the game wakes up by itself.
- With a friend it never stops.
- The game can not catch or move the mouse while another window is in front.
- If Windows did not tell the game which window is in front, it is told after half a second.
- `Fullscreen:YES` in `settings.ini`: the game opens in a window without a border over the whole screen instead. The file is not changed.
- No script and no other tool is needed for it. `LA_Noire_Borderless.cmd` should be closed: it tells the game that it is in front when it is not.

How it was before:

When the game's window is no longer in front, the main loop skips everything until it is in front again (READ, `0x9EEDFA`).
Nothing else runs then: no world, no Steam call, no messages. The option `-ignorefocus` (Rockstar's own, DOCS) skips that. See [MAP.md](MAP.md).
`plugin/focus.cpp` does the same as the option, but only while the connection is on. So nobody has to set anything, and alone the game pauses as always.
- The game reads the keyboard only while it is in front, and the mouse only while its window is active (READ). What you type elsewhere does not reach it.
- But it would keep the last state: a held W would stay down (READ). So the plugin lets go of all keys when you leave.
- It does not work with `Fullscreen:YES` (READ). The log says so.
- **Test:** both connect, one leaves the window for 20 seconds while walking, comes back. The log says how long the game stood still.
  Pass: under half a second, and the person stops walking. Both PCs need this version of the plugin.

### How to run test B
Both PCs need the game on Steam and `build/link/twoladders.asi` in the game's `plugins` folder (with an ASI loader, as for the other plugins).
It takes the place of any other `twoladders.asi`. It changes nothing in the game.
1. Both start the game and press **F3** once. That makes two text files next to the plugin and says so in the log.
2. Send each other the number in `twoladders-my-id.txt`, privately. Never put it on GitHub.
3. Both put the OTHER person's number in `twoladders-friend.txt` and save it.
4. Both press **F3** again. A beep, and "Your friend is there" in `twoladders.log`, mean it works.
5. Leave both games running for 6 minutes. You can play and open menus. No alt-tab with a version without `plugin/focus.cpp`.
6. Both press **F3** again, before quitting. The log ends with RESULT. Compare both logs.

**First run, 2026-12-30, 6 min 25 s:** Steam connects the two games directly (TESTED). 378 messages came, none lost, best trip under 30 ms.
Not a pass yet: the second PC stopped sending twice, for 98 and 228 seconds, with no gap in its counter. Its own log shows the
game did not run our code for the same 98 and 228 seconds (TESTED). The player was alt-tabbed then (they said so). The first PC kept running during one short alt-tab, but see the second run. The plugin wrote PASS because it only looked at lost messages. FIXED since: over 2 seconds of silence is not a pass.

**Second run, 2026-12-30, 170 s:** 2,405 messages came, none lost. For the last 2 minutes 16 a second and about 42 ms there and
back (TESTED). The second PC got 2,391, with 0.33% lost and about 40 ms. The full 5 minutes are still open.
In both runs both games stopped running our code right after connecting: 16 to 17 seconds on the first PC, 27 to 31 on the second.
In the second run the first player had alt-tabbed and saw no hang (they said so). So alt-tab is the likely cause there. The second PC was not asked yet.

### How to run test D, both walk
BUILT 2026-12-30, `plugin/together.cpp`. First run the same day, see below. On one PC two made-up games pass, joined by a made-up Steam.
Both PCs need `build/together/twoladders.asi` from the same version, in place of the other `twoladders.asi`. The friend files from test B stay.
1. Back up the saves on both PCs.
2. Both load the same place, on foot, each with a partner. Free roam is best. Else the same case, at the same spot.
3. The main officer presses **F3**, the partner presses **F4**. One each.
4. Within 40 metres of each other a beep comes after 3 seconds, and the partner is your friend. On the guest's screen the looks swap.
   Further apart nothing happens yet. The log says how many metres, every 10 seconds.
5. Walk around together for 10 minutes. Try walking, running, stopping and corners.
   No alt-tab with a version without `plugin/focus.cpp`. With it, alt-tab is fine, also while connected (TESTED).
6. F3 or F4 again ends it, before quitting. The log ends with RESULT.

F5 gives the own look back or swaps again. Use it before a case scene. F9 lets the partner go, F9 again goes on.
It lets go by itself when the partner changes (a load), or when nothing came for a minute, and starts
again by itself when all is well for 3 seconds. That it does so after a real load is THEORY.
The log says for every stop over a second how long it was and how much of that the game was not in front.

**First run, 2026-12-30 01:15, 58 s, both logs read.** TESTED: 3 seconds after they met, each partner became the other player on both PCs. 0% and
0.52% of the messages lost, 52 ms there and back. The guest's look swapped by itself (Bekowsky, and the partner Phelps), held for 49 seconds and
went back at the end. No crash was reported. After about 15 seconds both games said "not on foot" within about 2 seconds of each other, and from then on
the partners stood still. THEORY: a scene or a car. Not enough numbers to judge the distance: 6 to 8 seconds, walking 3.25 and 2.63 m off.

**Second run, 2026-12-30, 15:20 to 15:33, joined through Steam: 10 min 46 s together, no crash (TESTED, from the host's log).**
| What | Result | Mark |
|---|---|---|
| Messages lost | 0.41% | under 2%, met |
| There and back | 50 ms on average | - |
| Off while walking | 1.73 m, worst 9.86 | under 1.5, not met |
| Off while running | 3.45 m, worst 9.94 | - |
| Off while standing | 0.60 m | - |
| This game stood still | once, 8.5 s, at 15:28:16 | under 5, not met |
| Stuck | 27 times. Cure 1 (stop, then a new order) helped almost every time | - |

So the plugin says NOT PASSED. When the game stood still, the partner was gone first and the host was in another place after it, 82 m away. The host said afterwards that a car
ran them over once and they came back to life (said by the host). That fits this moment, because it is the only jump and the only stop in the log (THEORY). So dying
in a session works: the games stayed connected and the walking went on by itself. Both players left the window several times, and nothing stopped because of that.
The video of the host shows them under the ground from about 15:32:10 on. The host says there was trouble with climbing. Seen in the code: a climbing player counts as "not on
foot", so the partner waits, and the distance to the path ignores height (`Flat`), so a partner below or above counts as near. See "Fences and climbing" below.
The rest of the 10 minutes is still to do, and so is leaving the window with the fix on.

**The same run from the guest's log.** 0.02% lost, walking 1.58 m off, running 3.20, stuck 15 times. NOT PASSED here too: the host was silent for 11.3 s, which fits the host's game standing still.
- After a run start 5 m off on average, 5.7 before, so the fix for late runs did not clearly help. Only 2 of the 15 stuck moments had no way to go, so that is not the main cause.
- The host sank slowly, about 1 m a second, still "on foot", from 15:32:17 on. The game said there is no way there. The partner on the guest's PC was put down after them again and
  again, to 44 m under the street (TESTED, in the log).
- The players say: jumping over a fence does not show on the other PC, both ways. Street events pop up for only one.

### Fences and climbing: built, NOT TESTED in the game
Found by recording the game's own partner: on top of a fence he hardly moves for up to a second. Our check for "stuck" (0.6 s) then told him to stop, in the
middle of the jump. That would have hit 6 of his 7 recorded jumps. That the stop breaks the jump is a THEORY. Now:
- While he is over a fence he gets no orders and the check waits. The same while he climbs, for a minute at most. Before, he was let go after 5 s.
- While the other player is in the air, their spots are not used. The path goes from take-off to landing.
- Height counts: right below the other player is not "there" any more, so he is sent up after them.
The message did not change, so both versions can play together. Each PC only shows the jumps if it has the new version itself.
The log says "the partner jumped" and "the partner climbed", and at the end how often the other player jumped.
**The ground:** if the other player gets lower and lower and the game knows no way there, the partner waits up here. After 3 seconds at one height it counts as a real place again.
Why a player sinks is not known yet.

### Fences, second version: built, NOT TESTED in the game
After the third run. When the other player has landed, the partner gets one order to that spot and is then left alone. If he is not over after 3 seconds plus the way there, or if the
game says there is no way, he is put over. Up a low wall works the same way. If they jump back before he went, he stays. While they are in the air he gets no new spot.
The log has a line for each jump with both spots, and "over it alone after" or "putting them over", with the totals at the end. The message did not change.
Outside the game the old and the new version both jump the made-up fences, so that test does not show why the partner missed so many. Only the new one gets him over a fence he cannot jump.

### Third run: what to try (both PCs need the same version, built from this commit or later)
1. Join with F8, walk a minute.
2. One jumps a low fence three times, the other watches the partner. Then the other way round.
3. One climbs a ladder or a drainpipe and waits at the top. The partner starts to climb only then.
4. Compare the light and the shadows: the guest should have the host's time of day.
5. Walk on until 10 minutes are full. End with F8 before you quit. Keep `twoladders.log` and `twoladders-events.log` from both PCs.
6. If both have a version with `plugin/ride.cpp`, the cars too: "Test with two" in [PLAN-cars-and-time.md](PLAN-cars-and-time.md).

If somebody sinks into the ground, note the time and what they did just before. Street events are not shared yet.

### Third run, 2026-12-30, 16:33 to 16:42, main 886a420
From the guest's log (Abtrifunyun). 8 min 52 s, no crash, neither game stood still. Joined through Steam at the first try.

| What | Result |
|---|---|
| Fences | The host jumped 16 times, the partner 10 times by himself. **The partner jumps now** (TESTED). Sometimes there is no way for him right after landing |
| Climbing | Nobody climbed something high, so no result |
| Sinking into the ground | Did not happen |
| Time of day | Set twice, 10:38 to 10:55 and 14:07 to 14:51 (TESTED). The second time the guest had their notebook open for 45 s. That stops their clock and not the host's (THEORY) |
| Walking | 1.43 m off on average, the mark is under 1.5. Running 2.38 m. 0.43% lost, 87 ms there and back |
| Stuck | Put back once, and 3 times because they were too far off |
| Cars | The host sat in a car three times and 1284 messages came. **No car was used on the guest's PC.** Our mistake, see [PLAN-cars-and-time.md](PLAN-cars-and-time.md) |
| Event log | All 386 listeners in place, 10157 lines, the game ran fine with it |

It says NOT FINISHED only because it was shorter than 10 minutes.

From the host's log (ActuallyToxic), the same run:

| What | Result |
|---|---|
| Game | No crash, never stood still, 60 fps, all 386 listeners in place. 0.07% lost |
| Walking | 1.45 m off on average, running 2.79 m |
| Fences | The guest jumped 29 times, some of them on the spot. The partner jumped 3 times |
| Standing on something | At 16:37:51 to 16:38:11 the guest stood on top of something 1.7 m high (`-945.3 102.5 3508.1`). **The partner did not get up there.** They stayed on the ground beside it and were stuck 3 times (TESTED). Not looked into yet |
| Too far off | Put back on the path 8 times |
| Cars | The same mistake: "there is no empty car near" with parked cars around. The fix is in 727b335, not tried in the game yet |

### Fourth run, 2026-12-30, 17:23 to 17:34, main 59fc296
All four files are on the branch `the-two-ladders-logs`, folder `runs/run04_2026-12-30_1722_59fc296`. No crash. 0.42% lost on the guest's side.

| What | Result |
|---|---|
| Menu | Joined and left through the Multiplayer tab (TESTED) |
| Fences | On the guest's PC the partner got over 2 times by himself and was put over 1 time. On the host's PC 5 and 1 |
| Climbing | About 5 m up and down again behind the other player (TESTED) |
| First drive of the guest | The host saw it 0.10 m off on average, 0.69 m at most, for 39 s (TESTED) |
| Second drive of the guest | On the host's PC the car was put back 3 times in 20 s, so it teleported. At the first of them a police car close by moved 8 m. The host had parked that one there 13 s before, and the guest's PC never showed it (THEORY: it stood in the way) |
| Drives of the host | After the first restart the guest never saw one. The story's own cars come with the game's driver in them, and our plugin refused every car with a driver like that |
| First death | The guest ran the host over. Both games took it as a death, 2.4 s apart, and both restarted |
| Second death | Only on the guest's PC: the partner died there and the guest's game restarted. The host was not hurt |
| Time of day | Right after a restart the host's game says 12:00 for a moment. The guest got that, then the right time |
| Looks | After the first restart the clothes were changed back by the game, and it stayed wrong. Built after it, NOT TESTED: three seconds wrong and the clothes are put on again |

**Fixed after it, NOT TESTED in the game:** the partner can not die in your game any more, only your friend's own game decides that. A partner in a story car works, see
[PLAN-cars-and-time.md](PLAN-cars-and-time.md). The time of day waits 3 seconds after the game stood still.

### Fifth run: what to try
Both need the same version and are connected from start to end. Free roam, about 15 minutes. Keep both logs from both PCs.
1. Join through Multiplayer in the pause menu, both choose the looks. Walk, run, jump two fences, climb one ladder. Then the other one does it.
2. The host drives around the block in traffic, stops next to the guest and gets out. **The guest looks:** does the partner drive, get out by the door, and does the car stay where it was left?
3. The guest does the same, the host looks.
4. One drives, the other presses **F6** and rides along for a few minutes. **F6** again to get out.
5. One runs the other over. **Both say what happened on their own screen.**
6. One drives over 400 m away and comes back.
7. Quit to the menu on one PC, join again. **Both look:** are the looks still swapped?

In the log: "gets out of the car by himself", "stands in the way of your friend's car", "The partner died", "no ground under the partner", "gone from your game".

### Fifth run, 2026-12-30, 18:18 to 18:38, main 64ce109
947 seconds connected, no crash. The four logs are on the branch `the-two-ladders-logs`, `runs/run05_2026-12-30_1817_64ce109`. "Said" is what the two players said, the rest is from the logs.

| What | Result |
|---|---|
| Where the partner is | 0.04 to 0.06 m off standing, 0.10 walking, 0.15 to 0.20 running. Holding him on the spot every frame works (TESTED) |
| He slides (said) | We moved him 59% of the way on the host's PC and 68% on the guest's, so his own legs did little. In run 4, without being moved, they kept up. THEORY: being moved takes his own step away |
| He looks the wrong way (said) | The way your friend looks was sent all along and used by nobody |
| The friend's car slides, rises about a metre and sinks into the road (said) | Our rule for the height was made for a car without gravity, but it was used on the ones with weight, and not on the ones without (kind of motion 4 has weight, 6 has none, found later the same day). Our rule for the height only worked when it was over 0.4 m off, and nothing slowed it down again. The same rule on a made-up car without gravity gives the same thing: 0.43 m up, 0.43 m down, for ever. When it stood still we left it alone, and such a body keeps the last bit of speed it had |
| The friend's car is another kind (said) | A street car that only one PC has. The game was asked for a story car, and Kelso's Chevrolet came for a Buick, a Town and Country and a pickup |
| Deaths and falls are different on both screens (said) | Nobody told the other PC. A car that knocks you down knocks the partner down too, at the same moment (TESTED, 5 times). After your death he got up again |
| He fell next to a ladder and lay there for 110 seconds (said, 18:27:28) | We pulled at him while he lay there, and he did not get up until he was put in a car. When a car knocked him down and nobody pulled, he was up after 4 to 5 seconds, every time |
| Ladders | Climbed with each other once each way, 0.08 m off. Twice "the nearest ladder is another one", 18:32:34 and 18:32:46, and 21 messages not understood between 18:31:54 and 18:32:54. FOR TOXIC |
| Small scenes | While your friend stands, the game lets the partner look around for 1.3 to 3 seconds. When they walk on he is left behind and then jumps up to 9 m. 13 times on the host's PC |
| A cutscene on one PC only (said) | Street cases. UB004 ran on the guest's PC alone. Not shared yet |
| Other cars and people | Each PC still has its own traffic |

### Built after it, tried in the sixth run
- **He looks where your friend looks.** Turned a bit every frame.
- **His own legs walk.** He is only moved when he is over 0.5 m off, 0.9 running, and then until he is right again. The log says how much of the way his own legs did, with and without being moved. That tests the theory above.
- **Small scenes end** when your friend walks on.
- **Falling and dying are sent.** He falls when your friend falls, with the game's own function. When your friend is dead he stays down until they live again. When he fell alone he is put on his feet after 6 seconds at the latest.
- **The friend's car.** It is kept without gravity as long as your friend drives it, and we do the height and the slope. Nothing on your street can push it. It is held in place while your friend's car stands, with the hand brake on. Steering, gas and brakes are sent, so the wheels should turn.
- **The same kind of car.** The game is asked for exactly the kind your friend drives. If it does not come within 8 seconds, another one has to do, and the log says so.

- **The same street.** Near the host the guest sees the host's cars and people. See "The same street" in [PLAN-cars-and-time.md](PLAN-cars-and-time.md).

The messages are different and the join version is 3, so **both PCs need this version**.

### Sixth run, 2026-12-30, from 19:58, main 67b025a
Over 6 minutes connected, no crash, two deaths, filmed on both PCs. Seen in the two videos, or read in the guest's log. The host's log is not here yet.

| What | Result |
|---|---|
| Where the partner is | 0.10 m off standing, 0.21 walking, 0.36 running (3 seconds of it), on average |
| His own legs | 58% of the way while left alone, 30% while we moved him. He looked 34 degrees away from where the friend looks |
| The friend's car | The right kind, 0.05 m off on average, at most 0.11 m too high or low. It slid 1.5 m in 61 s of standing still |
| Riding along with F6 | 31 seconds. Getting out between two cars that touch: he sits stuck on the ground until F6 again |
| The same street | Works. Cars 1.46 m off on average, people 0.25. No room 1371 times, 47 cars waited for their kind at the end |
| Colours | Several cars had another paint on each PC. Changed in ed13158 |
| Ladders | Up together, 0.08 m off. Down: the host saw him drop off and lie there for 4 s. FOR TOXIC |
| Walking on the spot | The host saw it while the guest stood still, 20:01:28 to 20:01:47. Changed in bc454f7, if that was the cause is a THEORY |

### Seventh run, 2026-12-30, 21:12 to 21:22, main 3a8e405 (b3b435d on the host's PC, the same code)
No crash, filmed on both PCs, all four logs are there. The videos were looked at frame by frame where he jitters.

| What | Result |
|---|---|
| Where the partner is | 0.02 m off standing, 0.23 walking, 0.41 running, on average |
| Where he looks | Much better, said the user. 20 to 26 degrees off in the logs |
| Name tags | Seen on both PCs |
| Jitter while walking | He stands dead still for 8 to 13 frames, then shoots ahead. Changed, see docs/MAP.md "Walking" |
| Twitching while standing | About once a second the game turns him one way and we turn him back. Not alt-tab itself. Changed, see docs/MAP.md "Turning" |
| The guest and street cars | Never got into one with the normal key, only with F6. Changed, the cause is a THEORY |
| Fences | No jump was copied, every message was refused. FOR TOXIC |
| Ladders | At most 0.30 m off. When the host climbed longer than 5 s the guest's street was thrown away, 3 times. Changed: climbing and falling do not count as a load any more |

### Eighth run: what to try
Both connected from start to end, free roam, about 15 minutes, both with the new version. Film both screens if you can. Logs first after it.
1. Walk next to each other, then run, with turns and stops. **Does he glide along with moving legs, or still stop and rush?**
2. Stand still for half a minute, look another way than you came from, a few times. **Does he twitch?** Then the same with one of you out of the window.
3. The guest walks to a **parked car** and gets in with the normal key, not F6. Then to a car with a driver at a red light. **Does it work?** Then drive off, the host looks.
4. The host climbs a ladder and stays on it for 10 seconds. **Does the guest still see the same cars and people?**
5. What is left of the seventh run: same colours, taking a car with people in it, the name tag in menus and scenes.
6. The **small box** in the top right corner and the Multiplayer tab: does it say the right thing while you connect, press Escape, leave the window, leave and join again? Is it in the way of
   anything? The steps are in [PLAN-menu.md](PLAN-menu.md), "Test M4 with two". The log also has a line about Steam lobbies near the start.

In the log: "you are next to a car, so it can be driven", "you got into one of your friend's street cars", "you came next to a street car", "The game was asked to turn him", "the game wants him to look", "his own legs did", "Your own street is back".

### Eighth run, 2026-12-30, 22:04 to 22:16, main c9c187e
| What | Result |
|---|---|
| Connection | 52 ms on average, 0.46% lost on the host's PC, 0.00% on the guest's. No crash |
| Joining | The first join did not hold: the guest was 1010 m away and silent for 7.6 s, and left after 38 s. The second one, through the menu in the same session, worked at once and held for 518 s |
| Guest into a street car | Works, twice (both logs), a parked police car. Driven for 271 s, on the host's PC 0.03 m off on average, 1.12 m at most |
| Riding along | The host sat in the guest's car for 180 s, up to 119 km/h (SEEN) |
| The same street | On the guest's PC cars 1.30 m off on average and people 0.46 m, 65 cars and 78 people at the end. No room for a car 2188 times |
| On foot | 0.00 to 0.06 m off on average on both PCs. He walked although he should stand: never on the host's PC, once on the guest's, and he was stopped |
| Jitter, twitch | Gone in the spots looked at frame by frame in the host's video. No video of the guest |
| Sliding | "lots of sliding still" (the host said). His own legs did 53% of the way on the host's PC, 44% on the guest's. At the start of a run he slides about a third of a second before the first step (SEEN) |
| Looks where they look | 22 and 28 degrees off on average |
| Ladders, fences | 0 of 4, 0 of 6. Both are changed since then (6b71356), not tried in the game yet |
| The guest was 42 m away at once, 22:15:36 | Street case `UB004` began on the guest's PC alone. Its `TeleportActorAction` put the player at -1235.3 95.6 3706.9 and the scene `20000_ub004_intro` played. The next step of the case put them back at 22:16:09 (READ in the guest's log). The host saw none of it |
| The same case on the host's PC | It began at 22:14:01, when they drove past. The clock stood still at 15:58 from then on |
| A standing friend's car | Slid 1.57 m in 31 s |
| Names, small box | On the host's screen (SEEN) |
| Steam lobbies | "work for this game", in both logs |

### Ninth run: what to try
Both need the new version (join version 4, the message is longer).
1. **Sliding.** On foot, close to each other: walk, run, stop, turn, 2 minutes each way. He walks by your friend's own stick now, see "Walking by a stick" in [MAP.md](MAP.md).
2. **Turning.** Stand and turn on the spot. He should turn with you.
3. **A fence and a ladder**, each of you once, the other one watches. Up the ladder and down again.
4. If a **street case** begins on one PC, write down the time. It is not shared yet.

Stay connected and together from start to end. Film both screens: there is no video of the guest's screen from the eighth run. Logs first after it.

In the log: "his own legs did", and under it "setting off", "going on", "stopping". "he walks by their stick" or "by orders". "he looked ... degrees away".

### Seventh run: what was to try
Run 6 (2026-12-30) was filmed on both PCs and compared picture by picture. The street, the friend's car and riding along worked. These are new since then.
Both connected from start to end, free roam, about 15 minutes. Both need the new version. Keep both logs from both PCs.
1. Stand face to face on a busy street. **Same cars, same colours?** Name a few to each other.
2. The host stops a car with people in it and takes it. **The guest looks:** the same car, the same colour, the same number plate? Are the people out?
3. The same the other way round: the guest takes a car, the host looks.
4. Is the friend's **Steam name** above their head, on both PCs? On foot, in a car, far away, behind a wall? Is it gone in the pause menu and in a cutscene?
5. The guest stands still for half a minute, then opens the notebook. **The host looks:** does he stand, or walk on the spot?
   The same right after the host gets out of a car, and right after a load. The log says how often he had to be stopped.
6. The guest climbs down a ladder. **The host looks:** does he climb, or fall and lie there?

If the name makes trouble, an empty file `twoladders-no-names.txt` in the `plugins` folder turns it off on that PC.
If the guest's game crashes: note the time, start again, and put an empty file `twoladders-no-street.txt` in the guest's `plugins` folder for the rest of the session.

In the log: "gets the paint of theirs", "the very same one", "painted", "You see your friend's street now", "Street: the first car stands", "Street: the first person stands", "your friend's street:", "off on average", "wait for their kind", "took a car off your street", "his own legs did", "too high", "is down, so is the partner", "he walks although he should stand", "stopped again", "Name tag: it is on the screen", "the name tag was on the screen for".

### The event log (built 2026-12-30, works in the game)
`twoladders-events.log`, next to the plugin. The last five games are kept, 32 MB each at most. It only listens. To send one over: it holds no Steam IDs.

| Starts with | What |
|---|---|
| `YOU`, `PARTNER`, `PERSON` | what they do now, being hurt or killed and which car was close, coming back to life, jumping to another place, fighting, shooting |
| `CAR` | appears, is gone, crashes, damage, turned over, siren |
| `ACTION` | one of the 298 kinds of mission actions, with what it was told to do |
| `MIND` | somebody's behaviour begins or ends, 44 kinds |
| `EVENT` | explosions and other things without an owner |
| `SCREEN`, `SCENE`, `TALK`, `CASE`, `WORLD` | menus and screens, cutscenes, conversations, the case, the hour, the weather, loads |
| `FRIEND`, `KEY`, `WINDOW`, `MOD` | our own side: the friend's state, our keys, leaving the window, and every line of the normal log |
| `HERE`, `GAME` | where you both are every 5 seconds, and when the game stood still |

The same line again within 5 seconds is counted, not repeated. Not in it: animations, sounds, and what is loaded from the disk.
The list of actions comes from `tools/make_events.py`, which checks every one against the program.

## The message
Sent 20 times a second, and at once when the pace changes. 44 bytes, so about 1 KB a second each way. BUILT: `plugin/message.cpp`.

| Field | Why |
|---|---|
| Mark and version | Ignore anything that is not ours, or from another version |
| Kind | 1 = body, 2 = clue inspected, 3 = notebook and objectives, 4 = hello: once a second, with the role and if the game is in front. More are free for the shared world |
| Counter | Drop old or double messages |
| Sender's clock in milliseconds | Play the path with the right timing |
| Position, 3 numbers | Where to walk |
| Facing, 2 numbers | Which way they look |
| State | On foot, in a car, something else, down, or dead |
| Pace and direction | What they push for with the stick. The partner's legs walk by it |

## What the receiving PC does
1. Keep the last 3 seconds of messages as a path, the same kind the F7 test records.
2. Play it 600 milliseconds late (200 before 2026-12-30), so the steering sees a run coming and one lost message does not matter.
3. Steer the partner with the game's own walking functions. TESTED with a recording.
4. **Hold the partner once, when connecting, and keep holding.** One run that began this way went perfectly (TESTED once).
5. More than 10 metres off, or stuck after both cures: put them on the path. TESTED, it works but looks jumpy.
6. No message for 1 second: stand still. The log says so. F9 always lets go.
7. The other player is in a car or a cutscene: stand still where they were last seen.

**Keeping up when running** is the known weak spot: 3.4 metres behind on average once running started, against 1.3 before that.
Why (from the run 6 log): you run at about 6.2 metres a second, and "run" moves the partner at about 5.9, so they never catch up.
The speed order `0x5FC0C0` also takes a ratio that the speed is multiplied by (READ). The game's own calls use 0.5 to 1.2.
The mirror uses 0.8 to 1.2, aims one second ahead, and reacts to how far behind they are. TESTED 2026-12-30: with ratio 1.2 they
run at about 7.2, so they do catch up. What is left is the start of a run and sharp turns.

## How far apart
The first limits were 50 metres on foot and 250 in a car. They were only our own caution. In run 4 people were on the street up to about 350 metres from the player and cars up to 404 (from the
event logs). The game's own code for the two officers (`0xA35000` to `0xA3D800`) compares their distance only once, at `0xA3B583`: over 50 metres the partner does not call out to you (READ).

| Your friend is | What you get |
|---|---|
| On foot, up to 300 m away | The partner walks and runs after them |
| On foot, further away | The partner is put where they are, about once a second, and stands there when they stand. He walks again when they are within 270 m |
| Driving, up to 400 m away | A car with the partner in it. Over 400 m he is moved along without a car, and gets the car back within 350 m |
| In a car that your PC can not show | The partner is moved along with them when they are over 30 m from him. He does not run back to you |

NOT TESTED in the game: if there is ground under him so far out. If he falls, he is put back up each second and the log says how far away that was. If the game takes him away twice in a minute
while he is far out, the plugin stays below that distance for the rest of the session.

## Who can die
- The partner is your friend, so their own game decides if they die. Yours gives the partner the game's mark for people who can not be hurt: `Actor +0x1D9`, checked at `0x52B860` and `0x52B8D0`
  before any health is taken (READ). It is put on when your friend is there, and goes back to what it was with F9 or at the end.
- They still fall over when a car hits them (TESTED, run 5). On your friend's PC the same car hits the real player, and there it counts.
- When your friend falls or dies, their PC says so, and yours lets the partner fall. The dead stay down until they live again (built, NOT TESTED).
- When your friend dies, their game restarts and yours goes on. For playing a case together that is not enough.

## Safety
- Only talk to **one** Steam ID, written by hand in a settings file next to the plugin. Everything else is ignored.
- That file never goes to GitHub. It holds a friend's Steam ID.
- A message is only numbers. Check size, version, and that every number is sane (not NaN, inside the city) before use.
  Nothing in a message can make the plugin run code or open a file.
- Whether a direct Steam connection shows your internet address to the other player is NOT answered by Valve's page. Only
  connect to someone you trust.
- Back up saves on both PCs first. The plugin writes nothing to a save, but the game does.

## Tests, in order
Each one has to pass before the next.

| # | Test | PCs | Pass | If it fails |
|---|---|---|---|---|
| A | **Live mirror.** The partner copies you 2 seconds late, with no recording. The messages go through the real packing and checking code, but stay on one PC | 1 | 5 minutes with walking, running and stops. Under 1.5 m off when walking and 3 m when running. No crash | Tune the running, or read the stuck log |
| B | **Hello.** Both games send a counter through Steam. Nobody moves | 2 | 5 minutes, under 2% lost, both logs show the delay | Use plain UDP |
| C | **One way.** DROPPED, the user does not want it (2026-12-30). D comes instead | - | - | - |
| D | **Both ways**, with the roles. Chosen by the user, 2026-12-30 | 2 | 10 minutes, 5 of them together, no crash on either PC. Under 1.5 m off when walking, counted after a minute of walking. Under 2% lost, under 5 s of silence and under 5 s of standing still in all | Find which side stops first |
| R | **Roles.** Swap the looks on one PC: you look like the partner, the partner looks like the main officer | 1 | Both looks are right for 10 minutes, also after a load. You can still walk, drive and inspect a clue. No crash | Try the real switch |
| E | **Rough spots.** Alt-tab, pause menu, getting in a car, one player quits | 2 | The other game goes on, the partner just stands | Fix each one |
| F | **One clue.** The guest inspects a clue in a case | 2 | It is in the host's notebook too, once, and the case goes on | Send the saved bytes of the clue instead of the step |
| G | **A whole crime scene**, both looking for clues | 2 | Both notebooks match at the end | Log which clue differs |

Test R has STARTED, 2026-12-30: F5 swapped both looks and swapped them back, no crash, both looked right (TESTED, seen by the user).
It swapped twice, for 62 and 107 seconds, and the looks held both times. Still to do: 10 minutes, a load, driving and a clue.

Test A was RUN 2026-12-30 for 5 min 24 s, no crash. F2 starts and stops it. Walking 1.25 m off, PASS. Running 3.53 m off, NOT PASSED.
Looked at again 2026-12-30: 13 of 19 run starts went over 5 m off, straight ones as much as those with a turn. 5 of the 13 were stuck moments. After the
order to run they often dropped to 0 or 1 m/s first. The old steering also sent them up to 6 m straight ahead, where nobody had walked.
BUILT 2026-12-30, not run in the game yet: 0.6 s late, sent along the real path (only the last 0.4 s is a guess), a failed path is noticed and logged, and
every run start is measured. On a made-up partner with the same bad habits the old steering gives 2.8 to 4.3 m while running and 4.5 to 6.4 after a run
start, like the log (3.53 and 5.7). The new one gives 0.5 to 1.2 and 1.4 to 2.5. Test it with F2 on one PC, because the old numbers are from that too.
A pretend cable holds each message for 1.8 seconds and drops one in 50. The steering then runs 0.6 seconds late (0.2 in the run of 2026-12-30), as with a real second PC.
The long part of test R is put off (user said so, 2026-12-30). It still has to pass before two PCs rely on it.

A and R need only one PC, so they come first. R needs nothing from A. Test B needs no walking code, so it can be built at the same time.
Before D, both load free roam at the same desk and meet at the same spot.

## Who does what (2026-12-30)
| Who | What |
|---|---|
| ActuallyToxic | The bodies on foot, fences and ladders. Then the rest of test R |
| Abtrifunyun | Cars, the street and the time of day, see [PLAN-cars-and-time.md](PLAN-cars-and-time.md). The menu, see [PLAN-menu.md](PLAN-menu.md). Sharing clues: F and G |
| Both | Running D, E, F and G on two PCs |

## Not known yet
- If the game puts swapped looks back after a load or at a new case.
- If the main officer's face still moves right in talks and cutscenes while swapped. Swap back with F5 before a case scene in the first test.
- Why the partner sometimes gets stuck. 3 of 5 full copies got stuck, the last two did not.
- What the partner does in fights, on stairs, or when the game wants them for a case.
- If the game keeps running its Steam call in every menu. If not, messages stop while paused, and rule 6 covers it.
- How to share street cases. In the eighth run one began on each PC by itself, at different times.

## Sources
- https://partner.steamgames.com/doc/api/ISteamNetworking
- https://partner.steamgames.com/doc/features/multiplayer/networking
Read 2026-12-29. Part of the first page was read as a summary.
