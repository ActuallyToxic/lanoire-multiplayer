// Two made-up PCs at once, joined by a made-up Steam, for the tests. Each has its own player, partner, clock and log.
#pragma once
#include <windows.h>
#define MessageBeep(x) ((void)0)
#include "together.cpp"
#include "hold.h"
#include "test_steam.h"
#include "test_moves.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

static int bad, who;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }
static std::string lines[2];
void Log(const char* f, ...) {
    char l[600];
    va_list a;
    va_start(a, f); vsnprintf(l, sizeof l, f, a); va_end(a);
    lines[who] += l; lines[who] += "\n";
}
static bool Says(int w, const char* t) { return lines[w].find(t) != std::string::npos; }

// Stand-ins for the parts that touch the game. Each PC has its own.
static DWORD held[2];
void Hold(DWORD p) { held[who] = p; }
DWORD Held() { return held[who]; }
LONG HoldAnswers() { return 0; }
static int dressed[2], undressed[2];
static const char* no_dress;
const char* ReadLook(const Looks&, DWORD, Look*) { return 0; }
const char* SwapLooks(const Looks&, DWORD a, DWORD b, Swap* s) {
    if (no_dress) return no_dress;
    s->actor[0] = Read(a + 0xC8); s->actor[1] = Read(b + 0xC8); dressed[who]++; return 0;
}
bool UndoLooks(const Looks&, Swap* s) { *s = {}; undressed[who]++; return true; }
static bool look_lost[2], look_stuck;
static int again[2];
bool PutAgain(const Looks&, Swap*) { again[who]++; if (!look_stuck) look_lost[who] = false; return !look_lost[who]; }
bool StillSwapped(const Looks&, const Swap&) { return !look_lost[who]; }
void NameOf(DWORD, char* o, int) { lstrcpyA(o, "x"); }

alignas(16) static BYTE body[2][3][0x2400];   // each PC: player, partner, and another partner
alignas(16) static BYTE actors[2][3][0x200];   // what stays of a person through a load
static DWORD vt[4], manager[2][8], global[2];
static float to[2][3], ratio[2], sp[2];
static int speed[2], places[2], stops[2];
static bool walking[2];
static BYTE way_there[2][0x200];
static int stopped_wrong;
static void Going_(DWORD mover, bool on) {
    *(BYTE*)(mover + 0x10) = on;
    *(int*)(way_there[who] + 0xEC) = 2;
    *(DWORD*)(mover + 0x1A0) = on ? (DWORD)way_there[who] : 0;
}
extern "C" {
static int gos[2];
static float turning[2], mind[2], turned_to[2];      // seconds left of the turn before he sets off; the way the game wants him to look; the way it has turned him itself
void __cdecl GotGo(DWORD mover, const float* t) { memcpy(to[who], t, 12); walking[who] = true; gos[who]++; turning[who] = 0.35f; Going_(mover, true); }
void __cdecl GotSpeed(int s, float r) { speed[who] = s; ratio[who] = r; }
void __cdecl GotStop(DWORD mover) {
    DWORD p = mover - 0xE40;
    if (*(DWORD*)(p + 0x18C) == p + 0x16D0 || *(DWORD*)(p + 0x18C) == p + 0x1860 || *(BYTE*)(p + 0x1A7C) == 1) stopped_wrong++;
    walking[who] = false; stops[who]++; Going_(mover, false);
}
void TwoGo(); void TwoSpeed(); void TwoStop();
}
__asm__(".intel_syntax noprefix\n"
        ".globl _TwoGo\n_TwoGo:\n push dword ptr [esp+4]\n push esi\n call _GotGo\n add esp, 8\n ret 36\n"
        ".globl _TwoSpeed\n_TwoSpeed:\n push dword ptr [esp+8]\n push ecx\n call _GotSpeed\n add esp, 8\n ret 8\n"
        ".globl _TwoStop\n_TwoStop:\n push ecx\n call _GotStop\n add esp, 4\n ret\n.att_syntax prefix\n");
static void __attribute__((thiscall)) TwoIdle(DWORD, DWORD, DWORD) {}
static void __attribute__((thiscall)) TwoPlace(DWORD p, const float* m, int, int, int, int, int, int, int) { places[who]++; memcpy((void*)(p + 0x1A0), m, 64); }

static DWORD P(int pc, int i) { return (DWORD)body[pc][i]; }
static float* At(int pc, int i) { return (float*)(body[pc][i] + 0x1D0); }
static void Set(int pc, int i, DWORD off, DWORD v) { *(DWORD*)(body[pc][i] + off) = v; }
static Together t[2];
static Game game[2];
static Legs legs;
static float vel[2][2];
static bool front[2], frozen[2], own_mind;           // own_mind: the game has its own idea of where he looks, and turns before it walks, as seen in the videos of run 7
static bool legs_halt;          // legs_halt: in a frame where he is moved his own step is lost, which the real game seems to do
static DWORD away[2];
static DWORD Ticks(int i) { return t_now + i * 77777; }

