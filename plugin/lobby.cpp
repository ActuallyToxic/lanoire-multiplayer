#include "lobby.h"
#include "support.h"
#include <string.h>

#define METHOD(object, n, type) ((type)(*(void***)(object))[n])
typedef unsigned long long(__attribute__((thiscall)) * MakeFn)(void*, int, int);
typedef void(__attribute__((thiscall)) * LeaveFn)(void*, SteamId);

static const int kMade = 513;
static void* g_lobbies;
static bool g_done;

static void Made(const void* data, bool failed) {
    if (g_done) return;
    g_done = true;
    int result = 0;
    SteamId lobby = 0;
    if (!failed && data) {
        memcpy(&result, data, 4);
        memcpy(&lobby, (const char*)data + 8, 8);
    }
    if (result == 1 && lobby) {
        METHOD(g_lobbies, 14, LeaveFn)(g_lobbies, lobby);
        Log("Steam lobbies work for this game");
    } else Log("Steam lobbies do not work for this game yet, Steam says %d%s", result, result == 15 ? ", access denied" : failed ? ", no answer" : "");
}
static void __attribute__((thiscall, force_align_arg_pointer)) RunResult(SteamEvent*, const void* data, bool failed, unsigned long long) { Made(data, failed); }
static void __attribute__((thiscall, force_align_arg_pointer)) Run(SteamEvent*, const void* data) { Made(data, false); }
static int __attribute__((thiscall)) SizeOf(SteamEvent*) { return 16; }
static void* g_table[3] = {(void*)&RunResult, (void*)&Run, (void*)&SizeOf};

void TryLobby(void* lobbies, ResultFn wait) {
    static SteamEvent made;
    g_lobbies = lobbies;
    g_done = false;
    made = {g_table, 0, kMade, 0};
    unsigned long long call = METHOD(lobbies, 12, MakeFn)(lobbies, 0, 2);
    if (call) wait(&made, call);
    else Log("Steam lobbies: Steam did not take the question");
}
