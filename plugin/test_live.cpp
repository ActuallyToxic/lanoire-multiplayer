// Runs the real F2 code of move.cpp, frame by frame, on made-up people, with a made-up clock and keyboard.
#include <windows.h>
static DWORD t_now = 0xFFFF0000;      // wraps to 0 during the test
static bool t_key[256];
static DWORD WINAPI FakeTick() { return t_now; }
static SHORT WINAPI FakeKey(int k) { return t_key[k] ? (SHORT)0x8000 : 0; }
static DWORD WINAPI FakePid(HWND, DWORD* p) { *p = GetCurrentProcessId(); return 1; }
#define GetTickCount FakeTick
#define GetAsyncKeyState FakeKey
#define GetWindowThreadProcessId FakePid
#define MessageBeep(x) ((void)0)
#include "move.cpp"
#include <math.h>
#include <stdio.h>

static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }

alignas(16) static BYTE body[2][0x2400];
static DWORD vt[4], manager[8], global;
static float l_to[3], l_ratio, sp;
static int l_speed, l_stops, l_places;
static bool l_walk, l_frozen;
extern "C" {
static DWORD l_fresh;                          // since when the spot to go to is the same
void __cdecl GotGo(const float* to) { if (!l_walk || memcmp(l_to, to, 12)) l_fresh = t_now; memcpy(l_to, to, 12); l_walk = true; }
void __cdecl GotSpeed(int s, float r) { l_speed = s; l_ratio = r; }
void __cdecl GotStop() { l_walk = false; l_stops++; }
void LiveGo(); void LiveSpeed(); void LiveStop();
}
__asm__(".intel_syntax noprefix\n"
        ".globl _LiveGo\n_LiveGo:\n push dword ptr [esp+4]\n call _GotGo\n add esp, 4\n ret 36\n"
        ".globl _LiveSpeed\n_LiveSpeed:\n push dword ptr [esp+8]\n push ecx\n call _GotSpeed\n add esp, 8\n ret 8\n"
        ".globl _LiveStop\n_LiveStop:\n call _GotStop\n ret\n.att_syntax prefix\n");
