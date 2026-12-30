#include "car.h"
#include "support.h"
#include "watch.h"
#include <string.h>

static const DWORD kBase = 0x400000;
static Game g_game;
static Cars g_cars;
static void(__cdecl* g_steam)();

static bool InFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

static void Frame() {
    static bool was;
    static DWORD then;
    DWORD now = GetTickCount(), ms = now - then;
    then = now;
    bool front = InFront(), down = front && (GetAsyncKeyState(VK_F6) & 0x8000), hit = down && !was;
    was = down;
    if (!hit && !CarTestRunning()) return;
    DWORD player = PlayerOnFoot(g_game);
    if (hit) {
        const char* no = StartCarTest(g_cars, player, Log);
        if (no) Log("F6: %s", no);
        return;
    }
    if (front && player) StepCarTest(g_cars, ms > 100 ? 100 : ms, Log);
}

extern "C" __attribute__((force_align_arg_pointer)) void __cdecl SteamHook() {
    g_steam();
    Frame();
}

struct Code { DWORD at; BYTE start[9]; };
static const Code kCode[] = {
    {0xB44470, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x4C}},
    {0x95C7C0, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68}},
    {0x95C970, {0x51, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x10, 0x8B, 0x8D}},
    {0x95BC60, {0x51, 0x56, 0x8B, 0xF1, 0x8D, 0x86, 0x50, 0x01, 0x00}},
    {0x95BCA0, {0x51, 0x56, 0x57, 0x8B, 0xF9, 0x8D, 0xB7, 0x50, 0x01}},
};

void Start() {
    Log("---- car test plugin loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) {
        Log("Not build 2675.1. Doing nothing.");
        return;
    }
    DWORD s = (DWORD)GetModuleHandleW(0) - kBase;
    bool same = Read(0x11E400C + 16 + s) == 0x95BC60 + s && Read(0x11E400C + 20 + s) == 0x95BCA0 + s &&
                Read(0x11AF5CC + 4 + s) == 0xD0B1B0 + s && Read(0x11AF5CC + 8 + s) == 0xD0B210 + s;
    for (const Code& c : kCode) same = same && !memcmp((void*)(c.at + s), c.start, sizeof c.start);
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!same || !slot) {
        Log("The game's code was not as expected. Doing nothing.");
        return;
    }
    g_game = {0x1526508 + s, 0x112682C + s, 0x541340 + s};
    g_cars = {0x1526690 + s, 0x15264D4 + s, 0x13F1264 + s, 0x11AF5CC + s, 0x11E400C + s, 0xB44470 + s, 0x95C7C0 + s, 0x95C970 + s};
    g_steam = (void(__cdecl*)()) * slot;
    if (!SwapOne(slot, (void*)SteamHook)) {
        Log("Could not swap the entry. Doing nothing.");
        return;
    }
    Log("Ready. On foot, in a wide open place: press F6 and watch. It takes about 30 seconds.");
}
