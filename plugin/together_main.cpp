// Test D for L.A. Noire build 2675.1: two PCs, both walk, live.
// F3 you are the host, the main officer. F4 you are the guest, the partner. F3 or F4 again ends it.
// F5 swaps the looks or puts them back. F9 lets the partner go, F9 again goes on.
// It sends your own spot 20 times a second, only to the Steam ID in lanoiremp-friend.txt. The log never has an ID in it.
#include "attach.h"
#include "focus.h"
#include "friend.h"
#include "support.h"
#include "together.h"
#include "watch.h"

static void(__cdecl* g_steam)();
static Game g_game;
static Legs g_legs;
static Looks g_looks;
static Together g_both;
static Focus g_focus;
static bool g_can_stay;
static volatile LONG g_away;

static bool InFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}
static void Frame() {
    static const int kKeys[4] = {VK_F3, VK_F4, VK_F5, VK_F9};
    static bool was[4];
    bool front = InFront(), hit[4];
    for (int i = 0; i < 4; i++) {
        bool down = front && (GetAsyncKeyState(kKeys[i]) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000);   // not Alt+F4
        hit[i] = down && !was[i];
        was[i] = down;
    }
    DWORD now = GetTickCount();
    int keys = (hit[0] || hit[1] ? KEY_END : 0) | (hit[2] ? KEY_LOOKS : 0) | (hit[3] ? KEY_HANDS : 0);
    if (!g_both.role && (hit[0] || hit[1])) {
        Link l;
        if (const char* no = LinkToFriend(&l)) { Log("Not started, %s", no); return; }
        g_both.Start(hit[0] ? HOST : GUEST, l, g_game, g_legs, g_looks, now);
        MessageBeep(MB_OK);
        keys = 0;
    }
    g_both.Frame(now, keys, front, (DWORD)g_away);
    if (const char* say = g_can_stay ? Stay(g_focus, g_both.role != NOBODY, front) : 0) Log("%s", say);
}
extern "C" __attribute__((force_align_arg_pointer)) void __cdecl SteamHook() {
    g_steam();
    Frame();
}

void Start() {
    Log("---- two PC test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) { Log("Not build 2675.1. Doing nothing."); return; }
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || !SteamFound() || !FindGame(&g_game, &g_legs, &g_looks)) { Log("The game or its Steam file was not as expected. Doing nothing."); return; }
    g_can_stay = FindFocus((DWORD)GetModuleHandleW(0) - 0x400000, &g_focus);
    if (!g_can_stay) Log("The game stops when you leave its window, so stay in it");
    g_steam = (void(__cdecl*)()) * slot;
    if (!TakeHold() || !SwapOne(slot, (void*)SteamHook)) { Log("Could not swap the entry. Doing nothing."); return; }
    Log("Ready. F3: you are the host, the main officer. F4: you are the guest, the partner. The same key again ends it. F5 looks, F9 lets the partner go.");
    // This thread only looks which window is in front, so the log can say if a stop was an alt-tab.
    for (DWORD last = GetTickCount();;) {
        Sleep(100);
        DWORD now = GetTickCount();
        if (!InFront()) InterlockedExchangeAdd(&g_away, (LONG)(now - last));
        last = now;
    }
}
