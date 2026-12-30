#pragma once
#include "invite.h"
#include "together.h"

enum { KEY_OPEN = 8 };

struct Party {
    Together both;
    Invites* steam;
    bool open;
    void Begin(const Game& g, const Legs& legs, const Looks& looks);
    void Direct(Role r, const Link& l, DWORD now);
    void Frame(DWORD now, int keys, bool front, DWORD away);
    bool Busy() const { return open || next || both.role; }
private:
    int Toggle();
    void TakeJoin(DWORD now);
    void TakeKnocks(DWORD now);
    bool Over(DWORD now);
    bool Silent(DWORD now) const;
    Game game;
    Legs legs;
    Looks looks;
    bool by_steam, shown, ending, told_full, told_stranger;
    SteamId with, next, last;
    Role next_role;
    DWORD gone, ended;
};
