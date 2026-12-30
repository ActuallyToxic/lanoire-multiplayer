// The connection to one friend, through the Steam part the game already loaded (SteamNetworking005).
// Kept in one file so something else can replace it. It never accepts or answers anyone but that friend.
#pragma once
#include <windows.h>

typedef unsigned long long SteamId;

struct Link {
    void* net;             // Steam's networking object
    SteamId with;          // the friend
    DWORD strangers;       // messages from anyone else, thrown away
};
struct LinkState { bool open, trying, relay; int error; };

bool GoodId(SteamId id);                           // looks like a normal person's Steam ID
SteamId IdIn(const char* text);                    // the first 17-digit number that is one, or 0
SteamId MyId(void* steam_user);                    // this PC's own ID, or 0
bool Send(const Link& l, const void* data, int size, bool wait);   // wait: keep it until the connection is up. Else it may be dropped
int Receive(Link* l, void* to, int room);          // bytes from the friend, 0: nothing left
LinkState StateOf(const Link& l);
void Close(const Link& l);
void LetIn(const Link& l);                         // answers yes to the friend, when Steam says they want to connect
const char* ErrorName(int error);
