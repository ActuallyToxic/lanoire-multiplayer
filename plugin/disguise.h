// Swaps how you and the partner look, watches that it stays, and swaps back.
#pragma once
#include "look.h"

struct Disguise {
    Swap swap;
    bool On() const { return swap.actor[0] != 0; }
    const char* Put(const Looks& g, DWORD player, DWORD partner, DWORD now);   // 0 when it worked, else the reason
    void Off(const Looks& g, const char* why, bool there, DWORD player, DWORD partner);
    void Watch(const Looks& g, bool there, DWORD player, DWORD partner, DWORD now);   // once a frame while on
private:
    DWORD said, wait;
    bool was;
};
