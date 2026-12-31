#pragma once
#include "party.h"
#include "tag.h"

enum { DARK, WAIT, GOOD, WEAK, GONE };
struct NameColour { float c[3]; };
const int kNameColours = 12;
NameColour ColourOf(DWORD theirs, DWORD mine, bool they_are_guest);

struct Status {
    void Look(Party& p, DWORD player, bool paused, DWORD now, Lines* out);
    const wchar_t* Name(const Party& p, DWORD now);
    NameColour colour;
private:
    wchar_t name[kNameSize];
    SteamId who;
    DWORD asked, counted;
    int friends, open;
};
DWORD QuietFor(const Party& p, DWORD now);
int NewsText(const Party& p, DWORD now, DWORD most, wchar_t* out, int room);
