# Where The Two Ladders comes from

Written 2026-12-30. This is our own work. The commits in this repo show it step by step, from the first map of the game to two PCs walking together.

**Nobody earns anything with it.** It is not sold and takes no donations. It is a fun project to make an old game better for friends, free for everyone.

## Where each part comes from
| Part | Source |
|---|---|
| Addresses, classes and fields of the game | Read from our own copies of `LANoire.exe` with the scripts in `tools/`. Anyone with the game can run them and get the same lists |
| Walking, placing and changing the look of the partner | The game's own functions, found by reading the program and tested in the game |
| Saving and loading cars, clues and objectives | The game's own save code, found the same way |
| Connecting two PCs | Steam, through the file the game already has. The order of its functions is from public Steam headers (open-steamworks, SteamworksSDK by rlabrecque, Proton), the rest from Valve's own pages |
| All code in `plugin/` and `tools/` | Written for this repo, with help from Claude. No code from another mod is in it |

Read for ideas only, no code taken: V-Patch (how a plugin loads), Seamless Co-op and Skyrim Together (how players share a world).
Three source files of V-Patch were read on 2026-12-29. Its licence is CC BY-NC 4.0, so its code may not go in here. Compared on 2026-12-30: all 18 of its
source files against ours, and no line of 22 characters or more is the same.

## Other multiplayer projects for this game
There is another one, Noire Multiplayer. We found it on 2026-12-30, after our first run with two PCs. Only its public web pages were read, to make sure that
ours is different. Its program was not downloaded, run or taken apart, and nothing from it is used here.
Abtrifunyun had never heard of it before that day, and says that neither of us ever used its program or code.
On ActuallyToxic's side a web search on 2026-12-29, before the first line of code, found no multiplayer mod for this game, only wishes for one. The notes and
work records of that side do not mention the other project before this page did. ActuallyToxic says they never used it (2026-12-30).

Our files were called `lanoiremp` until that day, short for "L.A. Noire multiplayer". The other project has the same word in its server settings, so ours were
called `secondbadge` from then on, after the name this mod had, Second Badge. That way nobody mixes them up. Later on 2026-12-30 the mod was renamed to The Two Ladders,
and its files are now called `twoladders`.

| | This mod | That project, by its own pages |
|---|---|---|
| Made for | Two friends playing the story together | Servers with many players, who write their own roleplay |
| World | The host's own game, shared through the game's save code | Its own server program |
| Second player | Takes the place of the partner the game already has | Adds new people to the city |
| Joining | One Steam friend, no server | A server list in its own launcher |
| Code | Open | Not public |

## Rules, so it stays this way
- Do not download, run or take apart the other project's program. Do not copy its text, pictures or names.
- Write down where a finding comes from, as in [MAP.md](MAP.md).
- No code from other mods, unless its licence allows it and it is named here.
- Never use Rockstar's logos, art or music. This is a fan project, not made or approved by Rockstar Games.
