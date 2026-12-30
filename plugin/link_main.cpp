// Test B for L.A. Noire build 2675.1. F3 says hello to one friend through Steam, F3 again ends it. It changes nothing in the game:
// no person, no car, no save. It sends 28 bytes 20 times a second, only to the Steam ID in lanoiremp-friend.txt.
// lanoiremp-my-id.txt gets this PC's own ID, to give to that friend. The log never has an ID in it.
#include "focus.h"
#include "hello.h"
#include "support.h"
#include "watch.h"
#include <string.h>
#include <wchar.h>

static void(__cdecl* g_steam)();
typedef void*(__cdecl* GetFn)();
static GetFn g_get_net, g_get_user;
static Hello g_hello;
static Focus g_focus;
static bool g_can_stay;

static bool PathOf(const wchar_t* name, wchar_t* out) {
    HMODULE me;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&PathOf, &me)) return false;
    DWORD n = GetModuleFileNameW(me, out, MAX_PATH);
    wchar_t* cut = wcsrchr(out, L'\\');
    if (!n || n >= MAX_PATH || !cut || cut - out > MAX_PATH - 40) return false;
    wcscpy(cut + 1, name);
    return true;
}
static void WriteNew(const wchar_t* path, const char* text) {   // never touches a file that is already there
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD w;
    WriteFile(f, text, lstrlenA(text), &w, 0);
    CloseHandle(f);
}
static SteamId Friend() {
    wchar_t path[MAX_PATH];
    char text[2048] = "";
    if (!PathOf(L"lanoiremp-friend.txt", path)) return 0;
    WriteNew(path, "Put your friend's Steam ID on the next line: 17 digits, it starts with 7656. Then save this file.\r\n\r\n");
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return 0;
    DWORD n = 0;
    if (!ReadFile(f, text, sizeof text - 1, &n, 0)) n = 0;
    text[n] = 0;
    CloseHandle(f);
    return IdIn(text);
}
static void GiveMyId(SteamId me) {
    wchar_t path[MAX_PATH];
    char t[24];
    int i = sizeof t - 1;
    t[i] = 0;
    for (; me; me /= 10) t[--i] = '0' + me % 10;
    if (PathOf(L"lanoiremp-my-id.txt", path)) WriteNew(path, t + i);
}

static void Key(DWORD now) {
    if (g_hello.on) { if (g_can_stay) KeepRunning(g_focus, false); g_hello.Stop(now); MessageBeep(MB_ICONEXCLAMATION); return; }
    SteamId me = MyId(g_get_user()), with = Friend();
    void* net = g_get_net();
    if (!net || !me) { Log("F3: Steam is not ready"); return; }
    GiveMyId(me);
    if (!with) { Log("F3: no friend yet. Put their Steam ID in lanoiremp-friend.txt, next to this log, and press F3 again. Yours is in lanoiremp-my-id.txt"); return; }
    if (with == me) { Log("F3: lanoiremp-friend.txt has your own Steam ID in it. It needs your friend's"); return; }
    Link l = {net, with, 0};
    g_hello.Start(l, now, Log);
    if (g_can_stay && KeepRunning(g_focus, true)) {
        Log(IsFullscreen(g_focus) ? "Fullscreen is on, so the game still stops when you leave it. Set Fullscreen:NO in settings.ini"
                                  : "The game keeps running when you leave its window");
        if (LetGoOfKeys(g_focus, false) != 2) Log("Keyboard and mouse not found, a held key may stay down when you leave");
    } else Log("The game stops when you leave its window, so stay in it");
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
    if (away || was) LetGoOfKeys(g_focus, away);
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
    if (g_can_stay) Away(g_hello.on && pid != GetCurrentProcessId(), now);
}

void Start() {
    Log("---- hello test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) { Log("Not build 2675.1. Doing nothing."); return; }
    HMODULE steam = GetModuleHandleA("steam_api.dll");
    g_get_net = steam ? (GetFn)(void*)GetProcAddress(steam, "SteamNetworking") : 0;
    g_get_user = steam ? (GetFn)(void*)GetProcAddress(steam, "SteamUser") : 0;
    // The method order is only known for these two versions, so look for their names in the file.
    bool net5 = false, user16 = false;
    if (steam) {
        BYTE* b = (BYTE*)steam;
        DWORD size = ((IMAGE_NT_HEADERS32*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew))->OptionalHeader.SizeOfImage;
        for (DWORD a = 0; a < size;) {
            MEMORY_BASIC_INFORMATION m;
            if (!VirtualQuery(b + a, &m, sizeof m)) break;
            DWORD end = (DWORD)((BYTE*)m.BaseAddress - b + m.RegionSize);
            if (end > size) end = size;
            if (m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
                for (; a + 19 <= end; a++) {
                    if (b[a] != 'S') continue;
                    net5 |= !memcmp(b + a, "SteamNetworking005", 19);
                    user16 |= !memcmp(b + a, "SteamUser016", 13);
                }
            a = end;
        }
    }
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || !g_get_net || !g_get_user || !net5 || !user16) { Log("The game's Steam file was not as expected. Doing nothing."); return; }
    g_can_stay = FindFocus((DWORD)GetModuleHandleW(0) - 0x400000, &g_focus);
    g_steam = (void(__cdecl*)()) * slot;
    if (!SwapOne(slot, (void*)SteamHook)) { Log("Could not swap the entry. Doing nothing."); return; }
    Log("Ready. F3 says hello to the friend in lanoiremp-friend.txt, F3 again ends it. It works in menus too.");
}
