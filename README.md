# Test logs of The Two Ladders

This branch only holds logs. The code is on `the-two-ladders`. Never merge this branch into it.

Until 2026-12-30 the mod was called Second Badge. Logs from before that keep their old names, `secondbadge`.

## How things are named

    runs/run04_2026-12-30_1722_59fc296/host_secondbadge.log
         |     |          |    |       |    |
         |     |          |    |       |    the name the game gave the file
         |     |          |    |       host, guest or alone
         |     |          |    version both played: the first 7 characters of the commit
         |     |          start time of the host's log, 24 hours
         |     date, year first
         number of the test, two digits

- One folder for each test. Both players put their files in the same folder.
- `host_` is the one who opened the game, `guest_` the one who joined, `alone_` a test on one PC.
- Two files each: `twoladders.log` (short) and `twoladders-events.log` (everything that happened).
- `NOTE.md` in a test's folder: what was found out from the logs, videos and code. Tests 7 and 8 have one.
- Upload the files as they are. Do not change or replace a log that is already here.
- New test: take the next number and add a line to the list below.

## Before you upload

This repository is public, so everybody can read these files.
- Never upload `twoladders-friend.txt` or `twoladders-my-id.txt`, or the same two under the old name `secondbadge`. They hold Steam IDs.
- Search the logs for `7656119` (that is how a Steam ID starts), your name and `Users\`. There should be nothing.

## How to add your files

On GitHub: pick the branch `the-two-ladders-logs`, open the folder of the test, then **Add file > Upload files**. Rename them on your PC first.

## The tests

| Test | Date and start | Version | Here | Missing | In short, from the logs here |
|---|---|---|---|---|---|
| run04 | 2026-12-30 17:22 | `59fc296` | host and guest, both files | nothing | No crash. Joined through the pause menu. The host's PC saw 8 fence jumps of the guest: the partner jumped 5 himself, was put over 1 time and stayed 1 time because the guest came back. When he jumped, he was over 2.1 to 5.5 seconds after the guest had landed. Put back on the path 15 times. One ladder climbed, 5.0 m, after the guest was already up. Running 3.16 m off on average, walking 0.98 m. Cars: on the host's PC the guest's first drive was 0.10 m off on average, 0.69 m at most. His second drive was put back 3 times in 20 seconds. On the guest's PC the host was only seen in a parked car, his two drives after the first restart were not shown. The guest ran the host over twice: the first time both games restarted, the second time only the guest's |
| run05 | 2026-12-30 18:17 (start of the guest's log, the host's game started at 18:20) | `64ce109` | host and guest, both files | nothing | No crash, stayed connected for 947 seconds. Seen by the guest: cars of the wrong kind or in another place, the host's car slid and moved up and down, people faced the wrong way. One player floated and the other slid. A cutscene played on one PC only. After deaths the two games showed different things: one lay on the ground and got the death screen late, the other got up again behind his death screen. The partner fell off a ladder and stayed down. The host's log says: walking 0.11 m off on average, running 0.15 m. The guest jumped 1 fence and the partner did not jump with him. Of 3 ladders the partner climbed 1 and could not get on 2. The guest drove for 198 seconds, 0.12 m off on average. The host's game stood still 4 times, 25.2 seconds in all |
| run06 | 2026-12-30 19:56 (start of the guest's log) | `67b025a` | host and guest, both files | nothing | No crash, connected for over 6 minutes. The first time with the same street: 74 cars and 78 people at the most, cars 1.46 m off on average, people 0.25 m. Two deaths, the connection held. The friend's car was the right kind and 0.05 m off on average. The guest rode along with F6 for 31 seconds and never got into a car without it. One ladder climbed together. On the host's screen the guest walked on the spot from 20:01:28 to 20:01:47 |
| run07 | 2026-12-30 21:12 (start of the guest's log) | `3a8e405` (the guest's), `b3b435d` (the host's, the same program) | host and guest, both files | nothing | No crash, connected for 8 minutes. Seen by the guest: standing 0.02 m off on average, walking 0.23 m, running 0.41 m over 11 seconds. The partner went up a ladder 2 times and down 2 times with the host, at most 0.30 m off, and did not fall. The name tag was on the screen. The host jumped 7 fences and the partner jumped 0 times: 191 messages were not understood, about 27 for each jump. The jump message holds the landing spot as an offset from the person, and the check takes it for a place, so it refuses it. When the host climbed for longer than 5 seconds the guest's street was thrown away and made again, 3 times. The host drove for 63 seconds, 0.02 m off on average, the guest rode along for 24 of them. Said by the players: the guest cannot get into cars. Seen by the host: standing 0.05 m off on average, walking 0.29 m, running 0.39 m. The guest jumped 18 fences, 354 messages were not understood, the partner jumped 2 times by himself. His own legs did 68% of the way while left alone, 37% while he was moved. He looked 24 degrees away from where the guest looked. Both left the window several times, and nothing came from the guest for 4 seconds at 21:18:24 |
| run08 | 2026-12-30 22:04 (start of the host's log) | `c9c187e` | host and guest, both files | nothing | No crash, connected for 518 seconds, 52 ms, 0.46% lost. The first time the guest got into a car of the host's street and drove it: 271 seconds, 0.03 m off on average. The host rode along with F6 for 180 seconds. The partner was 0.00 to 0.02 m off on foot. Ladders: he could not get on, 3 of 3 times on the host's PC and 1 of 1 on the guest's, "the nearest ladder is another one", and he fell twice. Fences: the guest jumped 4 times, the partner never, 93 messages not understood. At 22:15:36 the guest jumped 42 m away and was back at 22:16:10, the guest's log says why: a street case, UB004, started on the guest's PC alone, and its cutscene put the player there |