static void World(float apart) {
    memset(body, 0, sizeof body);
    legs = {(DWORD)TwoGo, (DWORD)TwoSpeed, (DWORD)TwoStop, (DWORD)&TwoIdle, FakeMoves()};
    for (int c = 0; c < 2; c++) {
        for (int i = 0; i < 3; i++) {
            Set(c, i, 0, (DWORD)vt); Set(c, i, 0xE40, P(c, i)); Set(c, i, 0x18C, P(c, i) + 0x1A60); Set(c, i, 0xC8, (DWORD)actors[c][i]); *(DWORD*)actors[c][i] = 0xAC; actors[c][i][0x1D9] = 0;
            float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, c * apart + i * 2.0f, 5, 0, 1};
            memcpy(body[c][i] + 0x1A0, m, 64);
        }
        global[c] = (DWORD)manager[c]; manager[c][4] = P(c, 0); manager[c][5] = P(c, 1);
        game[c] = {(DWORD)&global[c], (DWORD)vt, (DWORD)&TwoPlace};
        held[c] = 0; look_lost[c] = look_stuck = false; again[c] = 0; places[c] = stops[c] = dressed[c] = undressed[c] = 0; walking[c] = false; sp[c] = 0; vel[c][0] = vel[c][1] = 0;
        front[c] = true; frozen[c] = false; lines[c].clear(); box[c].clear(); net[c].me = c; t[c].role = NOBODY;
    }
    t_delay = 21; t_jitter = 15; t_loss = 3; t_error = 0; t_up = true; no_dress = 0; legs_halt = own_mind = false; memset(gos, 0, sizeof gos); memset(turning, 0, sizeof turning); memset(mind, 0, sizeof mind); memset(turned_to, 0, sizeof turned_to);
}
static void Begin(int c, Role r) { who = c; Link l = {&net[c], c ? A : B, 0}; t[c].Start(r, l, game[c], legs, Looks(), Ticks(c)); }
static void Step(int c, int keys) { t[c].Frame(Ticks(c), keys, front[c], away[c]); }
static void (*step)(int c, int keys) = Step;
static void One(int c, int keys = 0) { who = c; step(c, keys); }
[[maybe_unused]] static void (*more)(int c, float dt);   // moves other things before each frame
[[maybe_unused]] static void (*seen)(int c);             // what the screen shows after it
static float Facing(int pc, int i) { float* m = (float*)(body[pc][i] + 0x1A0); return atan2f(m[8], m[10]); }
static void FaceTo(int pc, int i, float a) {
    float *m = (float*)(body[pc][i] + 0x1A0), c = cosf(a), s = sinf(a), r[12] = {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0};
    memcpy(m, r, 48);
}
static float Turn(float a, float b) { return atan2f(sinf(b - a), cosf(b - a)); }
static float Mind(int c, float dt, float* pace) {
    static float wait[2];
    DWORD p = P(c, 1);
    if (m_who == p) { mind[c] = atan2f(m_mind[0], m_mind[1]); m_who = 0; }
    float* a = At(c, 1);
    if (walking[c] && Flat(a, to[c]) > 0.3f) mind[c] = atan2f(to[c][0] - a[0], to[c][2] - a[2]);
    float off = Turn(Facing(c, 1), mind[c]);
    if (walking[c]) {
        wait[c] = 0;
        if (fabsf(Turn(turned_to[c], mind[c])) > 0.8f) {      // our own turning does not help him: every new order starts his turn again
            *pace = 0;
            if ((turning[c] -= dt) <= 0) FaceTo(c, 1, turned_to[c] = mind[c]);
        } else FaceTo(c, 1, turned_to[c] = mind[c]);
    } else if (fabsf(off) < 0.3f) wait[c] = 0;
    else if ((wait[c] += dt) > 0.8f) { FaceTo(c, 1, mind[c]); wait[c] = 0; }
    return off;
}
static void Go(float seconds) {
    static const float pace[4] = {1.7f, 2.8f, 5.9f, 5.9f};
    for (int f = 0; f < seconds * 60; f++) {
        t_now += f % 3 ? 17 : 16;
        for (int c = 0; c < 2; c++) {
            if (!front[c]) away[c] += f % 3 ? 17 : 16;
            if (frozen[c]) continue;
            At(c, 0)[0] += vel[c][0] / 60; At(c, 0)[2] += vel[c][1] / 60;
            float d = Flat(At(c, 1), to[c]), g = walking[c] && d > 0.3f && speed[c] >= 0 ? pace[speed[c]] * ratio[c] : 0;
            if (own_mind) Mind(c, 1 / 60.0f, &g);
            sp[c] += (g - sp[c]) / 30;
            float was[3]; memcpy(was, At(c, 1), 12);
            if (d > 0.05f) { At(c, 1)[0] += (to[c][0] - At(c, 1)[0]) / d * sp[c] / 60; At(c, 1)[2] += (to[c][2] - At(c, 1)[2]) / d * sp[c] / 60; }
            MoveFrame(P(c, 1), 1 / 60.0f, 5);
            if (more) more(c, (f % 3 ? 17 : 16) / 1000.0f);
            float stepped[2] = {At(c, 1)[0] - was[0], At(c, 1)[2] - was[2]};
            int moved = m_sets;
            One(c);
            if (legs_halt && m_sets != moved) { At(c, 1)[0] -= stepped[0]; At(c, 1)[2] -= stepped[1]; }
            if (seen) seen(c);
        }
    }
}
[[maybe_unused]] static void Walk(int c, float x, float z) { vel[c][0] = x; vel[c][1] = z; }
[[maybe_unused]] static float Off(int pc) { return Flat(At(pc, 1), At(!pc, 0)); }   // the partner on this PC against the friend's real spot
[[maybe_unused]] static void Both(float apart) { World(apart); Begin(0, HOST); Begin(1, GUEST); Go(6); }
