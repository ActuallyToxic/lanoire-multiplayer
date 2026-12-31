# Note on test 8

From both logs and the host's video, which has no sound. There is no video of the guest's screen. The video was looked at with one picture every 4 seconds, and closer at the spots below.

READ = seen in the code or in a log. SEEN = in the video. THEORY = not proven.

## What worked for the first time

- 22:08:49 and 22:11:45: the guest got into a parked police car on the host's street with the normal key, and drove it for 271 seconds in all. On the host's PC it was 0.03 m off on average, 1.12 m at most (READ and SEEN).
- The host rode along with F6 for 180 seconds, up to 119 km/h (SEEN).
- The first join did not hold: the guest was 1010 m away. The second one in the same session, through the menu, held for 518 seconds (READ).
- Steam lobbies work for this game, both logs say so (READ).

## Ladders

- 22:14:47, 22:16:15 and 22:16:27 on the host's PC, 22:15:01 on the guest's: "he cannot: the nearest ladder is another one" (READ).
- 22:14:46: he hangs on the ladder without climbing, falls at 22:14:49 and lies there until 22:14:54. At 22:16:28 he falls again (SEEN).
- Changed after this test in `6b71356`. Not tried in the game yet.

## Fences

- The guest jumped 4 times and the host 2 times. The partner jumped 0 times on both PCs (READ). Same cause as in test 7.
- Changed after this test in `6b71356`. Not tried in the game yet.

## The guest was 42 m away at once

- 22:15:36: street case `UB004` began on the guest's PC alone. Its `TeleportActorAction` put the player at -1235.3 95.6 3706.9, and the scene `20000_ub004_intro` played (READ).
- 22:16:09: the next step of the case put the player 37 m back (READ).
- The host's PC got no scene, only the friend's new spot: 42 m away at once, and still there for 34 seconds (READ in the host's log).
- On the host's PC the same case had begun at 22:14:01, when they drove past. The clock stood still at 15:58 from then on (READ).
- To try: hold street cases back while two play together, or start them on both PCs.

## Sliding feet

- His own legs did 53% of the way on the host's PC and 44% on the guest's (READ). At the start of a run he slides for about 0.3 seconds before the first step (SEEN).
- THEORY: the game pulls him back to its planned path while we push him on. Changed in `f350de2`, he walks by the friend's stick now. Not tried in the game yet.

## Smaller things

- A friend's car that stood still slid 1.57 m in 31 seconds (READ).
- 22:09:51: the guest's car hit the host at 78 km/h. Health went from 100 to 10, and he was up again after 4.5 seconds (READ and SEEN).
- From 22:15:37 to the end the host was stuck at the elevator hole of the building site. THEORY: a trap of the game itself, not checked.
