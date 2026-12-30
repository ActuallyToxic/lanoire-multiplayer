// Test B for L.A. Noire build 2675.1. F3 says hello to one friend through Steam, F3 again ends it. It changes nothing in the game:
// no person, no car, no save. It sends 28 bytes 20 times a second, only to the Steam ID in secondbadge-friend.txt.
// secondbadge-my-id.txt gets this PC's own ID, to give to that friend. The log never has an ID in it.
#include "focus.h"
#include "friend.h"
#include "hello.h"
#include "name.h"
#include "support.h"
#include "watch.h"

static void(__cdecl* g_steam)();
static Hello g_hello;
static Focus g_focus;
static bool g_can_stay;

static void Key(DWORD now) {
    if (g_hello.on) { g_hello.Stop(now); MessageBeep(MB_ICONEXCLAMATION); return; }
    Link l;
    if (const char* no = LinkToFriend(&l)) { Log("F3: %s", no); return; }
    g_hello.Start(l, now, Log);
    MessageBeep(MB_OK);
}
static void Away(bool away, DWORD now) {
    static bool was;
    static DWORD left, then, worst;
    if (away && !was) left = then = now, worst = 0, Log("You left the game's window");
    if (away || was) {
        if (now - then > worst) worst = now - then;
        then = now;
    }
    if (was && !away) Log("You are back after %.1f s. Longest time the game stood still: %.1f s", (now - left) / 1000.0, worst / 1000.0);
    was = away;
}
extern "C" __attribute__((force_align_arg_pointer)) void __cdecl SteamHook() {
    g_steam();
    static bool was;
    DWORD pid = 0, now = GetTickCount();
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool down = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F3) & 0x8000), hit = down && !was;
    was = down;
    if (hit) Key(now);
    g_hello.Frame(now);
    bool front = pid == GetCurrentProcessId();
    Away(g_hello.on && !front, now);
    if (const char* say = g_can_stay ? Stay(g_focus, g_hello.on, front) : 0) Log("%s", say);
}

void Start() {
    Log("---- hello test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) { Log("Not build 2675.1. Doing nothing."); return; }
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || !SteamFound()) { Log("The game's Steam file was not as expected. Doing nothing."); return; }
    g_can_stay = FindFocus((DWORD)GetModuleHandleW(0) - 0x400000, &g_focus);
    if (!g_can_stay) Log("The game stops when you leave its window, so stay in it");
    g_steam = (void(__cdecl*)()) * slot;
    if (!SwapOne(slot, (void*)SteamHook)) { Log("Could not swap the entry. Doing nothing."); return; }
    Log("Ready. F3 says hello to the friend in " MOD "-friend.txt, F3 again ends it. It works in menus too.");
}
