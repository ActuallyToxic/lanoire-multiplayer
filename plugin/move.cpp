// Test for L.A. Noire build 2675.1.
// F8 puts the partner on a spot you walked over, about 10 metres away, so they never end up in the ground. F9 stops them following you, and F9 again lets go.
// F7 records your walk for up to 20 seconds, F7 again ends it, then the partner walks the same path.
// F2 live mirror: the partner does what you did 2 seconds ago, until F2 or F9.
// F5 swaps how you and the partner look, F5 again swaps back.
// While they copy you F7 and F8 do nothing. F9 stops the copy and lets go.
// It runs from the game's own once-per-frame Steam call, on the game's main thread.
// Writes lanoiremp.log next to itself: where the partner is after each press, and every 2 seconds while held.
#include "hold.h"
#include "look.h"
#include "mirror.h"
#include "place.h"
#include "support.h"
#include "walk.h"
#include "watch.h"
#include <math.h>
#include <string.h>

static const DWORD kBase = 0x400000;
static Game g_game;
static Legs g_legs;
static Looks g_looks;
static Swap g_swap;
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
static bool g_stopped;
static int g_stage;   // which cure for being stuck was tried last
static float g_from[3];  // where they were at that moment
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
    GoTo(g_legs, partner, to, speed);
    g_go++;
    g_stopped = false;
}

