#include "friend.h"
#include "name.h"
#include <string.h>
#include <wchar.h>

typedef void*(__cdecl* GetFn)();
static GetFn g_get_net, g_get_user;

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
bool SteamFound() {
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
    return g_get_net && g_get_user && net5 && user16;
}
