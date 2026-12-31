// Test for L.A. Noire build 2675.1.
// F8 puts the partner on a spot you walked over, about 10 metres away, so they never end up in the ground. F9 stops them following you, and F9 again lets go.
// F7 records your walk for up to 20 seconds, F7 again ends it, then the partner walks the same path.
// F2 live mirror: the partner does what you did 2 seconds ago, until F2 or F9.
// F5 swaps how you and the partner look, F5 again swaps back.
// While they copy you F7 and F8 do nothing. F9 stops the copy and lets go.
// It runs from the game's own once-per-frame Steam call, on the game's main thread.
// Writes secondbadge.log next to itself: where the partner is after each press, and every 2 seconds while held.
#include "attach.h"
#include "disguise.h"
#include "follow.h"
#include "hold.h"
#include "support.h"
#include "watch.h"
#include <string.h>

static Game g_game;
static Legs g_legs;
static Looks g_looks;
static Disguise g_disguise;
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
static bool g_stopped;
static Cure g_cure;

static void EndCopy(const char* why) {
    if (g_actor && Held() == g_actor && LegsOk(g_actor)) StopWalk(g_legs, g_actor);
    Log("F7: %s", why);
    if (g_count) Log("  while copying: average %.2f m off, worst %.2f m, %d orders to walk, put back on the path %d times", g_sum / g_count, g_worst, g_go, g_cure.put);
    g_mode = OFF;
    MessageBeep(MB_ICONEXCLAMATION);
}

