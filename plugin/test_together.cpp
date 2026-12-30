// Runs the real two-PC code on two made-up PCs at once, joined by a made-up Steam. Each has its own player, partner, clock and log.
#include <windows.h>
#define MessageBeep(x) ((void)0)
#include "together.cpp"
#include "hold.h"
#include "test_steam.h"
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
bool StillSwapped(const Looks&, const Swap&) { return true; }
void NameOf(DWORD, char* o, int) { lstrcpyA(o, "x"); }

alignas(16) static BYTE body[2][3][0x2400];   // each PC: player, partner, and another partner
static DWORD vt[4], manager[2][8], global[2];
static float to[2][3], ratio[2], sp[2];
static int speed[2], places[2], stops[2];
static bool walking[2];
extern "C" {
void __cdecl GotGo(const float* t) { memcpy(to[who], t, 12); walking[who] = true; }
void __cdecl GotSpeed(int s, float r) { speed[who] = s; ratio[who] = r; }
void __cdecl GotStop() { walking[who] = false; stops[who]++; }
void TwoGo(); void TwoSpeed(); void TwoStop();
}
__asm__(".intel_syntax noprefix\n"
        ".globl _TwoGo\n_TwoGo:\n push dword ptr [esp+4]\n call _GotGo\n add esp, 4\n ret 36\n"
        ".globl _TwoSpeed\n_TwoSpeed:\n push dword ptr [esp+8]\n push ecx\n call _GotSpeed\n add esp, 8\n ret 8\n"
        ".globl _TwoStop\n_TwoStop:\n call _GotStop\n ret\n.att_syntax prefix\n");
static void __attribute__((thiscall)) TwoIdle(DWORD, DWORD, DWORD) {}
static void __attribute__((thiscall)) TwoPlace(DWORD p, const float* m, int, int, int, int, int, int, int) { places[who]++; memcpy((void*)(p + 0x1A0), m, 64); }

static DWORD P(int pc, int i) { return (DWORD)body[pc][i]; }
static float* At(int pc, int i) { return (float*)(body[pc][i] + 0x1D0); }
static void Set(int pc, int i, DWORD off, DWORD v) { *(DWORD*)(body[pc][i] + off) = v; }
static Together t[2];
static Game game[2];
static Legs legs;
static float vel[2][2];
static bool front[2], frozen[2];
static DWORD away[2];
static DWORD Clock(int i) { return t_now + i * 77777; }

static void World(float apart) {
    memset(body, 0, sizeof body);
    legs = {(DWORD)TwoGo, (DWORD)TwoSpeed, (DWORD)TwoStop, (DWORD)&TwoIdle};
    for (int c = 0; c < 2; c++) {
        for (int i = 0; i < 3; i++) {
            Set(c, i, 0, (DWORD)vt); Set(c, i, 0xE40, P(c, i)); Set(c, i, 0x18C, P(c, i) + 0x1A60); Set(c, i, 0xC8, 0x1000 * (c + 1) + i);
            float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, c * apart + i * 2.0f, 5, 0, 1};
            memcpy(body[c][i] + 0x1A0, m, 64);
        }
        global[c] = (DWORD)manager[c]; manager[c][4] = P(c, 0); manager[c][5] = P(c, 1);
        game[c] = {(DWORD)&global[c], (DWORD)vt, (DWORD)&TwoPlace};
        held[c] = 0; places[c] = stops[c] = dressed[c] = undressed[c] = 0; walking[c] = false; sp[c] = 0; vel[c][0] = vel[c][1] = 0;
        front[c] = true; frozen[c] = false; lines[c].clear(); box[c].clear(); net[c].me = c; t[c].role = NOBODY;
    }
    t_delay = 21; t_jitter = 15; t_loss = 3; t_error = 0; t_up = true; no_dress = 0;
}
static void Begin(int c, Role r) { who = c; Link l = {&net[c], c ? A : B, 0}; t[c].Start(r, l, game[c], legs, Looks(), Clock(c)); }
static void One(int c, int keys = 0) { who = c; t[c].Frame(Clock(c), keys, front[c], away[c]); }
static void Go(float seconds) {
    static const float pace[4] = {1.7f, 2.8f, 5.9f, 5.9f};
    for (int f = 0; f < seconds * 60; f++) {
        t_now += f % 3 ? 17 : 16;
        for (int c = 0; c < 2; c++) {
            if (!front[c]) away[c] += f % 3 ? 17 : 16;
            if (frozen[c]) continue;
            At(c, 0)[0] += vel[c][0] / 60; At(c, 0)[2] += vel[c][1] / 60;
            float d = Flat(At(c, 1), to[c]), g = walking[c] && d > 0.3f && speed[c] >= 0 ? pace[speed[c]] * ratio[c] : 0;
            sp[c] += (g - sp[c]) / 30;
            if (d > 0.05f) { At(c, 1)[0] += (to[c][0] - At(c, 1)[0]) / d * sp[c] / 60; At(c, 1)[2] += (to[c][2] - At(c, 1)[2]) / d * sp[c] / 60; }
            One(c);
        }
    }
}
static void Walk(int c, float x, float z) { vel[c][0] = x; vel[c][1] = z; }
static float Off(int pc) { return Flat(At(pc, 1), At(!pc, 0)); }   // the partner on this PC against the friend's real spot
static void Both(float apart) { World(apart); Begin(0, HOST); Begin(1, GUEST); Go(6); }