static void __attribute__((thiscall)) LiveIdle(DWORD, DWORD, DWORD) {}
static float* P(int i) { return (float*)(body[i] + 0x1D0); }
static void __attribute__((thiscall)) LivePlace(DWORD who, const float* m, int, int, int, int, int, int, int) {
    l_places++;
    memcpy((void*)(who + 0x1A0), m, 64);
}
static void Set(int i, DWORD off, DWORD v) { *(DWORD*)(body[i] + off) = v; }
// A made-up fence across the way at z = t_fence. The partner jumps it like the real one did on 2026-12-30: 0.4 s up, 1 s nearly still
// on top, 0.4 s down. THEORY, not seen in the game: a stop in the middle breaks the jump, and they are back where they began.
static float t_fence, t_from[3];
static int t_jump, t_jumps, t_broken;          // frame of the jump, 0: none
static void Fence(float before) {
    float* p = P(1);
    if (!t_jump && t_fence && l_walk && before < t_fence && p[2] >= t_fence) { t_jump = 1; memcpy(t_from, p, 12); t_from[2] = before; l_stops = 0; }
    if (!t_jump) { if (t_fence && before < t_fence && p[2] >= t_fence) p[2] = before; return; }   // a fence stops who only rolls on
    if (l_stops) { t_broken++; t_jump = 0; memcpy(p, t_from, 12); p[2] -= 0.6f; return; }
    float s = t_jump++ / 60.0f, up = s < 0.4f ? s / 0.4f : s < 1.4f ? 1 : s < 1.8f ? (1.8f - s) / 0.4f : 0;
    p[0] = t_from[0];
    p[1] = t_from[1] + 2.08f * up;
    p[2] = t_from[2] + (s < 0.4f ? s * 2 : s < 1.4f ? 0.8f + (s - 0.4f) * 0.2f : 1 + (s - 1.4f) * 3);
    if (s >= 1.8f) { t_jump = 0; t_jumps++; p[1] = t_from[1]; }
}
// Another made-up fence, a guess at what went wrong in the third test on two PCs: the partner only starts to jump when he had the same spot to go to
// for 0.4 s, else he stays in front of it. THEORY too. Works in both directions. t_solid: he never gets over by himself.
static float t_wall[2];
static bool t_solid;
static int t_over, t_side;
static bool Wall(float before) {
    float* p = P(1);
    for (float w : t_wall) {
        if (t_over || !w || (before < w) == (p[2] < w)) continue;
        t_side = before < w ? 1 : -1;
        if (!t_solid && l_walk && t_now - l_fresh >= 400) { t_over = 1; memcpy(t_from, p, 12); l_stops = 0; }
        p[2] = before;
    }
    if (!t_over) return false;
    if (l_stops) { t_broken++; t_over = 0; memcpy(p, t_from, 12); p[2] = before - t_side * 0.6f; p[1] = t_from[1]; return true; }
    float s = t_over++ / 60.0f, up = s < 0.4f ? s / 0.4f : s < 1.4f ? 1 : s < 1.8f ? (1.8f - s) / 0.4f : 0;
    p[0] = t_from[0];
    p[1] = t_from[1] + 2.08f * up;
    p[2] = t_from[2] + t_side * (0.05f + (s < 0.4f ? s * 2 : s < 1.4f ? 0.8f + (s - 0.4f) * 0.2f : 1 + (s - 1.4f) * 3));
    if (s >= 1.8f) { t_over = 0; t_jumps++; p[1] = t_from[1]; }
    return true;
}
static void Fresh() {
    memset(body, 0, sizeof body);
    for (int i = 0; i < 2; i++) {
        Set(i, 0, (DWORD)vt); Set(i, 0xE40, (DWORD)body[i]); Set(i, 0x18C, (DWORD)body[i] + 0x1A60);
        float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, i * 3.0f, 5, 0, 1};
        memcpy(body[i] + 0x1A0, m, 64);
    }
    global = (DWORD)manager; manager[4] = (DWORD)body[0]; manager[5] = (DWORD)body[1];
    g_game = {(DWORD)&global, (DWORD)vt, (DWORD)&LivePlace};
    g_legs = {(DWORD)LiveGo, (DWORD)LiveSpeed, (DWORD)LiveStop, (DWORD)&LiveIdle};
    t_fence = 0; t_jump = t_jumps = t_broken = 0;
    t_wall[0] = t_wall[1] = 0; t_solid = false; t_over = 0;
    l_stops = l_places = 0; l_walk = l_frozen = false; sp = 0;
}
// Seconds of play at 60 frames a second, the player going at vx, vz.
static void Go(float seconds, float vx, float vz) {
    for (int f = 0; f < seconds * 60; f++) {
        t_now += f % 3 ? 17 : 16;
        P(0)[0] += vx / 60; P(0)[2] += vz / 60;
        static const float pace[4] = {1.7f, 2.8f, 5.9f, 5.9f};
        float z = P(1)[2], d = Flat(P(1), l_to), g = l_walk && d > 0.3f && l_speed >= 0 ? pace[l_speed] * l_ratio : 0;
        sp += (g - sp) / 30;
        if (d > 0.05f && !l_frozen && !t_jump && !t_over) { P(1)[0] += (l_to[0] - P(1)[0]) / d * sp / 60; P(1)[2] += (l_to[2] - P(1)[2]) / d * sp / 60; }
        Fence(z);
        Wall(z);
        Frame();
    }
}
// You jump a fence yourself: up in 0.3 s, a moment on top, down on the other side.
static void Jump(float dir = 1) {
    float y = P(0)[1];
    for (int f = 1; f <= 66; f++) {
        float s = f / 60.0f;
        P(0)[1] = y + 2 * (s < 0.3f ? s / 0.3f : s < 0.8f ? 1 : s < 1.1f ? (1.1f - s) / 0.3f : 0);
        Go(0.016f, 0, 2.4f * dir);
    }
    P(0)[1] = y;
}
static void Press(int k) { t_key[k] = true; Go(0.05f, 0, 0); t_key[k] = false; Go(0.05f, 0, 0); }

