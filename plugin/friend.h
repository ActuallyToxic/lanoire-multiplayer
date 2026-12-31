// Who to connect to: the Steam part the game loaded, and the two small text files with Steam IDs next to the plugin.
#pragma once
#include "invite.h"

bool SteamFound();                  // the game's Steam file is there, in the version we know. Call once, at the start
const char* LinkToFriend(Link* l);  // 0 when ready, else what to do about it. Makes the text files if they are missing
bool ListenForFriends(Invites* i);  // for joining through Steam. false: not ready yet. Call it on the game's own thread, until it is true
void AskForLobby();
bool FriendsKnown();                // the friends list is the version we know, so that can work
