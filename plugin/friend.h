// Who to connect to: the Steam part the game loaded, and the two small text files with Steam IDs next to the plugin.
#pragma once
#include "link.h"

bool SteamFound();                  // the game's Steam file is there, in the version we know. Call once, at the start
const char* LinkToFriend(Link* l);  // 0 when ready, else what to do about it. Makes the text files if they are missing