int main() {
    DWORD b = (DWORD)body[1];
    Fresh();
    Press(VK_F2);
    Check("F2 starts it and holds the partner", g_live && Held() == b);
    Go(3, 0, 0);
    Check("you stand: the partner comes, but not into you", Flat(P(0), P(1)) < 3 && Flat(P(0), P(1)) > 0.4f);
    Go(30, 0, 1.7f); Go(20, 0, 6.2f); Go(2, 0, 0); Go(20, 1.7f, 0); Go(20, 6.2f, 0); Go(8, 0, 0);
    printf("     walking %.2f m off on average, running %.2f, standing %.2f, orders %d\n", g_follow.off[1].sum / g_follow.off[1].n, g_follow.off[2].sum / g_follow.off[2].n,
           g_follow.off[0].sum / g_follow.off[0].n, g_follow.orders);
    Check("walking under 1.5 m, running under 3 m", g_follow.off[1].n > 200 && g_follow.off[2].n > 150 && g_follow.off[1].sum / g_follow.off[1].n < 1.5 && g_follow.off[2].sum / g_follow.off[2].n < 3);
    Check("they stop next to you and nobody was put anywhere", !l_walk && !l_places && Flat(P(0), P(1)) < 1.5f);
    Check("messages: about 20 a second, one in 50 lost", g_follow.mirror.got > 1800 && g_follow.mirror.lost > 30 && g_follow.mirror.lost < 50 && !g_follow.mirror.late);
    Check("every run start is measured", g_follow.starts.n == 2 && g_follow.starts.quick == 2 && !g_follow.failed);
    static BYTE path[0x200];                                   // the game's path object, only its state matters
    Go(3, 0, 6.2f);
    float ahead = Flat(l_to, g_follow.mirror.last);
    Set(1, 0xE40 + 0x1A0, (DWORD)path); *(int*)(path + 0xEC) = -1; Go(0.3f, 0, 6.2f);
    Check("no way there: the next order goes to a spot the other player really stood on", ahead > 1.5f && g_follow.failed > 0 && Flat(l_to, g_follow.mirror.last) < 1.5f);
    *(int*)(path + 0xEC) = 0; Go(0.5f, 0, 6.2f); int f = g_follow.failed;
    *(int*)(path + 0xEC) = 2; Go(3, 0, 6.2f);
    Check("a path still being worked on is counted, a good one changes nothing", g_follow.slow > 0 && g_follow.failed == f && Flat(l_to, g_follow.mirror.last) > 1.5f);
    Set(1, 0xE40 + 0x1A0, 0); Go(6, 0, 1.7f);
    int s = l_places;
    l_frozen = true; Go(7, 0, 1.7f);
    Check("stuck: the cures run, then they are put on your path", g_follow.cure.put > 0 && l_places > s);
    l_frozen = false; Go(5, 0, 1.7f);
    Check("and they go on", g_live && l_walk && Flat(P(0), P(1)) < 6);
    s = l_places; int put = g_follow.cure.put;
    P(1)[0] += 20; Go(0.4f, 0, 1.7f);
    Check("20 metres off: put on the path at once", l_places == s + 1 && g_follow.cure.put == put && g_follow.far_ == 1);
    Press(VK_F7); Press(VK_F8);
    Check("F7 and F8 do nothing meanwhile", g_live && g_mode == OFF && l_places == s + 1);
    Set(0, 0x18C, (DWORD)body[0] + 0x1CC4); Go(4, 0, 10);
    Check("you drive: they stand still", g_live && !l_walk);
    P(0)[2] -= 40; Set(0, 0x18C, (DWORD)body[0] + 0x1A60); Go(6, 0, 1.7f);
    Check("you are back on foot: they go on", g_live && l_walk);
    s = l_stops; Press(VK_F2);
    Check("F2 ends it, stops them and lets go", !g_live && !Held() && l_stops > s);
    int go = g_follow.orders; Go(3, 0, 1.7f);
    Check("after that nothing is ordered", g_follow.orders == go);

    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Press(VK_F9);
    Check("F9 ends it and lets go, and does not hold again", !g_live && !Held());
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); P(0)[2] += 200; Go(4, 0, 0);
    Check("200 metres apart at once: not let go, put near you", g_live && Held() == b && Flat(P(0), P(1)) < 3);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); manager[5] = 0; Go(1, 0, 0);
    Check("partner gone, as in a load: ends without touching them", !g_live && !Held());
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Set(1, 0xE40, 0); s = l_stops; Go(1, 0, 0);
    Check("broken movement part: ends without touching it", !g_live && !Held() && l_stops == s);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Set(1, 0x18C, b + 0x1CC4); Go(7, 0, 0);
    Check("partner in a car: let go after 5 seconds", !g_live && !Held());
    int jumps = 0, broken = 0, puts = 0, said = 0;
    for (int i = 0; i < 12; i++) {                             // walking or running up to it, each time a little later
        Fresh(); Press(VK_F2); Go(4 + i * 0.03f, 0, i % 2 ? 5.9f : 1.7f);
        t_fence = P(0)[2] + 0.3f;
        Jump(); Go(i % 3 ? 3 : 0.5f, 0, i % 2 ? 5.9f : 1.7f); Go(6, 0, 0);
        jumps += t_jumps; broken += t_broken; puts += l_places; said += g_follow.jumps;
        if (Flat(P(0), P(1)) > 1.6f || P(1)[2] < t_fence) broken += 100;
        Press(VK_F2);
    }
    printf("     12 fences: jumped %d, broken off %d, put on the path %d times, noticed %d\n", jumps, broken, puts, said);
    Check("fences: the partner jumps every one after you, none is broken off, nobody is put anywhere", jumps == 12 && !broken && !puts && said == 12);

    // Fences he only gets over when he is left alone.
    int over = 0, wrong = 0; broken = puts = said = 0;
    for (int i = 0; i < 24; i++) {
        float v = i % 3 == 0 ? 1.7f : i % 3 == 1 ? 2.8f : 5.9f;
        Fresh(); Press(VK_F2); Go(4 + i * 0.03f, 0, v);
        t_wall[0] = P(0)[2] + 0.3f;
        Jump(); Go(i % 2 ? 3 : 0.4f, 0, v); Go(9, 0, 0);
        over += t_jumps; broken += t_broken; puts += g_follow.helped; said += g_follow.crossed;
        wrong += !g_live || Flat(P(0), P(1)) > 1.6f || P(1)[2] < t_wall[0] || fabsf(P(1)[1] - P(0)[1]) > 0.1f;
        Press(VK_F2);
    }
    printf("     24 fences and you stop: jumped %d, broken off %d, put over %d times, over alone %d, ended in the wrong place %d\n", over, broken, puts, said, wrong);
    Check("you jump and stop behind it: he jumps every fence himself and ends next to you", over == 24 && !broken && !puts && said == 24 && !wrong);

    // The same while you keep going, which is what the players did in the third test. Then the old steering always had a new spot.
    over = broken = puts = wrong = 0; int far_puts = 0; float behind = 0;
    for (int i = 0; i < 24; i++) {
        float v = i % 3 == 0 ? 1.7f : i % 3 == 1 ? 2.8f : 5.9f;
        Fresh(); Press(VK_F2); Go(4 + i * 0.03f, 0, v);
        t_wall[0] = P(0)[2] + 0.3f;
        Jump(); Go(9, 0, v);
        over += t_jumps; broken += t_broken; puts += g_follow.helped; far_puts += g_follow.far_;
        behind += Flat(P(0), P(1)) / v / 24;                   // in seconds. 2 is right here
        wrong += !g_live || P(1)[2] < t_wall[0] || fabsf(P(1)[1] - P(0)[1]) > 0.1f;
        Press(VK_F2);
    }
    printf("     24 fences and you go on: jumped %d, broken off %d, put over %d, put on the path %d, still on the wrong side %d, %.1f s behind you at the end\n", over, broken, puts, far_puts, wrong, behind);
    Check("you jump and keep going: he jumps every fence himself and catches up", over == 24 && !broken && !puts && !far_puts && !wrong && behind < 3.5f);

    puts = wrong = far_puts = 0;
    for (int i = 0; i < 6; i++) {
        Fresh(); Press(VK_F2); Go(4 + i * 0.05f, 0, i % 2 ? 5.9f : 1.7f);
        t_wall[0] = P(0)[2] + 0.3f; t_solid = true;
        Jump(); Go(2, 0, 1.7f); Go(8, 0, 0);
        puts += g_follow.helped; far_puts += g_follow.far_;
        wrong += !g_live || Flat(P(0), P(1)) > 1.6f || P(1)[2] < t_wall[0];
        Press(VK_F2);
    }
    printf("     6 fences he cannot get over: put over %d times, put on the path %d times, ended in the wrong place %d\n", puts, far_puts, wrong);
    Check("a fence he cannot get over: put over once, within seconds", puts == 6 && !far_puts && !wrong);

    static BYTE noway[0x200];
    *(int*)(noway + 0xEC) = -4;
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); t_wall[0] = P(0)[2] + 0.3f; t_solid = true;
    Jump(); Set(1, 0xE40 + 0x1A0, (DWORD)noway); Go(3.6f, 0, 1.7f);
    Check("the game says there is no way over: put over at once", g_live && g_follow.helped == 1 && P(1)[2] > t_wall[0]);
    Set(1, 0xE40 + 0x1A0, 0); Press(VK_F2);

    wrong = 0; puts = 0;
    for (int i = 0; i < 10; i++) {                             // over and back, sooner or later
        Fresh(); Press(VK_F2); Go(4, 0, 1.7f);
        t_wall[0] = P(0)[2] + 0.3f;
        Jump(); Go(0.5f, 0, 1.7f); Go(i * 0.5f, 0, 0); Go(0.5f, 0, -1.7f); Jump(-1); Go(1, 0, -1.7f); Go(10, 0, 0);
        puts += g_follow.helped + g_follow.far_;
        wrong += !g_live || Flat(P(0), P(1)) > 1.6f || P(1)[2] > t_wall[0];
        Press(VK_F2);
    }
    printf("     over and back, 10 times: put somewhere %d times, ended in the wrong place %d\n", puts, wrong);
    Check("you jump over and back: he ends on your side, never put", !wrong && !puts);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f);
    t_wall[0] = P(0)[2] + 0.3f;
    Go(1.4f, 0, 0); l_frozen = true; Jump(); Go(0.3f, 0, 1.7f); Go(0.3f, 0, -1.7f); Jump(-1); Go(3.5f, 0, -1.7f); l_frozen = false; Go(5, 0, 0);
    Check("back before he could follow: he does not jump at all", g_live && g_follow.turned == 1 && !t_jumps && !g_follow.helped && P(1)[2] < t_wall[0] && Flat(P(0), P(1)) < 1.6f);
    Press(VK_F2);

    Fresh(); Press(VK_F2); Go(4, 0, 2.8f);
    t_wall[0] = P(0)[2] + 0.3f; Jump(); Go(1, 0, 2.8f); t_wall[1] = P(0)[2] + 0.3f; Jump(); Go(1, 0, 2.8f); Go(12, 0, 0);
    Check("two fences in a row: he jumps both", g_live && t_jumps == 2 && g_follow.crossed == 2 && !g_follow.helped && !g_follow.far_ && Flat(P(0), P(1)) < 1.6f);
    Press(VK_F2);

    // Up a wall 1.1 m high, like the one in the third test, and stop on it, or walk on.
    wrong = puts = 0;
    for (int i = 0; i < 6; i++) {
        Fresh(); Press(VK_F2); Go(4 + i * 0.03f, 0, 1.7f);
        t_wall[0] = P(0)[2] + 0.3f; t_solid = true;
        for (int f = 0; f < 60; f++) { P(0)[1] += 1.1f / 60 * (f < 30 ? 2 : 0); Go(0.016f, 0, 1.6f); }
        Go(i % 2 ? 3 : 0.8f, 0, 1.7f); Go(9, 0, 0);
        puts += g_follow.helped;
        wrong += !g_live || g_follow.mirror.hops != 1 || fabsf(P(1)[1] - P(0)[1]) > 0.1f || Flat(P(0), P(1)) > 1.6f;
        Press(VK_F2);
    }
    printf("     up a low wall, 6 times: put up %d times, ended in the wrong place %d\n", puts, wrong);
    Check("you jump up a low wall and stop there: he ends up there too", puts == 6 && !wrong);

    Fresh(); Press(VK_F2); Go(4, 0, 1.7f);
    for (int i = 0; i < 12; i++) { P(0)[1] += 0.17f; Go(0.3f, 0, 0.9f); }   // a stair: up 0.17 m, then on
    Go(4, 0, 1.7f);
    Check("a stair is not a jump", g_live && !g_follow.mirror.hops && !g_follow.crossed);
    Press(VK_F2);

    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Go(5, 0, 0);
    Set(0, 0x18C, (DWORD)body[0] + 0x16D0);
    for (int i = 0; i < 50; i++) { P(0)[1] += 0.1f; Go(0.1f, 0, 0); }
    Set(0, 0x18C, (DWORD)body[0] + 0x1A60); s = l_places; Go(2.2f, 0, 0);          // the messages come 1.4 s late here
    Check("you climbed 5 m up: they are sent after you, although they are right below", g_live && l_walk && fabsf(l_to[1] - P(0)[1]) < 0.1f && l_places == s);
    Set(1, 0x18C, b + 0x16D0); int orders = g_follow.orders, stops = l_stops;
    for (int i = 0; i < 90; i++) { P(1)[1] += 5.0f / 90; Go(0.1f, 0, 0); }
    Check("they climb for 9 s: not let go, not stopped, no orders", g_live && g_follow.orders == orders && l_stops == stops && Held() == b);
    Set(1, 0x18C, b + 0x1A60); Go(2, 0, 0); Go(6, 0, 1.7f);
    Check("up there they go on", g_live && g_follow.climbs == 1 && l_walk && !g_follow.cure.put && Flat(P(0), P(1)) < 5 && fabsf(P(0)[1] - P(1)[1]) < 0.1f);   // 2 s behind you, 3.4 m
    if (g_live) Press(VK_F2);
    // The second test on two PCs: the other player sank through the ground, 1 m/s, still "on foot", first standing and then running in circles.
    static BYTE none[0x200];
    *(int*)(none + 0xEC) = -4;
    for (int k = 0; k < 2; k++) {
        Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Go(4, 0, 0);
        Set(1, 0xE40 + 0x1A0, (DWORD)none); l_frozen = true;
        float up = P(1)[1];
        for (int i = 0; i < 300; i++) { P(0)[1] -= 0.1f; Go(0.1f, k && i > 80 ? 6 * sinf(i * 0.12f) : 0, k && i > 80 ? 6 * cosf(i * 0.12f) : 0); }
        printf("     sinking %s for 30 s: partner %.2f m lower, put somewhere %d times, stayed up %d times\n", k ? "and running" : "on the spot", up - P(1)[1], l_places, g_follow.sunk);
        Check("the other player sinks into the ground: the partner stays up and is not let go", g_live && !l_places && P(1)[1] == up && g_follow.sunk >= 1);
        P(0)[1] = up; P(0)[0] = P(1)[0]; P(0)[2] = P(1)[2] + 3;
        Set(1, 0xE40 + 0x1A0, 0); l_frozen = false; Go(3, 0, 1.7f); Go(4, 0, 0);
        Check("  back on the ground: they go on together", g_live && Flat(P(0), P(1)) < 1.6f);
        Press(VK_F2);
    }
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Go(4, 0, 0);
    Set(1, 0xE40 + 0x1A0, (DWORD)none); l_frozen = true;
    Set(0, 0x18C, (DWORD)body[0] + 0x1860); for (int i = 0; i < 10; i++) { P(0)[1] -= 0.4f; Go(0.1f, 0, 2); }
    Set(0, 0x18C, (DWORD)body[0] + 0x1A60); Go(4, 0, 1.7f); s = l_places; Go(6, 0, 0);
    Check("you dropped 4 m down where they find no way: after a while they are put next to you", g_live && l_places > 0 && fabsf(P(0)[1] - P(1)[1]) < 0.1f);
    Press(VK_F2);
    Fresh(); Set(0, 0x18C, 0); Press(VK_F2);
    Check("does not start when you are not on foot", !g_live && !Held());
    printf("%d failed\n", bad);
    return bad;
}
