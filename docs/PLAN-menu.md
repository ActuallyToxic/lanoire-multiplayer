# Plan: a multiplayer menu with friend invites

Written 2026-12-30. **Step M1 works in the game: 1 of the 3 times it needs.** The rest is not built. Labels are the same as in [MAP.md](MAP.md): READ, TESTED, THEORY. DOCS means Valve's own page says so.
HEADER means it comes from a public copy of Steam's headers for the exact version this game has.

**What the user wants (Abtrifunyun, 2026-12-30):** nobody should need a Steam ID. A real menu, and invites from your own Steam friends list.
Today one player presses F3, the other F4, and both type an ID into a text file. That is only for testing.

## How it should feel
1. The host opens the menu and picks **Invite a friend**. The list shows friends who have L.A. Noire open now.
2. The friend gets the invite, and says yes.
3. Both are connected. The one who invited is the main officer, the one who joined is the partner. Nobody picks a role or a key.
4. **Leave** ends it. A message says so on both screens.

## What is there already
| Need | What was found | Known by |
|---|---|---|
| Your friends and their names | `SteamFriends009` in the game's `steam_api.dll`: methods 3 count, 4 friend by number, 7 name | HEADER |
| Who has the game open | method 8, `GetFriendGamePlayed`. The game's number is 110800 | HEADER, DOCS |
| A **Join Game** button in Steam's own friends list | method 34, `SetRichPresence` with the key `connect` | HEADER, DOCS |
| Send an invite | method 39, `InviteUserToGame` | HEADER, DOCS |
| Know that a friend said yes | Steam event 337 gives the friend's ID and our text. Works while the game is running | HEADER, DOCS |
| Know that someone wants to connect | Steam event 1202 gives their ID. Method 3 of `SteamNetworking005` lets them in | HEADER, DOCS |
| Is this person a friend? | method 10, `HasFriend` | HEADER |
| A way to listen to those events | The game imports `SteamAPI_RegisterCallback` and uses it for 5 events of its own, one is the Steam overlay | READ |

The header's order fits the game: it calls method 0 (the name) and method 22 with 110800, which the header calls "open the store page" (READ).
It also fits the Steam on Abtrifunyun's PC (READ, 2026-12-30): in `steamclient.dll` the methods 10, 34 and 39 for `SteamFriends009`, and 0, 3 and 4 for
`SteamNetworking005`, take exactly as many bytes as the header says.

The connection does not have to change. `LinkToFriend` in `plugin/friend.cpp` reads the ID from the text file. The ID will come from the invite instead.

## Three ways to show it
| Way | Good | Bad |
|---|---|---|
| **Steam's own friends list** (Shift+Tab) | Nothing to draw. Everyone knows it | Only Join and Invite. Shift+Tab works in this game with V-Patch (TESTED by Abtrifunyun, 2026-12-30) |
| **The game's own menus** | Looks like the game, for mouse and controller. The pause menu has an entry for Social Club (`UIPauseMenu +0x170`, `SocialClubPause`) that could become Multiplayer. It shows on PC (TESTED, seen by Abtrifunyun 2026-12-30). The game has its own yes or no box (`UIYesNo`, `0x15268D0`). Fields and classes are READ, using them is THEORY | Nobody has done it here. Needs reading first |
| **Our own window drawn over the game**, for example with Dear ImGui | A well-known way | Looks like a mod. Has to work in DirectX 9 and 11, and has to take the mouse from the game |

**Choice:** Steam's list first, because it already gets rid of the ID, the text files and F4. Then the game's own pause menu. The drawn window is the fallback.

## Steps
Each one has to pass before the next.

| # | Step | Pass | If it fails |
|---|---|---|---|
| M1 | **Join through Steam.** The host presses one key to open the game to friends. The friend right-clicks them in Steam and picks Join Game | Connected with no ID typed and no text file. The host is the main officer, the friend is the partner. 3 times in a row | Send the invite from the plugin (method 39), then try a Steam lobby |
| M2 | **Read the pause menu.** How an entry gets its text, and what happens when it is picked. Nothing is changed | We know which function to answer | Use the drawn window |
| M3 | **Multiplayer in the pause menu:** Invite a friend, Leave, Looks. The invite comes up in the game's own yes or no box | Both players do everything without a function key | Keep the keys for what does not work |
| M4 | **Clear messages** on screen: waiting, connected, friend left, other version of the plugin | Nobody has to open the log to know what is going on | - |

### M1 in the game, 2026-12-30: worked on the first try
The host pressed F8 at 15:03:45. The friend picked Join Game in Steam, and Steam reported them at 15:20:17. 5 seconds later both games heard each other, and at 15:20:25 they
walked together. No ID typed, no text file (TESTED). The friend ended it at 15:33:29, and the host's game ended it by itself. Still to do: 2 more times, and joining again after leaving.

### M1 as built
In `build/together`, source `plugin/party.cpp` (who may join, and when) and `plugin/invite.cpp` (the calls to Steam). Tests: `plugin/test_party.cpp`.
- **F8** opens the game to friends. Steam then shows Join Game on the host. F8 again closes it, and ends it for both.
- The friend presses no key. They are the partner, the host is the main officer.
- When the friend leaves, the host stays open, so they can join again. Join Game is hidden while two play.
- Nothing from the friend for 30 seconds, as after a crash: Join Game comes back.
- No answer from the host for a minute: the friend stops trying, and the log says why.
- A host that is open keeps running when they leave the window. Else it would not notice the friend.

**Test in the game, alone:** press F8, wait half a minute, F8 again. The game goes on, and the log does not say that Steam refused the button. Any Steam friend who is online can
look if your name has Join Game in between. You cannot see it on yourself.
**Test with two:** the table above, M1. Both need this version.

## Rules
- Only Steam friends can join. Everyone else is ignored, as now.
- Nothing connects directly before the host has let that friend in. A direct connection may show your internet address, see [PLAN-second-pc.md](PLAN-second-pc.md).
- The text that goes with the invite holds the plugin's version. If the versions differ, the one who joins is told and nothing starts.
- No Steam ID in the log or on GitHub.
- The text file and F3 and F4 stay as a second way until M3 passes.

## Not known yet
- If Steam shows Join Game for this old game. It should (DOCS), but nobody has tried it here.
- If you can press Join Game while your own game is still closed. Steam would start it with our text on the command line (DOCS), but the game starts through its
  own launcher first. So for now both start the game first.
- What happens in the game when the pause menu's Social Club tab is chosen, and if another action can take its place.

## Known since
- Opening the pause menu does not stop our plugin (TESTED on one PC, 2026-12-30: paused for about 10 seconds with F3 on, and the log shows no stop).

## Who does it (proposal, not agreed yet)
Abtrifunyun does this plan. It touches `plugin/friend.cpp`, `plugin/together_main.cpp` and a new file. ActuallyToxic keeps the bodies.

## Sources
- https://partner.steamgames.com/doc/api/ISteamFriends
- https://partner.steamgames.com/doc/api/ISteamNetworking
- https://github.com/SteamRE/open-steamworks (`ISteamFriends009.h`, `FriendsCommon.h`, `NetworkingCommon.h`)
Read 2026-12-30.
