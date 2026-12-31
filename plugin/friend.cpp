#include "friend.h"
#include "name.h"
#include "lobby.h"
#include <string.h>
#include <wchar.h>

typedef void*(__cdecl* GetFn)();
static GetFn g_get_net, g_get_user, g_get_friends;
static RegisterFn g_register;
static GetFn g_get_lobbies;
static ResultFn g_result;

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
    if (!PathOf(L"" MOD "-friend.txt", path)) return 0;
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
    if (PathOf(L"" MOD "-my-id.txt", path)) WriteNew(path, t + i);
}

const char* LinkToFriend(Link* l) {
    SteamId me = MyId(g_get_user()), with = Friend();
    void* net = g_get_net();
    if (!net || !me) return "Steam is not ready";
    GiveMyId(me);
    if (!with) return "no friend yet. Put their Steam ID in " MOD "-friend.txt, next to this log, and press the key again. Yours is in " MOD "-my-id.txt";
    if (with == me) return MOD "-friend.txt has your own Steam ID in it. It needs your friend's";
    *l = {net, with, 0};
    return 0;
}
void AskForLobby() {
    void* lobbies = g_get_lobbies && g_result ? g_get_lobbies() : 0;
    if (lobbies) TryLobby(lobbies, g_result);
}
bool FriendsKnown() { return g_get_friends && g_register; }
bool ListenForFriends(Invites* i) {
    void *friends = g_get_friends(), *net = g_get_net();
    if (!friends || !net || !MyId(g_get_user())) return false;
    Listen(i, friends, net, g_register);
    return true;
}
bool SteamFound() {
    HMODULE steam = GetModuleHandleA("steam_api.dll");
    if (!steam) return false;
    g_get_net = (GetFn)(void*)GetProcAddress(steam, "SteamNetworking");
    g_get_user = (GetFn)(void*)GetProcAddress(steam, "SteamUser");
    // The method order is only known for these versions, so look for their names in the file.
    static const char* const kNames[4] = {"SteamNetworking005", "SteamUser016", "SteamFriends009", "SteamMatchMaking008"};
    bool has[4] = {};
    BYTE* b = (BYTE*)steam;
    DWORD size = ((IMAGE_NT_HEADERS32*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew))->OptionalHeader.SizeOfImage;
    for (DWORD a = 0; a < size;) {
        MEMORY_BASIC_INFORMATION m;
        if (!VirtualQuery(b + a, &m, sizeof m)) break;
        DWORD end = (DWORD)((BYTE*)m.BaseAddress - b + m.RegionSize);
        if (end > size) end = size;
        if (m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
            for (; a + 20 <= end; a++) {
                if (b[a] != 'S') continue;
                for (int k = 0; k < 4; k++) has[k] |= !memcmp(b + a, kNames[k], strlen(kNames[k]) + 1);
            }
        a = end;
    }
    if (has[2]) {
        g_get_friends = (GetFn)(void*)GetProcAddress(steam, "SteamFriends");
        g_register = (RegisterFn)(void*)GetProcAddress(steam, "SteamAPI_RegisterCallback");
    }
    if (has[3]) {
        g_get_lobbies = (GetFn)(void*)GetProcAddress(steam, "SteamMatchmaking");
        g_result = (ResultFn)(void*)GetProcAddress(steam, "SteamAPI_RegisterCallResult");
    }
    return g_get_net && g_get_user && has[0] && has[1];
}
