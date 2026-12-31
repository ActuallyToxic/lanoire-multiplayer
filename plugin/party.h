#pragma once
#include "invite.h"
#include "together.h"

enum { KEY_OPEN = 8 };
enum Act { ACT_NONE, ACT_OPEN, ACT_INVITE, ACT_JOIN, ACT_END, ACT_LOOKS };
enum Stage { ALONE, WAITING, JOINING, PLAYING };
enum News { NEWS_NONE, NEWS_LEFT, NEWS_LOST, NEWS_SHUT, NEWS_VERSION };

struct Party {
    Together both;
    Invites* steam;
    bool open;
    int news;
    SteamId news_who;
    DWORD news_at, time;
    void Begin(const Game& g, const Legs& legs, const Looks& looks);
    void Direct(Role r, const Link& l, DWORD now);
    void Frame(DWORD now, int keys, bool front, DWORD away);
    bool Busy() const { return open || next || both.role; }
    Stage Now() const { return next ? JOINING : both.role ? both.hello.heard ? PLAYING : JOINING : open ? WAITING : ALONE; }
    SteamId Friend() const { return next ? next : both.role ? with : 0; }
    bool Ask(int act, SteamId who);
private:
    int Toggle();
    void TakeJoin(DWORD now);
    void TakeKnocks(DWORD now);
    bool Over(DWORD now);
    void Tell(int what, SteamId who, DWORD now);
    bool Silent(DWORD now) const;
    Game game;
    Legs legs;
    Looks looks;
    bool by_steam, shown, ending, told_full, told_stranger;
    SteamId with, next, last;
    Role next_role;
    DWORD gone, ended;
    int asked;
};
