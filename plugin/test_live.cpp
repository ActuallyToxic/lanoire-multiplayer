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
#include <stdio.h>

static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }

alignas(16) static BYTE body[2][0x2400];
static DWORD vt[4], manager[8], global;
static float l_to[3], l_ratio, sp;
static int l_speed, l_stops, l_places;
static bool l_walk, l_frozen;
extern "C" {
void __cdecl GotGo(const float* to) { memcpy(l_to, to, 12); l_walk = true; }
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
    l_stops = l_places = 0; l_walk = l_frozen = false; sp = 0;
}
// Seconds of play at 60 frames a second, the player going at vx, vz.
static void Go(float seconds, float vx, float vz) {
    for (int f = 0; f < seconds * 60; f++) {
        t_now += f % 3 ? 17 : 16;
        P(0)[0] += vx / 60; P(0)[2] += vz / 60;
        static const float pace[4] = {1.7f, 2.8f, 5.9f, 5.9f};
        float d = Flat(P(1), l_to), g = l_walk && d > 0.3f && l_speed >= 0 ? pace[l_speed] * l_ratio : 0;
        sp += (g - sp) / 30;
        if (d > 0.05f && !l_frozen) { P(1)[0] += (l_to[0] - P(1)[0]) / d * sp / 60; P(1)[2] += (l_to[2] - P(1)[2]) / d * sp / 60; }
        Frame();
    }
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
    Check("over 50 metres apart: let go", !g_live && !Held());
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); manager[5] = 0; Go(1, 0, 0);
    Check("partner gone, as in a load: ends without touching them", !g_live && !Held());
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Set(1, 0xE40, 0); s = l_stops; Go(1, 0, 0);
    Check("broken movement part: ends without touching it", !g_live && !Held() && l_stops == s);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Set(1, 0x18C, b + 0x1CC4); Go(7, 0, 0);
    Check("partner in a car: let go after 5 seconds", !g_live && !Held());
    Fresh(); Set(0, 0x18C, 0); Press(VK_F2);
    Check("does not start when you are not on foot", !g_live && !Held());
    printf("%d failed\n", bad);
    return bad;
}
