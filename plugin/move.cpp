// Test for L.A. Noire build 2675.1.
// F8 puts the partner on a spot you walked over, about 10 metres away, so they never end up in the ground. F9 stops them following you, and F9 again lets go.
// F7 records your walk for up to 20 seconds, F7 again ends it, then the partner walks the same path.
// While they copy you F7 and F8 do nothing. F9 stops the copy and lets go.
// It runs from the game's own once-per-frame Steam call, on the game's main thread.
// Writes lanoiremp.log next to itself: where the partner is after each press, and every 2 seconds while held.
#include "hold.h"
#include "place.h"
#include "support.h"
#include "walk.h"
#include "watch.h"
#include <string.h>

static const DWORD kBase = 0x400000;
static Game g_game;
static Legs g_legs;
static void(__cdecl* g_steam)();
static DWORD g_partner, g_when;
static int g_step = 4, g_presses, g_rows;
static float g_goal[3];
static Trail g_trail;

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

static void Report(const char* what, DWORD player, DWORD partner) {
    const float* p = Pos(partner);
    Log("  %s: partner %.2f %.2f %.2f, %.2f m from the spot, %.1f m from you, following %s, doing +%#lx, answered no %ld times",
        what, p[0], p[1], p[2], Flat(p, g_goal), Apart(player, partner), Following(partner) ? "yes" : "no",
        Read(partner + 0x18C) - partner, HoldAnswers());
}

// ---- F7: copy my walk ----
enum Mode { OFF, RECORDING, TO_START, PLAYING, ENDING };
static Mode g_mode;
static Track g_track;
static DWORD g_t0, g_tick, g_said, g_actor;
static float g_sum, g_worst;
static int g_count, g_go;
static bool g_stopped, g_map;
static Stuck g_stuck;
static int g_put;

static void EndCopy(const char* why) {
    if (g_actor && Held() == g_actor && LegsOk(g_actor)) StopWalk(g_legs, g_actor);
    Log("F7: %s", why);
    if (g_count) Log("  while copying: average %.2f m off, worst %.2f m, %d orders to walk, put back on the path %d times", g_sum / g_count, g_worst, g_go, g_put);
    g_mode = OFF;
    MessageBeep(MB_ICONEXCLAMATION);
}

static void Send(DWORD partner, const float* to, int speed) {
    GoTo(g_legs, partner, to, speed, g_map);
    g_go++;
    g_stopped = false;
}

static void Copy(bool key, const char* no, bool there, DWORD player, DWORD partner, DWORD now) {
    if (g_mode == OFF) {
        if (!key) return;
        if (no || !LegsOk(partner)) {
            Log("F7: not recording, %s", no ? no : "the partner's movement part does not look right");
            return;
        }
        g_track.Clear();
        g_t0 = g_tick = now;
        g_track.Add(0, Pos(player));
        g_mode = RECORDING;
        Log("F7: recording your walk");
        MessageBeep(MB_OK);
        return;
    }
    if (g_mode == RECORDING) {
        g_actor = 0;
        g_count = 0;
        if (!there || no) { EndCopy(no ? no : "someone is gone"); return; }
        bool full = false;
        if (now - g_tick >= 100) {
            g_tick = now;
            full = !g_track.Add(now - g_t0, Pos(player)) || now - g_t0 >= 20000;
        }
        if (!key && !full) return;
        Log("F7: recording ended %s: %.1f seconds, %.1f metres", key ? "by F7" : "by itself", g_track.Length() / 1000.0, g_track.Distance());
        if (g_track.Length() < 2000 || g_track.Distance() < 2) { EndCopy("too short to copy"); return; }
        if (!LegsOk(partner)) { EndCopy("the partner's movement part does not look right"); return; }
        if (!Held()) memcpy(g_goal, Pos(partner), 12);
        Hold(partner);
        g_actor = partner;
        g_sum = g_worst = 0;
        g_go = g_put = 0;
        g_map = true;
        g_t0 = now;
        g_tick = g_said = now - 1000;
        g_mode = TO_START;
        Log("F7: the partner is held and goes to the start of your path");
        MessageBeep(MB_OK);
        return;
    }
    // From here on the partner is being steered.
    if (!there || partner != g_actor || Held() != g_actor) { EndCopy("stopped, the partner was let go or is gone"); return; }
    if (key) Log("F7: ignored, the copy is still going. F9 stops it");
    if (Read(partner + 0x18C) != partner + 0x1A60) { EndCopy("stopped, the partner is not on foot"); return; }
    if (!LegsOk(partner)) { EndCopy("stopped, the movement part does not look right"); return; }
    const float* at = Pos(partner);
    float want[3], ahead[3];
    if (g_mode == TO_START) {
        if (Following(partner)) return;   // give the game a moment to end its own behaviour
        g_track.At(0, want);
        float d = Flat(at, want);
        if (d > 0.7f && now - g_t0 < 15000) {
            if (now - g_tick >= 1000) { g_tick = now; Send(partner, want, d > 4 ? RUN : WALK); }
            return;
        }
        if (d > 0.7f) {
            alignas(16) float to[16];
            Target(player, partner, 0, 0, to);
            memcpy(to + 12, want, 12);
            Place(g_game, partner, to);
            Log("  did not get to the start in 15 seconds (%.1f m away), so they were put there", d);
        } else {
            Log("  at the start after %.1f seconds", (now - g_t0) / 1000.0);
        }
        g_t0 = now;
        g_tick = g_said = now - 1000;
        g_stuck.Reset(at, now);
        g_mode = PLAYING;
        return;
    }
    DWORD t = now - g_t0;
    if (g_mode == PLAYING) {
        g_track.At(t, want);
        g_track.At(t + 500, ahead);
        float off = Flat(at, want), speed = g_track.SpeedAt(t);
        g_sum += off;
        g_count++;
        if (off > g_worst) g_worst = off;
        if (now - g_tick >= 200) {
            g_tick = now;
            int s = SpeedName(speed);
            if (off > 1.5f && s < SPRINT) s = s == STAND ? WALK : s + 1;   // catch up
            if (s == STAND || off < 1.2f) g_stuck.Reset(at, now);
            DWORD still = g_stuck.For(at, now);
            if (still >= 600 && g_map) {
                g_map = false;
                DWORD mv = partner + 0xE40;
                Log("  stuck at %.2f %.2f %.2f: active %lu, path %#lx, flags %#lx. Trying without the walking map", at[0], at[1],
                    at[2], Read(mv + 0x10) & 0xFF, Read(mv + 0x1A0), Read(mv + 0x1C4));
            } else if (still >= 1600) {
                alignas(16) float to[16];
                Target(player, partner, 0, 0, to);
                memcpy(to + 12, want, 12);
                Place(g_game, partner, to);
                if (!g_put++) Log("  still stuck, so putting them on your path");
                g_stuck.Reset(want, now - 1100);   // again in half a second, unless they walk
            }
            if (s != STAND && Flat(at, ahead) > 0.3f) Send(partner, ahead, s);
            else if (!g_stopped) { StopWalk(g_legs, partner); g_stopped = true; }
        }
        if (now - g_said >= 1000) {
            g_said = now;
            Log("  %4.1f s: partner %.2f %.2f %.2f, should be %.2f %.2f %.2f, %.2f m off, your speed was %.1f", t / 1000.0, at[0], at[1], at[2],
                want[0], want[1], want[2], off, speed);
        }
        if (t < g_track.Length()) return;
        g_mode = ENDING;
        g_t0 = now;
        g_tick = now - 1000;
        return;
    }
    g_track.At(g_track.Length(), want);   // ENDING
    float d = Flat(at, want);
    if (d > 0.5f && t < 4000) {
        if (now - g_tick >= 1000) { g_tick = now; Send(partner, want, WALK); }
        return;
    }
    memcpy(g_goal, at, 12);
    Log("  at the end, %.2f m from your last spot", d);
    EndCopy("done. The partner is still held, F9 lets go");
}

