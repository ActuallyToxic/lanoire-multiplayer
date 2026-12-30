// Watch-only plugin for L.A. Noire build 2675.1. It moves nothing in the game.
// It writes secondbadge.log next to itself: how often the game calls three outside functions, on which thread,
// and whether the player and partner pointers are good.
#include "place.h"
#include "support.h"
#include "watch.h"

static const DWORD kBase = 0x400000;
static const char* const kImports[3][2] = {
    {"steam_api.dll", "SteamAPI_RunCallbacks"},
    {"USER32.dll", "PeekMessageA"},
    {"fmod_event.dll", "?update@EventSystem@FMOD@@QAG?AW4FMOD_RESULT@@XZ"},
};
static const DWORD kManager = 0x1526508;                            // PlayableCharacterManager
static const DWORD kActorInstance = 0x112682C;                      // its method table

void Start() {
    Log("---- watch-only plugin loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) {
        Log("Not build 2675.1. Doing nothing.");
        return;
    }
    const DWORD slide = (DWORD)GetModuleHandleW(0) - kBase;
    void** slots[3];
    void* want[3];
    for (int i = 0; i < 3; i++) {
        slots[i] = FindImport(GetModuleHandleW(0), kImports[i][0], kImports[i][1]);
        if (!slots[i]) {
            Log("%s was not as expected. Doing nothing.", kImports[i][1]);
            return;
        }
        want[i] = *slots[i];
    }
    if (!SwapMethods(slots, want)) {
        Log("Could not swap the entries. Doing nothing.");
        return;
    }
    Log("Version 2. Build is right. Watching Steam callbacks, Windows messages, sound update.");
    LONG last[3] = {};
    DWORD then = GetTickCount();
    for (int row = 0; row < 720; row++) {  // 2 hours, then the log stops growing
        Sleep(10000);
        DWORD now = GetTickCount();
        double s = (now - then) / 1000.0;
        then = now;
        double rate[3];
        for (int i = 0; i < 3; i++) {
            LONG c = g_calls[i];
            rate[i] = (c - last[i]) / s;
            last[i] = c;
        }
        DWORD m = Read(kManager + slide);
        bool pl = m && Read(Read(m + 0x10)) == kActorInstance + slide;
        bool pa = m && Read(Read(m + 0x14)) == kActorInstance + slide;
        Log("per second %.1f %.1f %.1f | threads %ld %ld %ld | thread changes %ld %ld %ld | player %s partner %s",
            rate[0], rate[1], rate[2], g_tid[0], g_tid[1], g_tid[2], g_switch[0], g_switch[1], g_switch[2],
            pl ? "yes" : "no", pa ? "yes" : "no");
    }
}
