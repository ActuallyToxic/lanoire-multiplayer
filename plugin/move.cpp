// F8 test for L.A. Noire build 2675.1: puts the partner 2 metres to your side, once per press.
// It runs from the game's own once-per-frame Steam call, on the game's main thread.
// Writes lanoiremp.log next to itself, including where the partner is 0.1, 1, 3 and 10 seconds later.
#include "place.h"
#include "support.h"
#include "watch.h"
#include <string.h>

static const DWORD kBase = 0x400000;
static Game g_game;
static void(__cdecl* g_steam)();
static DWORD g_partner, g_when;
static int g_step = 4, g_presses;
static float g_goal[3];

static bool Pressed() {
    static bool was;
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool now = pid == GetCurrentProcessId() && (GetAsyncKeyState(VK_F8) & 0x8000);
    bool hit = now && !was;
    was = now;
    return hit;
}

static void Frame() {
    static const DWORD kLater[4] = {100, 1000, 3000, 10000};
    DWORD player, partner;
    if (g_step < 4 && GetTickCount() - g_when >= kLater[g_step]) {
        const char* no = WhyNot(g_game, &player, &partner);
        if (partner != g_partner || (no && !strcmp(no, "no partner"))) {
            Log("  %lu ms later: that partner is gone", kLater[g_step]);
            g_step = 4;
        } else {
            const float* p = Pos(partner);
            float dx = p[0] - g_goal[0], dz = p[2] - g_goal[2];
            Log("  %lu ms later: partner at %.2f %.2f %.2f, %.2f m from the spot%s%s", kLater[g_step], p[0], p[1], p[2],
                __builtin_sqrtf(dx * dx + dz * dz), no ? ", now: " : "", no ? no : "");
            g_step++;
        }
    }
    if (!Pressed()) return;
    g_presses++;
    if (g_step == 0) return;   // still settling from the last press
    const char* no = WhyNot(g_game, &player, &partner);
    if (no) {
        Log("F8 press %d: not moved, %s", g_presses, no);
        return;
    }
    alignas(16) float to[16];
    Target(player, partner, to);
    const float *a = Pos(player), *b = Pos(partner);
    Log("F8 press %d: you %.2f %.2f %.2f, partner %.2f %.2f %.2f, sending to %.2f %.2f %.2f", g_presses, a[0], a[1], a[2],
        b[0], b[1], b[2], to[12], to[13], to[14]);
    Place(g_game, partner, to);
    b = Pos(partner);
    Log("  the game's function returned, partner at %.2f %.2f %.2f", b[0], b[1], b[2]);
    memcpy(g_goal, to + 12, 12);
    g_partner = partner;
    g_when = GetTickCount();
    g_step = 0;
}

extern "C" __attribute__((force_align_arg_pointer)) void __cdecl SteamHook() {
    g_steam();
    Frame();
}

void Start() {
    Log("---- F8 partner test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) {
        Log("Not build 2675.1. Doing nothing.");
        return;
    }
    DWORD slide = (DWORD)GetModuleHandleW(0) - kBase;
    g_game = {0x1526508 + slide, 0x112682C + slide, 0x541340 + slide};
    static const BYTE kStart[9] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68};
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || memcmp((void*)g_game.place, kStart, sizeof kStart)) {
        Log("The game's code was not as expected. Doing nothing.");
        return;
    }
    g_steam = (void(__cdecl*)()) * slot;
    if (!SwapOne(slot, (void*)SteamHook)) {
        Log("Could not swap the entry. Doing nothing.");
        return;
    }
    Log("Ready. Press F8 on foot, in the open, with your partner near.");
}
