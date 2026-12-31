# Problems and how to get past them

Seen on the guest's PC, game build 2675.1 on Steam, with V-Patch 2.0 and its Ultimate ASI Loader 7.7.0.

## The game crashes 1 or 2 seconds after starting
- **Do:** start it again. It worked on a later try every time so far (TESTED).
- It happens now and then, error `0xC0000005`. Two crash dumps show it dies in `MTLX.dll`, the game's copy protection. The loader (`dinput8.dll`)
  was in by then, but V-Patch and our plugin were not. So it is not our plugin and not the save (TESTED).
- Others have it too, on the same build: V-Patch issue 30 (REPORTED).
- THEORY: the loader and the copy protection get in each other's way.
- Not tried yet: a newer Ultimate ASI Loader, another file name for it.

## The camera keeps spinning
- **Do:** unplug the PS4 controller, and use keyboard and mouse. It stopped when the controller was unplugged (TESTED).
- THEORY: the game does not know this controller and reads its triggers as the camera stick.
- Not tried yet: Steam Input, the game's own option `joysticktype`.

## Both players need free roam
Free roam is **Cases > Traffic > The Streets of L.A.** It is only in the list when the desk is finished. A 100% save works (TESTED):
1. Back up `Documents\Rockstar Games\L.A. Noire` first. Start the game once before that, or the folder is not there.
2. Get the save from https://www.nexusmods.com/lanoire/mods/13?tab=files and use its folder "Complete (Except Street Crime)".
3. With the game closed, copy **both** `SaveGame1.lanoire` and `prefs.lanoire` into `Profiles\<8 letters and numbers>\L.A. Noire`.
   With only the first one the game looks brand new. `prefs.lanoire` replaces your own, so sound and control settings may change.

Not known: if this save sets off Steam achievements.
Free roam has no notebook, clues or objectives. To test those, replay a case from Cases.

## The game opens in a tiny window
- The game picked 1280x720 on its first start. With the game closed, change the `Resolution` line in `settings.ini` to your screen,
  for example `Resolution:2560x1440x180` (TESTED).
- A smaller size, like `1920x1080x180`, leaves room to see other windows. That is handy for testing alt-tab.

## You and your friend see each other in the wrong place right after joining
- **Do:** pick **Leave** under Multiplayer, meet at the same spot, then join again. In run 8 the first join did not hold, with 1010 metres between the two.
  The second one worked at once and held (TESTED). THEORY: the distance was the cause.

## One of you is suddenly somewhere else
- A street case began on that PC. Its scene moves the player to where the case starts. The other PC sees none of it (TESTED in run 8: 42 metres, for 34 seconds).
- **Do:** write down the time and go back to each other. Street cases are not shared yet.
- Not tried yet: holding street cases back while two play together.

## You cannot join each other after an update
- Both need the same version. Since 6014c25 the messages are different (join version 4), so older ones do not fit.
- The file is called `twoladders.asi` now. Take an old `secondbadge.asi` out of the `plugins` folder, only one of the two may be there.