static void Send(DWORD partner, const float* to, int speed) {
    GoTo(g_legs, partner, to, speed);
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
        g_go = 0;
        g_cure = {};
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
            PutOn(g_game, player, partner, want);
            Log("  did not get to the start in 15 seconds (%.1f m away), so they were put there", d);
        } else {
            Log("  at the start after %.1f seconds", (now - g_t0) / 1000.0);
        }
        g_t0 = now;
        g_tick = g_said = now - 1000;
        g_cure.stuck.Reset(at, now);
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
            if (s == STAND || (off < 1.2f && !g_cure.stage)) g_cure.stuck.Reset(at, now);
            g_cure.Run(g_game, g_legs, player, partner, at, want, now);
            if (s != STAND && Flat(at, ahead) > 0.3f) Send(partner, ahead, s);
            else if (!g_stopped) { StopWalk(g_legs, partner); g_stopped = true; }
        }
        if (now - g_said >= 1000) {
            g_said = now;
            Log("  %4.1f s: partner %.2f %.2f %.2f, should be %.2f %.2f %.2f, %.2f m off, your speed was %.1f", t / 1000.0, at[0], at[1], at[2],
                want[0], want[1], want[2], off, speed);
            char d[200];
            Describe(partner, d);
            Log("         %s", d);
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

// ---- F2: live mirror. The partner does what you did 2 seconds ago ----
// Your place goes through the same message, checks and steering a second PC would use. A pretend cable holds each
// message for 1.7 seconds and drops one in 50, and the steering side plays them 0.3 seconds late.
static const DWORD kCable = 1700;
static bool g_live;
static Follow g_follow;
static struct { DWORD at; BYTE b[kBodySize], a[kTrickSize]; bool move; } g_cable[64];
static Telling g_telling;
static int g_in, g_out;
static DWORD g_sent, g_count_out, g_live_t0;

static void EndLive(const char* why, bool touch, DWORD now) {
    g_live = false;
    g_follow.End(touch);
    Log("F2: live mirror ended after %.0f s, %s", (now - g_live_t0) / 1000.0, why);
    g_follow.Numbers();
    MessageBeep(MB_ICONEXCLAMATION);
}
static void Live(bool key, const char* no, bool there, DWORD player, DWORD partner, DWORD now) {
    static DWORD minute;
    if (!g_live) {
        if (!key) return;
        if (g_mode != OFF) { Log("F2: not now, the F7 copy is still going"); return; }
        if (no || !LegsOk(partner)) { Log("F2: not started, %s", no ? no : "the partner's movement part does not look right"); return; }
        g_live = true;
        g_in = g_out = 0;
        g_live_t0 = minute = now;
        g_sent = now - 1000;
        memcpy(g_goal, Pos(partner), 12);
        g_follow.Clear(g_game, g_legs, "you are", 2000);
        g_follow.Begin(partner, now);
        Log("F2: live mirror on. The partner does what you did 2 seconds ago");
        MessageBeep(MB_OK);
        return;
    }
    if (!there || partner != g_follow.partner) { EndLive("the partner is gone", false, now); return; }
    if (key) { EndLive("by F2", true, now); return; }

    // The sending side.
    bool move = g_telling.Look(player, now);
    if (now - g_sent >= 50) {
        g_sent = now;
        Body b = BodyOf(player, ++g_count_out, now);
        if (g_count_out % 50 && g_in - g_out < 64) {
            g_cable[g_in % 64].at = now;
            g_cable[g_in % 64].move = move;
            if (move) PackTrick(g_telling.act, g_cable[g_in % 64].a);
            Pack(b, g_cable[g_in++ % 64].b);
        }
    }
    // The receiving side. From here on only messages are used, plus the partner.
    for (; g_out < g_in && now - g_cable[g_out % 64].at >= kCable; g_out++) {
        Body b;
        if (Unpack(g_cable[g_out % 64].b, kBodySize, &b)) g_follow.mirror.Take(b, now);
        if (g_cable[g_out % 64].move) g_follow.TakeTrick(g_cable[g_out % 64].a, kTrickSize);
    }
    if (now - minute >= 60000) { minute = now; g_follow.Numbers(); }
    if (const char* why = g_follow.Step(player, now)) EndLive(why, Read(partner + 0x18C) == partner + 0x1A60, now);
}

// ---- F5: swap looks ----
static void LookKey(bool key, const char* no, bool there, DWORD player, DWORD partner, DWORD now) {
    if (g_disguise.On()) {
        if (key) g_disguise.Off(g_looks, "by F5", there, player, partner);
        else g_disguise.Watch(g_looks, there, player, partner, now);
    } else if (key) {
        if (!no) no = g_disguise.Put(g_looks, player, partner, now);
        if (no) Log("F5: looks not swapped, %s", no);
    }
}

static void Frame() {
    static const DWORD kLater[4] = {100, 1000, 3000, 10000};
    static bool f2, f5, f7, f8, f9, settle;
    static DWORD last;
    bool live = Pressed(VK_F2, &f2), look = Pressed(VK_F5, &f5), copy = Pressed(VK_F7, &f7), move = Pressed(VK_F8, &f8), hold = Pressed(VK_F9, &f9);
    static DWORD crumb;
    if (GetTickCount() - crumb >= 250) {
        crumb = GetTickCount();
        DWORD a, b;
        if (!WhyNot(g_game, &a, &b)) g_trail.Add(Pos(a));
    }
    if (!live && !look && !copy && !move && !hold && g_step >= 4 && !Held() && g_mode == OFF && !g_disguise.On()) return;

    DWORD player, partner;
    const char* no = WhyNot(g_game, &player, &partner);
    bool there = player && partner && Read(player) == g_game.actor_vtable && Read(partner) == g_game.actor_vtable;
    DWORD now = GetTickCount();

    LookKey(look, no, there, player, partner, now);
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
    if (g_live && (copy || move)) {
        Log("F7 and F8 do nothing during the live mirror. F2 ends it");
        copy = move = false;
    }
    Copy(copy, no, there, player, partner, now);
    if (!(g_live && hold)) Live(live, no, there, player, partner, now);
    if (g_mode > RECORDING) move = false;   // no jumping while they copy you
    if (Held() && g_mode == OFF && !g_live && now - last >= 2000 && g_rows < 600) {
        last = now;
        g_rows++;
        Report("holding", player, partner);
    }
    if (hold) {
        if (g_live) {
            EndLive("by F9", there, now);
        } else if (Held()) {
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
    Log("---- F2, F5, F7, F8 and F9 partner test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) {
        Log("Not build 2675.1. Doing nothing.");
        return;
    }
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || !FindGame(&g_game, &g_legs, &g_looks)) {
        Log("The game's code was not as expected. Doing nothing.");
        return;
    }
    if (!FindMoves((DWORD)GetModuleHandleW(0) - 0x400000, &g_legs.moves)) Log("The functions for an exact spot, jumps and ladders were not found, so the partner only walks");
    g_steam = (void(__cdecl*)()) * slot;
    if (!TakeHold() || !SwapOne(slot, (void*)SteamHook)) {
        Log("Could not swap the entry. Doing nothing.");
        return;
    }
    Log("Ready. On foot, in the open: F8 puts the partner on your path about 10 m away, F9 holds or lets go, F7 copies your walk, F5 swaps your looks, F2 live mirror.");
}
