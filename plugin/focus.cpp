#include "focus.h"
#include "place.h"
#include <string.h>

static const DWORD kNow = 0x14, kBefore = 0x18, kStateA = 0x1C, kStateB = 0x64, kStateSize = 0x48;
static const DWORD kMoves = 0x28, kFullscreen = 0x10;
static const BYTE kGiven = 2;

bool FindFocus(DWORD slide, Focus* f) {
    *f = {0x1394598 + slide, 0x15269A4 + slide, 0x152657C + slide, 0x1238988 + slide, 0x123899C + slide};
    const BYTE* code = (const BYTE*)(0x9F1B52 + slide);
    return code[0] == 0xF6 && code[1] == 0x05 && !memcmp(code + 2, &f->option, 4) && code[6] == kGiven;
}

bool KeepRunning(const Focus& f, bool on) {
    static bool ours;
    volatile BYTE* option = (volatile BYTE*)f.option;
    if (on && !(*option & kGiven)) {
        *option |= kGiven;
        ours = true;
    } else if (!on && ours) {
        *option &= (BYTE)~kGiven;
        ours = false;
    }
    return *option & kGiven;
}

bool IsFullscreen(const Focus& f) {
    DWORD w = Read(f.window_ptr);
    return w && (BYTE)Read(w + kFullscreen);
}

static void Release(BYTE* state, bool mouse) {
    if (!mouse) memset(state, 0, 32);
    else memset(state, 0, 4), memset(state + kMoves, 0, 12);
}

int LetGoOfKeys(const Focus& f, bool away) {
    static bool released;
    DWORD list = Read(f.devices_ptr), first = list ? Read(list) : 0, end = list ? Read(list + 4) : 0;
    int found = 0;
    if (first && end >= first && end - first <= 64 * 4)
        for (DWORD a = first; a < end; a += 4) {
            DWORD d = Read(a), table = d ? Read(d) : 0;
            if (!table || (table != f.keyboard_vtable && table != f.mouse_vtable)) continue;
            DWORD now = Read(d + kNow), before = Read(d + kBefore);
            if (now == before || (now != d + kStateA && now != d + kStateB) || (before != d + kStateA && before != d + kStateB)) continue;
            found++;
            if (!away) continue;
            if (released) Release((BYTE*)before, table == f.mouse_vtable);
            else memcpy((void*)before, (void*)now, kStateSize);
            Release((BYTE*)now, table == f.mouse_vtable);
        }
    released = away;
    return found;
}

const char* Stay(const Focus& f, bool connected, bool front) {
    static bool was_connected, was_away;
    const char* say = 0;
    if (connected != was_connected) {
        was_connected = connected;
        bool on = KeepRunning(f, connected);
        if (connected && !on) say = "The game stops when you leave its window, so stay in it";
        else if (connected && IsFullscreen(f)) say = "Fullscreen is on, so the game still stops when you leave it. Set Fullscreen:NO in settings.ini";
        else if (connected && LetGoOfKeys(f, false) != 2) say = "The game keeps running when you leave its window, but a held key may stay down";
        else if (connected) say = "The game keeps running when you leave its window";
    }
    bool away = connected && !front;
    if (away || was_away) LetGoOfKeys(f, away);
    was_away = away;
    return say;
}
