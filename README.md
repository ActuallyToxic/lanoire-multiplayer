# The Two Ladders, a co-op mod for L.A. Noire

Two players walking around together in L.A. Noire on PC. The host plays the main officer. The player who joins is the partner,
on both screens.

**Status, 2026-12-31: an early test, not a finished mod.** Two PCs have been in it together eight times, the longest for almost 16 minutes without a crash. You cannot play
the story together yet. Expect bugs, and back up your saves first.

## What works

| What | How it is known |
|---|---|
| Two games connect directly through Steam | Tested on two PCs. About 40 to 95 ms there and back. When both games kept running, under 1% of the messages were lost |
| Each player's partner becomes the other player and stays where they are | Tested on two PCs. In the eighth test at most 0.06 metres off on average, standing, walking or running, on both PCs. The jitter and the twitch were gone in the spots looked at, but his feet still slide. He walks by your friend's own stick since then, that is only tested outside the game |
| The joining player looks like the partner on their own screen | Tested on two PCs, held for 49 seconds and went back at the end |
| The game keeps running when you leave its window | Tested on two PCs. Both left the window several times while connected, and the game went on. New and only tested outside the game: the picture does not go black, the mouse is not trapped, and a Steam invite works while you are out of the window |
| Inviting, joining and leaving through Multiplayer in the pause menu, with no Steam ID | Tested on two PCs. Leaving and joining again in the same session works too (eighth test) |
| Seeing your friend drive | Tested on two PCs. In the eighth test 0.03 metres off on average, over 271 seconds |
| Riding along in your friend's car, with F6 | Tested on two PCs, for 180 seconds in the eighth test. Getting out between two cars that touch goes wrong |
| The one who joined gets into a car on the host's street, with the normal key | Tested on two PCs, twice in the eighth test, both times a parked police car. Not tried yet: a car with a driver in it |
| The same street: near the host, the one who joined sees the host's cars and people | Tested on two PCs, in three tests. In the eighth the cars were 1.3 metres off on average, the people 0.5. Some cars are missing, and trolleys and small events are still different on each PC |
| The same time of day for both | Works on two PCs |
| Your friend's Steam name above their head, also through walls, and a small box with the connection in the top right corner | Tested on two PCs, the name on both screens, the box on the host's. How they behave in every menu and scene is not tested. An empty file `twoladders-no-names.txt` or `twoladders-no-box.txt` in the `plugins` folder turns them off |
| A log of everything that happens: deaths, cars, fights, screens, 298 kinds of mission actions | Works in the game |
| A clue and an objective can be loaded from saved bytes | Tested on one PC, in two cases. Not sent to a second PC yet |
| A car can be saved, moved and put back | Tested on one PC. Not sent to a second PC yet |

## What does not work yet
- Playing a case together. Each PC still runs its own story and clues.
- Climbing. Ladders worked in the seventh test, up and down. In the eighth the partner could not get on any of 4. He never made a fence jump with the other player in both tests. Both are changed since then, and only tested outside the game.
- Cars, the finer things. Your friend walks to a car and is suddenly inside, and damage is not shared. The same paint on both PCs is new and only tested outside the game.
- Smooth walking. See the table above.
- Scenes, interviews and street cases. Nothing keeps the two games in step there. In the eighth test the same street case began on each PC by itself, a minute and a half apart, and its scene put one player 42 metres away.

## Risks
- **Back up your saves first**, on both PCs. The two-player plugin writes nothing to a save, but the game does.
  They are in `Documents\Rockstar Games\L.A. Noire`.
- The game can crash. The plugins call the game's own functions from outside.
- Only use it with someone you trust. Steam connects the two PCs directly if it can. Valve's page does not say if that
  shows your internet address to the other player.
- The old way to connect keeps your friend's Steam ID in a text file on your PC. Never post that file. The log has no Steam IDs in it.
- `twoladders-events.log` in the `plugins` folder says everything that happened in your game. It has no Steam IDs in it.
- To remove it: quit the game and delete `twoladders.asi` from the `plugins` folder.

## Try it
There is no download. You have to build it yourself.

**Both PCs need**
- L.A. Noire on Steam, build 2675.1. The plugin checks this and does nothing in any other version.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), the 32-bit one, as `dinput8.dll` in the game folder,
  and a folder named `plugins` next to it.
- `Fullscreen:NO` in the game's `settings.ini`. In full screen the game stops when you leave its window, and your friend sees you freeze.
- The same version of the plugin.

