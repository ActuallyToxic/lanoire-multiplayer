// Test B for L.A. Noire build 2675.1. F3 says hello to one friend through Steam, F3 again ends it. It changes nothing in the game:
// no person, no car, no save. It sends 28 bytes 20 times a second, only to the Steam ID in lanoiremp-friend.txt.
// lanoiremp-my-id.txt gets this PC's own ID, to give to that friend. The log never has an ID in it.
#include "friend.h"
#include "hello.h"
#include "support.h"
#include "watch.h"

static void(__cdecl* g_steam)();
static Hello g_hello;

static void Key(DWORD now) {
    if (g_hello.on) { g_hello.Stop(now); MessageBeep(MB_ICONEXCLAMATION); return; }
    Link l;
    if (const char* no = LinkToFriend(&l)) { Log("F3: %s", no); return; }
    g_hello.Start(l, now, Log);
    MessageBeep(MB_OK);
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
}

void Start() {
    Log("---- hello test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) { Log("Not build 2675.1. Doing nothing."); return; }
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || !SteamFound()) { Log("The game's Steam file was not as expected. Doing nothing."); return; }
    g_steam = (void(__cdecl*)()) * slot;
    if (!SwapOne(slot, (void*)SteamHook)) { Log("Could not swap the entry. Doing nothing."); return; }
    Log("Ready. F3 says hello to the friend in lanoiremp-friend.txt, F3 again ends it. It works in menus too.");
}