// Puts the partner on a spot the other player walked over, so the ground height is right.
static void PutOn(DWORD player, DWORD partner, const float* spot) {
    alignas(16) float to[16];
    Target(player, partner, 0, 0, to);
    memcpy(to + 12, spot, 12);
    Place(g_game, partner, to);
}
// Call 5 times a second. Tries one cure after another when they should walk but do not move.
static void Unstick(DWORD player, DWORD partner, const float* at, const float* want, DWORD now) {
    DWORD still = g_stuck.For(at, now);
    char d[200];
    if (g_stage && Flat(at, g_from) > 1) {   // a real metre, not our own put-back
        Log("  walking on their own again after cure %d", g_stage);
        g_stage = 0;
    }
    if (still >= 600 && !g_stage) {
        g_stage = 1;
        memcpy(g_from, at, 12);
        Describe(partner, d);
        Log("  stuck at %.2f %.2f %.2f: %s", at[0], at[1], at[2], d);
        Log("  cure 1: stop, then a new order");
        StopWalk(g_legs, partner);
    } else if (still >= 1200 && g_stage == 1) {
        g_stage = 2;
        Describe(partner, d);
        Log("  still stuck: %s", d);
        Log("  cure 2: end the idle behaviour, stop, then a new order");
        EndIdle(g_legs, partner);
        StopWalk(g_legs, partner);
    } else if (still >= 1800) {
        g_stage = 3;
        memcpy(g_from, want, 12);
        PutOn(player, partner, want);
        if (!g_put++) Log("  cure 3: still stuck, so putting them on your path");
        StopWalk(g_legs, partner);
        g_stuck.Reset(want, now - 1300);   // again in half a second, unless they walk
    }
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
        g_stage = 0;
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
            PutOn(player, partner, want);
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
            if (s == STAND || (off < 1.2f && !g_stage)) g_stuck.Reset(at, now);
            Unstick(player, partner, at, want, now);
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
// message for 1.8 seconds and drops one in 50, and the steering side plays them 0.2 seconds late.
static const DWORD kCable = 1800, kBehind = 200;
static bool g_live;
static Mirror g_mirror;
static struct { DWORD at; BYTE b[kBodySize]; } g_cable[64];
static int g_in, g_out;
static DWORD g_sent, g_count_out, g_live_t0, g_far;
static struct { double sum; int n; float worst; } g_off[3];   // you standing, walking, running
static float g_fastest;

static void LiveNumbers(DWORD now) {
    static const char* kWhat[3] = {"standing", "walking", "running"};
    for (int i = 0; i < 3; i++)
        if (g_off[i].n) Log("  you %s: average %.2f m off, worst %.2f m, for %.0f s", kWhat[i], g_off[i].sum / g_off[i].n, g_off[i].worst, g_off[i].n / 5.0);
    Log("  after %.0f s: %lu messages used, %lu lost, %lu late, %d orders, stuck and put back %d times, too far and put back %lu times, partner's top speed %.1f",
        (now - g_live_t0) / 1000.0, g_mirror.got, g_mirror.lost, g_mirror.late, g_go, g_put, g_far, g_fastest);
}
static void EndLive(const char* why, DWORD partner, DWORD now) {
    g_live = false;
    if (partner && Held() == partner && LegsOk(partner)) StopWalk(g_legs, partner);
    Hold(0);
    Log("F2: live mirror ended, %s", why);
    LiveNumbers(now);
    MessageBeep(MB_ICONEXCLAMATION);
}
static void Live(bool key, const char* no, bool there, DWORD player, DWORD partner, DWORD now) {
    static DWORD tick, said, minute, spoke;
    static int was, off_foot;
    static float before[3], spot[3];
    static bool have, quiet;
    if (!g_live) {
        if (!key) return;
        if (g_mode != OFF) { Log("F2: not now, the F7 copy is still going"); return; }
        if (no || !LegsOk(partner)) { Log("F2: not started, %s", no ? no : "the partner's movement part does not look right"); return; }
        g_live = true;
        g_mirror.Clear();
        g_in = g_out = g_go = g_put = g_stage = 0;
        g_far = 0;
        g_fastest = 0;
        memset(g_off, 0, sizeof g_off);
        g_live_t0 = minute = said = now;
        g_sent = now - 1000;
        tick = now;
        was = STAND;
        off_foot = 0;
        have = quiet = false;
        spoke = now;
        memcpy(before, Pos(partner), 12);
        memcpy(g_goal, Pos(partner), 12);
        g_stuck.Reset(Pos(partner), now);
        if (!Held()) StopWalk(g_legs, partner);
        Hold(partner);
        Log("F2: live mirror on. The partner does what you did 2 seconds ago");
        MessageBeep(MB_OK);
        return;
    }
    if (!there || Held() != partner) { EndLive("the partner was let go or is gone", there ? partner : 0, now); return; }
    if (key) { EndLive("by F2", partner, now); return; }
    if (!LegsOk(partner)) { EndLive("the movement part does not look right", 0, now); return; }

    // The sending side.
    if (now - g_sent >= 50) {
        g_sent = now;
        const float *p = Pos(player), *m = p - 12;
        Body b = {++g_count_out, now, {p[0], p[1], p[2]}, {m[8], m[10]}, ELSEWHERE};
        float f = sqrtf(b.face[0] * b.face[0] + b.face[1] * b.face[1]);
        if (f > 0.1f) { b.face[0] /= f; b.face[1] /= f; } else { b.face[0] = 0; b.face[1] = 1; }
        DWORD st = Read(player + 0x18C);
        b.state = st == player + 0x1A60 ? ON_FOOT : st == player + 0x1CC4 ? IN_CAR : ELSEWHERE;
        if (g_count_out % 50 && g_in - g_out < 64) {
            g_cable[g_in % 64].at = now;
            Pack(b, g_cable[g_in++ % 64].b);
        }
    }
    // The receiving side. From here on only messages are used, plus the partner.
    for (; g_out < g_in && now - g_cable[g_out % 64].at >= kCable; g_out++) {
        Body b;
        if (Unpack(g_cable[g_out % 64].b, kBodySize, &b)) g_mirror.Take(b, now);
    }
    if (now - tick < 200) return;
    float dt = (now - tick) / 1000.0f;
    tick = now;
    const float* at = Pos(partner);
    float going = Flat(at, before) / dt;
    memcpy(before, at, 12);
    if (going > g_fastest && going < 12) g_fastest = going;
    if (now - minute >= 60000) { minute = now; LiveNumbers(now); }
    if (Read(partner + 0x18C) != partner + 0x1A60) {
        if (++off_foot > 25) EndLive("the partner is not on foot", 0, now);
        return;
    }
    off_foot = 0;
    if (Following(partner)) return;
    if (!g_mirror.any) return;                        // nothing has come through the cable yet
    bool lost = g_mirror.Quiet(now) > 1000, away = g_mirror.state != ON_FOOT;
    float v[2] = {0, 0};
    if (!lost && !away && g_mirror.At(g_mirror.Time(now, kBehind), spot)) { have = true; g_mirror.Speed(v); }
    if ((lost || away) != quiet) {
        quiet = lost || away;
        Log(quiet ? lost ? "  no message for a second, the partner stands still" : "  you are not on foot, the partner stands still" : "  going on");
    }
    if (quiet || !have) {
        if (was != STAND) StopWalk(g_legs, partner);
        was = STAND;
        g_stuck.Reset(at, now);
        return;
    }
    float off = Flat(at, spot), fast = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (off > 50) { EndLive("you got more than 50 metres apart, so the partner was let go", partner, now); return; }
    if (off > 10) {
        Log("  %.1f m off, so putting them on your path", off);
        PutOn(player, partner, spot);
        StopWalk(g_legs, partner);
        g_far++;
        was = STAND;
        g_stuck.Reset(spot, now);
        memcpy(before, spot, 12);
        return;
    }
    if (now - g_live_t0 > 5000) {                     // the first seconds are for getting there
        auto& o = g_off[fast < 0.4f ? 0 : fast < 3 ? 1 : 2];
        o.sum += off;
        o.n++;
        if (off > o.worst) o.worst = off;
    }
    Order o = Steer(at, spot, v, was);
    if (o.speed != STAND && fast < 0.4f && Flat(at, Pos(player)) < 1.2f && Flat(spot, Pos(player)) < 1.2f) o.speed = STAND;   // not into you
    if (o.speed == STAND || (off < 1.2f && !g_stage)) g_stuck.Reset(at, now);
    if (o.speed != STAND) Unstick(player, partner, at, spot, now);
    if (o.speed != STAND) {
        GoTo(g_legs, partner, o.to, o.speed, true, o.ratio);
        g_go++;
    } else if (was != STAND) {
        StopWalk(g_legs, partner);
    }
    was = o.speed;
    if (now - said >= 2000 || (off > 3 && now - spoke >= 1000)) {
        said = spoke = now;
        Log("  %5.1f s: %.2f m off, your speed %.1f, partner's %.1f, order %d x %.2f, partner %.2f %.2f %.2f", (now - g_live_t0) / 1000.0, off, fast,
            going, o.speed, o.ratio, at[0], at[1], at[2]);
    }
}

// ---- F5: swap looks ----
static void SayLook(const char* who, DWORD person) {
    Look l = {};
    const char* no = ReadLook(g_looks, person, &l);
    char h[40], o[40], t[40];
    NameOf(l.head, h, sizeof h);
    NameOf(l.outfit, o, sizeof o);
    NameOf(l.hat, t, sizeof t);
    if (no) Log("  %s: %s", who, no);
    else Log("  %s: head %s, clothes %s, hat %s %s", who, h, o, t, l.hat_on ? "on" : "off");
}
static void LookKey(bool key, const char* no, bool there, DWORD player, DWORD partner, DWORD now) {
    static DWORD said, wait;
    static bool was;
    if (!g_swap.actor[0]) {
        if (!key) return;
        if (!no) {
            SayLook("before, you", player);
            SayLook("before, partner", partner);
            no = SwapLooks(g_looks, player, partner, &g_swap);
        }
        if (no) { Log("F5: looks not swapped, %s", no); return; }
        Log("F5: looks swapped");
        SayLook("you", player);
        SayLook("partner", partner);
        said = now;
        wait = 1000;
        was = true;
        return;
    }
    bool changed = there && (Read(player + 0xC8) != g_swap.actor[0] || Read(partner + 0xC8) != g_swap.actor[1]);
    if (key || changed) {
        bool all = UndoLooks(g_looks, &g_swap);
        Log("F5: looks swapped back%s%s", changed ? ", because you or the partner became someone else" : "", all ? "" : ", but someone was gone");
        if (there) { SayLook("you", player); SayLook("partner", partner); }
        return;
    }
    if (!there || now - said < wait) return;
    said = now;
    wait = wait < 60000 ? wait * 4 : 60000;
    bool is = StillSwapped(g_looks, g_swap);
    if (is != was) { Log("F5: the look %s by itself", is ? "came back" : "was changed"); SayLook("you", player); SayLook("partner", partner); }
    else Log("F5: still %s", is ? "swapped" : "not right");
    was = is;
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
    if (!live && !look && !copy && !move && !hold && g_step >= 4 && !Held() && g_mode == OFF && !g_swap.actor[0]) return;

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
            EndLive("by F9", there ? partner : 0, now);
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
    DWORD slide = (DWORD)GetModuleHandleW(0) - kBase;
    g_game = {0x1526508 + slide, 0x112682C + slide, 0x541340 + slide};
    g_legs = {0x5FDC40 + slide, 0x5FC0C0 + slide, 0x5FB9E0 + slide, 0x6A8EC0 + slide};
    g_looks = {0x15264D4 + slide, 0x1126764 + slide, 0x112682C + slide, 0x1126BB4 + slide, 0x1126794 + slide, 0x11267A8 + slide,
               0x71B180 + slide, 0x544640 + slide};
    static const BYTE kLink[14] = {0x51, 0x0F, 0xB7, 0x07, 0x53, 0xB9, 0xFF, 0xFF, 0x00, 0x00, 0x56, 0x8B, 0x35, 0xD4};
    static const BYTE kRefresh[10] = {0x51, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x10, 0x56, 0x57, 0xE8};
    static const BYTE kStart[9] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68};
    static const BYTE kGo[12] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x08, 0x53, 0x8B, 0x5D};
    static const BYTE kSpeed[12] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5D};
    static const BYTE kStop[5] = {0x57, 0x8B, 0xF9, 0x50, 0xE8};
    static const BYTE kIdle[14] = {0x56, 0x8B, 0x74, 0x24, 0x08, 0x6A, 0x09, 0x8D, 0x86, 0x40, 0x0E, 0x00, 0x00, 0x50};
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || memcmp((void*)g_game.place, kStart, sizeof kStart) || memcmp((void*)g_legs.go, kGo, sizeof kGo) ||
        memcmp((void*)g_legs.speed, kSpeed, sizeof kSpeed) || memcmp((void*)g_legs.stop, kStop, sizeof kStop) ||
        memcmp((void*)g_legs.end_idle, kIdle, sizeof kIdle) || memcmp((void*)g_looks.set_link, kLink, sizeof kLink) ||
        memcmp((void*)g_looks.refresh, kRefresh, sizeof kRefresh)) {
        Log("The game's code was not as expected. Doing nothing.");
        return;
    }
    g_steam = (void(__cdecl*)()) * slot;
    // PartnerBehavior's third method: "do you want to run for this person?"
    if (!InstallHold((void**)(0x1156A8C + 8 + slide), (void*)(0x6B5B40 + slide)) || !SwapOne(slot, (void*)SteamHook)) {
        Log("Could not swap the entry. Doing nothing.");
        return;
    }
    Log("Ready. On foot, in the open: F8 puts the partner on your path about 10 m away, F9 holds or lets go, F7 copies your walk, F5 swaps your looks, F2 live mirror.");
}