int main() {
    srand(5);
    t_now = 0xFFFE0000;   // the clock wraps to 0 on the way
    Both(10);
    Check("both start walking together, and each holds its own partner", t[0].follow.partner == P(0, 1) && t[1].follow.partner == P(1, 1) && held[0] == P(0, 1) && held[1] == P(1, 1));
    Check("only the guest gets the partner's look", !dressed[0] && dressed[1] == 1 && t[1].disguise.On());
    // Ten minutes: both walk, run, stop and turn, not at the same time.
    for (int i = 0; i < 10; i++) {
        Walk(0, 0, 1.7f); Go(8); Walk(1, 0, 1.7f); Go(12); Walk(0, 0, 0); Go(4); Walk(1, 1.7f, 0); Go(8);
        Walk(0, 0, -6.2f); Walk(1, 0, 0); Go(4); Walk(0, 0, -1.15f); Go(8); Walk(0, 0, 0); Walk(1, -1.7f, 0); Go(8); Walk(1, 0, -5.44f); Go(5); Walk(1, 0, 0); Go(4);
    }
    for (int c = 0; c < 2; c++) {
        auto& o = t[c].follow.off;
        printf("     PC %d: walking %.2f m off, running %.2f, standing %.2f, %d put on the path, %lu lost of %lu\n", c + 1, o[1].sum / o[1].n, o[2].n ? o[2].sum / o[2].n : 0,
               o[0].sum / o[0].n, places[c], t[c].follow.mirror.lost, t[c].follow.mirror.got);
        Check("  walking under 1.5 m, running under 3 m", o[1].n > 500 && o[2].n > 50 && o[1].sum / o[1].n < 1.5 && o[2].sum / o[2].n < 3);
        Check("  each partner stands where the friend really is", Off(c) < 1.5f);
    }
    One(0, KEY_END); Go(2);
    Check("host ends it: it lets go, closes, and says PASS", !t[0].role && !held[0] && Says(0, "RESULT: PASS"));
    Check("guest: told so, partner let go, own look back, still waiting", t[1].role && !held[1] && undressed[1] == 1 && Says(1, "Your friend ended it"));
    Begin(0, HOST); Go(8);
    Check("host starts again: both go on, the look too", held[0] && held[1] && dressed[1] == 2);
    One(1, KEY_END); One(0, KEY_END); Go(2);
    Check("both end it: everything is put back", !t[0].role && !t[1].role && !held[0] && !held[1] && undressed[1] == 2 && !walking[0] && !walking[1]);
    Check("no Steam ID in the log", !Says(0, "7656") && !Says(1, "7656"));

    Both(10); frozen[1] = true; front[1] = false; Walk(0, 0, 1.7f); int pl = places[0]; Go(20);
    Check("friend alt-tabs and their game stops: the partner stands still", held[0] == P(0, 1) && !walking[0] && places[0] == pl && Says(0, "stands still"));
    Walk(0, 0, 0); frozen[1] = false; front[1] = true; Go(10);
    Check("friend is back: both go on by themselves", held[0] && held[1] && Off(0) < 2 && Off(1) < 2);
    Check("their log says how long it stood still, and that it was alt-tab", Says(1, "This game stood still for 20.0 s. 20.0 s of that"));
    One(0, KEY_END); One(1, KEY_END); Go(1);
    Check("such a run does not pass on either PC", Says(0, "RESULT: NOT PASSED, your friend was silent") && Says(1, "RESULT: NOT PASSED, this game stood still"));

    Both(10); t[0].follow.off[1] = {30, 10, 4}; One(0, KEY_END); Go(1);
    Check("a short run is not finished, however far off they were", Says(0, "RESULT: NOT FINISHED"));
    Both(10); t[0].follow.off[1] = {900, 300, 4}; One(0, KEY_END); Go(1);
    Check("a minute of walking too far off is not passed", Says(0, "RESULT: NOT PASSED, 3.00 m off"));

    Both(300);
    Check("300 m apart: nobody is held, the log says how far", !held[0] && !held[1] && Says(0, "too far away") && Says(0, "300 m apart"));
    Check("but the guest already has the look", dressed[1] == 1);
    At(1, 0)[0] = At(1, 1)[0] = 25; Go(5);
    Check("they meet: it starts by itself", held[0] && held[1] && Off(0) < 2 && Off(1) < 2);
    At(1, 0)[0] = At(1, 1)[0] = 90; Go(1);
    Check("one goes over 50 m away: let go, nobody is put anywhere far", !held[0] && !held[1] && Flat(At(0, 1), At(0, 0)) < 50);

    Both(10); Set(1, 0, 0x18C, P(1, 0) + 0x1CC4); Walk(1, 0, 3); Go(5);
    Check("friend gets in a car: the partner stands still", held[0] && !walking[0] && Says(0, "your friend is not on foot"));
    Go(20);
    Check("friend drives off: the partner is let go", !held[0]);
    Both(10); manager[0][5] = 0; Go(1);
    Check("partner gone, as in a load: let go, not touched", !held[0] && t[0].role);
    manager[0][5] = P(0, 2); Go(5);
    Check("another partner after it: goes on with that one", held[0] == P(0, 2));
    Both(10); manager[0][5] = 0; Go(1); manager[0][4] = 0xDEAD0000; Go(5);
    Check("your own person is gone too, as in a load: nothing is read from them", !held[0] && t[0].role && Says(0, "no player"));
    manager[0][4] = P(0, 0); manager[0][5] = P(0, 1); Go(5);
    Check("both are back after the load: it goes on", held[0] == P(0, 1));
    Both(10); manager[1][5] = P(1, 2); Go(12);
    Check("guest gets another partner: old look back, then swapped again", undressed[1] == 1 && dressed[1] == 2);

    Both(10); One(0, KEY_HANDS); Go(3);
    Check("F9 lets go and stays off", !held[0] && held[1]);
    One(0, KEY_HANDS); Go(5);
    Check("F9 again goes on", held[0]);
    One(1, KEY_LOOKS); Go(1); bool off = undressed[1] == 1; One(1, KEY_LOOKS); Go(1);
    Check("F5 gives the guest their own look back, F5 again swaps", off && dressed[1] == 2);

    World(10); Begin(0, HOST); Begin(1, HOST); Go(6);
    Check("both pressed F3: nothing starts, and both are told", !held[0] && !held[1] && !dressed[0] && !dressed[1] && Says(0, "both pressed F3") && Says(1, "both pressed F3"));
    World(10); no_dress = "their bodies are not the same kind"; Begin(0, HOST); Begin(1, GUEST); Go(60);
    size_t n = 0, at = 0; while ((at = lines[1].find("Looks not swapped", at)) != std::string::npos) { n++; at++; }
    Check("the look cannot be swapped: said once, walking still works", n == 1 && held[1]);
    World(10); Begin(0, HOST); Go(5); One(0, KEY_END); Go(2);
    Check("no friend: ends cleanly", !t[0].role && Says(0, "never seen"));

    Both(10); Go(120); n = lines[0].size();
    printf("     the log grows by about %u KB in 10 minutes\n", (unsigned)(n * 5 / 1024));
    for (int i = 0; i < 2000; i++) { std::string r(i % 2 ? 36 : rand() % 1200 + 1, 0); for (char& c : r) c = (char)rand(); if (i % 2) { BYTE b[36]; Body x = {1, 1, {0, 0, 0}, {0, 1}, 0}; Pack(x, b); memcpy(&r[0], b, 8); } box[0].push_back({t_now, B, r}); }
    Go(3); printf("     right after the rubbish: held %d, not understood %lu, %.1f m from you\n", held[0] != 0, t[0].hello.bad, Flat(At(0, 1), At(0, 0))); Go(8);
    Check("2000 rubbish messages: thrown away, and it goes on", held[0] && t[0].hello.bad > 900 && Flat(At(0, 1), At(0, 0)) < 50);
    printf("%d failed\n", bad);
    return bad;
}