**Build it** on Windows with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) unpacked in a folder named `compiler`, from Git Bash:

    sh plugin/build.sh

Then copy `build/together/twoladders.asi` into the game's `plugins` folder.

**Had an older version?** Its files were called `secondbadge`, `lanoiremp` or `partners`. Delete that `.asi`, and rename its `-friend.txt` file to
`twoladders-friend.txt`.

**Play**
1. You have to be friends on Steam. Both start the game with the plugin.
2. Both load the same place, on foot, each with a partner. Stay within 40 metres of each other.
3. The host pauses, picks **Multiplayer** (it was Social Club) and invites the other one. The other one opens the same tab and picks **Join**.
4. After a few seconds a beep means your partner is your friend. The host is the main officer.
5. To end it, pick **Leave** in the same tab before you quit the game.

**If the tab does not work**, the host presses **F8**. The other one opens Steam with Shift+Tab, right-clicks the host in the friends list and picks
**Join Game**. F8 again ends it.

**If that does not work either**, use the old way:
1. Both press F3 once. That makes two text files in the `plugins` folder.
2. Send each other the number in `twoladders-my-id.txt`, privately.
3. Put your friend's number in `twoladders-friend.txt` and save it.
4. The host presses **F3**, the one who joins presses **F4**. The same key again ends it.

| Key | What it does |
|---|---|
| F8 | Let a Steam friend join. F8 again ends it and closes the game to others. The one who joined leaves with F8 too |
| F3 | The old way: start or end as the host, the main officer |
| F4 | The old way: start or end as the partner |
| F5 | Swap the looks, or put them back. Use it before a story scene |
| F6 | Next to your friend's car: ride along, and F6 again gets you out. Without a friend it only repeats a drive of your own, for looking into mistakes |
| F9 | Let the partner go. F9 again goes on |

`twoladders.log` in the `plugins` folder says what happened. More about this test:
[docs/PLAN-second-pc.md](docs/PLAN-second-pc.md).

## What is in here
- [docs/MAP.md](docs/MAP.md): what is inside the game and what multiplayer can use
- [docs/PROBLEMS.md](docs/PROBLEMS.md): crash at the start, spinning camera, how to get free roam, tiny window
- [docs/PLAN-second-pc.md](docs/PLAN-second-pc.md): two PCs that see each other walk
- [docs/PLAN-true-multiplayer.md](docs/PLAN-true-multiplayer.md): one shared world, with the host in charge
- [docs/PLAN-menu.md](docs/PLAN-menu.md): a menu with invites from the Steam friends list, so nobody needs a Steam ID. It works in the game
- [docs/PLAN-partner-plugin.md](docs/PLAN-partner-plugin.md): the first steps, moving the partner on one PC
- [docs/PLAN-cars-and-time.md](docs/PLAN-cars-and-time.md): the same time of day, and cars you both see
- [docs/ORIGIN.md](docs/ORIGIN.md): where every part of this mod comes from
- `plugin/`: the source of the plugins and their tests. `build.sh` lists each plugin and its keys
- `map/`: lists of the game's classes, fields, managers and what it can save
- `tools/`: the scripts that made those lists, and some that look at the running game. None of them change the game

Every plugin is called `twoladders.asi`, so only one can be in the game at a time.

### Remake the map
You need your own copy of the game, build 2675.1, and Python 3.

    python -I tools/class_map.py "<game folder>/LANoire.exe" map/classes.csv
    python -I tools/field_map.py "<game folder>/LANoire.exe" map/classes.csv map/fields.csv map/singletons.csv
    python -I tools/save_map.py "<game folder>/LANoire.exe" map/classes.csv map/save_objects.csv

### Look at the running game
These open the game with read rights only. Load a save first, and never start them while the game is still starting: it can crash
and reset its settings.

    python tools/live.py          check the managers, player and partner
    python tools/watch.py 15      show positions for 15 seconds

## Rules for this repo
- Never put game files in it, and never a Steam ID.
- Mark every finding as read from the file, tested in the game, or theory.

## Licence
[MIT No Attribution](LICENSE). Do what you want with it: use it, change it, share it, sell it. You do not have to ask or name us.
It covers our own code and text. L.A. Noire and everything in it belongs to its owners.

This is a free fan project. It is not sold and takes no donations. It is not made or approved by Rockstar Games or Valve.
