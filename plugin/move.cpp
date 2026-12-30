// Test for L.A. Noire build 2675.1.
// F8 puts the partner 10 metres in front of you. F9 stops them following you, and F9 again lets go.
// It runs from the game's own once-per-frame Steam call, on the game's main thread.
// Writes lanoiremp.log next to itself: where the partner is after each press, and every 2 seconds while held.
#include "hold.h"
#include "place.h"
#include "support.h"
#include "watch.h"
#include <string.h>

static const DWORD kBase = 0x400000;
static Game g_game;
static void(__cdecl* g_steam)();
static DWORD g_partner, g_when;
static int g_step = 4, g_presses, g_rows;
static float g_goal[3];

static bool Pressed(int key, bool* was) {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool now = pid == GetCurrentProcessId() && (GetAsyncKeyState(key) & 0x8000);
    bool hit = now && !*was;
    *was = now;
    return hit;
}

// Two bits the partner behaviour sets when it starts and clears when it ends.
static bool Following(DWORD partner) { return (Read(partner + 0x1004) >> 8 & 3) == 3; }

static float Flat(const float* a, const float* b) {
    float x = a[0] - b[0], z = a[2] - b[2];
    return __builtin_sqrtf(x * x + z * z);
}

static void Report(const char* what, DWORD player, DWORD partner) {
    const float* p = Pos(partner);
    Log("  %s: partner %.2f %.2f %.2f, %.2f m from the spot, %.1f m from you, following %s, doing +%#lx, answered no %ld times",
        what, p[0], p[1], p[2], Flat(p, g_goal), Apart(player, partner), Following(partner) ? "yes" : "no",
        Read(partner + 0x18C) - partner, HoldAnswers());
}

static void Frame() {
    static const DWORD kLater[4] = {100, 1000, 3000, 10000};
    static bool f8, f9;
    static DWORD last;
    bool move = Pressed(VK_F8, &f8), hold = Pressed(VK_F9, &f9);
    if (!move && !hold && g_step >= 4 && !Held()) return;

    DWORD player, partner;
    const char* no = WhyNot(g_game, &player, &partner);
    bool there = player && partner && Read(player) == g_game.actor_vtable && Read(partner) == g_game.actor_vtable;
    DWORD now = GetTickCount();

    if (Held() && (!there || partner != Held())) {
        Hold(0);
        Log("Let go by itself: the partner changed or is gone");
    }
    if (g_step < 4 && now - g_when >= kLater[g_step]) {
        if (!there || partner != g_partner) {
            Log("  that partner is gone");
            g_step = 4;
        } else {
            char t[24];
            wsprintfA(t, "%lu ms later", kLater[g_step]);
            Report(t, player, partner);
            g_step++;
        }
    }
    if (Held() && now - last >= 2000 && g_rows < 600) {
        last = now;
        g_rows++;
        Report("holding", player, partner);
    }
    if (hold) {
        if (Held()) {
            Hold(0);
            Log("F9: let go");
        } else if (no) {
            Log("F9: not held, %s", no);
        } else {
            memcpy(g_goal, Pos(partner), 12);
            Hold(partner);
            last = now;
            Log("F9: holding the partner at %.2f %.2f %.2f, following was %s", g_goal[0], g_goal[1], g_goal[2],
                Following(partner) ? "yes" : "no");
        }
    }
    if (!move) return;
    g_presses++;
    if (g_step == 0) return;   // still settling from the last press
    if (no) {
        Log("F8 press %d: not moved, %s", g_presses, no);
        return;
    }
    alignas(16) float to[16];
    Target(player, partner, 0, 10, to);
    const float *a = Pos(player), *b = Pos(partner);
    Log("F8 press %d: you %.2f %.2f %.2f, partner %.2f %.2f %.2f, sending to %.2f %.2f %.2f, held %s", g_presses, a[0], a[1],
        a[2], b[0], b[1], b[2], to[12], to[13], to[14], Held() ? "yes" : "no");
    Place(g_game, partner, to);
    memcpy(g_goal, to + 12, 12);
    Report("the game's function returned", player, partner);
    g_partner = partner;
    g_when = now;
    g_step = 0;
}

extern "C" __attribute__((force_align_arg_pointer)) void __cdecl SteamHook() {
    g_steam();
    Frame();
}

void Start() {
    Log("---- F8 and F9 partner test loaded, process %lu", GetCurrentProcessId());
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
    // PartnerBehavior's third method: "do you want to run for this person?"
    if (!InstallHold((void**)(0x1156A8C + 8 + slide), (void*)(0x6B5B40 + slide)) || !SwapOne(slot, (void*)SteamHook)) {
        Log("Could not swap the entry. Doing nothing.");
        return;
    }
    Log("Ready. On foot, in the open: F8 sends the partner 10 m ahead, F9 holds or lets go.");
}
