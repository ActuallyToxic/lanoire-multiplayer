#pragma once
#include "link.h"

const int kJoinVersion = 1;

struct Invites;
struct SteamEvent {
    void** table;
    BYTE flags;
    int number;
    Invites* to;
};
typedef void(__cdecl* RegisterFn)(SteamEvent* e, int number);

struct Invites {
    void *friends, *net;
    SteamEvent join, knock;
    SteamId joins, knocks[8];
    int knock_count;
    char text[64];
};

void Listen(Invites* i, void* friends, void* net, RegisterFn reg);
bool IsFriend(const Invites& i, SteamId who);
bool ShowJoin(const Invites& i, bool show);
int JoinVersion(const char* text);