static void Frame() {
    static const DWORD kLater[4] = {100, 1000, 3000, 10000};
    static bool f7, f8, f9, settle;
    static DWORD last;
    bool copy = Pressed(VK_F7, &f7), move = Pressed(VK_F8, &f8), hold = Pressed(VK_F9, &f9);
    static DWORD crumb;
    if (GetTickCount() - crumb >= 250) {
        crumb = GetTickCount();
        DWORD a, b;
        if (!WhyNot(g_game, &a, &b)) g_trail.Add(Pos(a));
    }
    if (!copy && !move && !hold && g_step >= 4 && !Held() && g_mode == OFF) return;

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
    // The walk they were on goes on after the behaviour ends, so end that too.
    if (settle && Held() && !Following(partner)) {
        settle = false;
        if (g_mode == OFF && !no && LegsOk(partner)) {
            StopWalk(g_legs, partner);
            Log("  stopped the walk they were on");
        }
    }
    Copy(copy, no, there, player, partner, now);
    if (g_mode > RECORDING) move = false;   // no jumping while they copy you
    if (Held() && g_mode == OFF && now - last >= 2000 && g_rows < 600) {
        last = now;
        g_rows++;
        Report("holding", player, partner);
    }
    if (hold) {
        if (Held()) {
            Hold(0);
            Log("F9: let go");
            if (g_mode > RECORDING) EndCopy("stopped by F9");
        } else if (no) {
            Log("F9: not held, %s", no);
        } else {
            memcpy(g_goal, Pos(partner), 12);
            Hold(partner);
            settle = true;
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
    Target(player, partner, 0, 0, to);
    const float* spot = g_trail.Near(Pos(player), 10);
    if (!spot) {
        Log("F8 press %d: not moved, walk a few metres first", g_presses);
        return;
    }
    memcpy(to + 12, spot, 12);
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
    Log("---- F7, F8 and F9 partner test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) {
        Log("Not build 2675.1. Doing nothing.");
        return;
    }
    DWORD slide = (DWORD)GetModuleHandleW(0) - kBase;
    g_game = {0x1526508 + slide, 0x112682C + slide, 0x541340 + slide};
    g_legs = {0x5FDC40 + slide, 0x5FC0C0 + slide, 0x5FB9E0 + slide};
    static const BYTE kStart[9] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68};
    static const BYTE kGo[12] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x08, 0x53, 0x8B, 0x5D};
    static const BYTE kSpeed[12] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5D};
    static const BYTE kStop[5] = {0x57, 0x8B, 0xF9, 0x50, 0xE8};
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || memcmp((void*)g_game.place, kStart, sizeof kStart) || memcmp((void*)g_legs.go, kGo, sizeof kGo) ||
        memcmp((void*)g_legs.speed, kSpeed, sizeof kSpeed) || memcmp((void*)g_legs.stop, kStop, sizeof kStop)) {
        Log("The game's code was not as expected. Doing nothing.");
        return;
    }
    g_steam = (void(__cdecl*)()) * slot;
    // PartnerBehavior's third method: "do you want to run for this person?"
    if (!InstallHold((void**)(0x1156A8C + 8 + slide), (void*)(0x6B5B40 + slide)) || !SwapOne(slot, (void*)SteamHook)) {
        Log("Could not swap the entry. Doing nothing.");
        return;
    }
    Log("Ready. On foot, in the open: F8 puts the partner on your path about 10 m away, F9 holds or lets go, F7 copies your walk.");
}
