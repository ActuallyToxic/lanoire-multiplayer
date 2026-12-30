#include "test_two.h"

static DWORD cases[2][0xC0], cases_at[2];
static int sets[2];
static float pace[2];
static double part[2];
static bool broken;
extern "C" {
void __cdecl GotTime(DWORD c, const DWORD* to) { sets[who]++; if (!broken) *(DWORD*)(c + 0x288) = *to; }
void TwoTime();
}
__asm__(".intel_syntax noprefix\n.globl _TwoTime\n_TwoTime:\n push ecx\n push eax\n call _GotTime\n add esp, 8\n ret\n.att_syntax prefix\n");
static Clock clocks[2];

static DWORD& Now(int c) { return cases[c][0x288 / 4]; }
static int Day(int c) { return (int)(Now(c) / kDay); }
static int Sec(int c) { return (int)(Now(c) % kDay); }
static DWORD When(int day, int h, int m) { return day * kDay + h * 3600 + m * 60; }
static void Tick(int c, int keys) {
    part[c] += pace[c] / 60;
    if (part[c] >= 1) { Now(c) += (DWORD)part[c]; part[c] -= (DWORD)part[c]; }
    Step(c, keys);
}
static void New(DWORD host, DWORD guest) {
    World(10);
    broken = false;
    for (int c = 0; c < 2; c++) {
        cases[c][0] = 1; cases_at[c] = (DWORD)cases[c]; sets[c] = 0; pace[c] = 30; part[c] = 0;
        clocks[c] = {(DWORD)&cases_at[c], (DWORD)&TwoTime};
        t[c].clock = &clocks[c];
    }
    Now(0) = host; Now(1) = guest;
    Begin(0, HOST); Begin(1, GUEST);
}
static int Gap() { return abs(ClockOff(Sec(1), Sec(0))); }

int main() {
    srand(9);
    t_now = 0xFFFF0000;
    step = Tick;
    Check("the shortest way: forward, back, and over midnight", ClockOff(100, 400) == 300 && ClockOff(400, 100) == -300 && ClockOff(86300, 100) == 200 && ClockOff(100, 86300) == -200);
    BYTE b[kClockSize]; PackClock(86399, b); bool good = UnpackClock(b, kClockSize) == 86399;
    PackClock(86400, b); good &= UnpackClock(b, kClockSize) == -1; PackClock(-1, b); good &= UnpackClock(b, kClockSize) == -1; PackClock(5, b);
    Check("only real times of day are taken", good && UnpackClock(b, kClockSize - 1) == -1 && UnpackClock(b, kClockSize) == 5);

    New(When(3, 14, 30), When(1, 9, 5)); Go(8);
    Check("the guest gets the host's time of day", Gap() < 120 && sets[1] == 1 && Says(1, "Your friend's time of day: 14:3"));
    Check("the guest keeps their own date, the host is not touched", Day(1) == 1 && !sets[0] && Day(0) == 3);
    Check("they still walk together", held[0] == P(0, 1) && held[1] == P(1, 1));
    Go(60);
    Check("the same pace: nothing more to set in a minute", Gap() < 120 && sets[1] == 1);
    pace[0] = 0; Go(60);
    Check("the host's clock stands still: the guest stays with it", Gap() < 200 && sets[1] > 1 && sets[1] < 40);
    Check("small steps are not in the log", lines[1].find("time of day") == lines[1].rfind("time of day"));
    Check("nothing was not understood", !t[0].hello.bad && !t[1].hello.bad);

    New(When(5, 23, 59), When(2, 0, 20)); Go(8);
    Check("back over midnight", Gap() < 120 && sets[1] == 1 && Day(1) >= 1 && Day(1) <= 2);
    New(When(5, 23, 0), When(0, 1, 0)); Go(8);
    Check("on the first day it never goes below zero", Gap() < 120 && Day(1) == 0);
    New(When(1, 12, 0), When(1, 12, 1)); Go(20);
    Check("a minute apart: left alone", !sets[1]);

    New(When(1, 12, 0), When(1, 20, 0)); manager[1][4] = 0; Go(10);
    Check("the guest is in a load: not touched", !sets[1]);
    manager[1][4] = P(1, 0); Go(2); bool early = sets[1]; Go(6);
    Check("it comes 3 seconds after the load", !early && sets[1] == 1 && Gap() < 120);
    New(When(1, 12, 0), When(1, 20, 0)); Set(1, 0, 0x18C, P(1, 0) + 0x1690); Go(10);
    Check("the guest is in a fight or a scene: not touched", !sets[1]);
    Set(1, 0, 0x18C, P(1, 0) + 0x1CC4); Go(8);
    Check("in a car it works", sets[1] == 1 && Gap() < 120);

    New(When(1, 8, 0), When(1, 8, 0)); Go(10); frozen[0] = true; Go(4); frozen[0] = false; Now(0) = When(1, 12, 0); Go(1); Now(0) = When(1, 8, 0); Go(6);
    Check("the host restarts, and for a second it is noon there: the guest never hears of it", !Says(1, "time of day: 12") && Gap() < 300);
    New(When(1, 12, 0), When(1, 20, 0)); t[1].clock = 0; Go(8);
    Check("a game where the clock was not found: nothing happens", !sets[1] && held[1] == P(1, 1));
    New(When(1, 12, 0), When(1, 20, 0)); cases_at[1] = 0; Go(8);
    Check("no case manager yet: not touched", !sets[1]);
    New(When(1, 12, 0), When(1, 20, 0)); broken = true; Go(8);
    Check("the game does not take it: the log says so", Says(1, "could not be set"));
    New(When(1, 12, 0), When(1, 20, 0)); Go(8); One(0, KEY_END); Go(2); int n = sets[1]; Now(1) += 7200; Go(5);
    Check("after the host ended it the guest's time is their own again", sets[1] == n);
    printf("%d failed\n", bad);
    return bad;
}
