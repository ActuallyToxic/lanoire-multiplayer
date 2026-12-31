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
#include "test_moves.h"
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
static float t_top;                            // like t_worst, but only while you were on the ladder or above it
static float t_worst, t_high, t_height;        // since the last Watch: the partner's worst distance from where you were 2 s ago, his highest point. The ladder's height
static float t_fence, t_near;                  // a fence is here; the nearest he came to it without jumping, being put over does not count
static bool t_hole;                            // there is a hole at the top of the ladder: who is over it on foot falls
static int t_fell;
static float t_past[600][3];                   // where you were, frame by frame
static int t_frame;
static void Watch() { t_worst = t_high = t_top = 0; m_farthest = 0; t_near = 99; t_fence = 1e6f; }
static void Fresh() {
    memset(body, 0, sizeof body);
    for (int i = 0; i < 2; i++) {
        Set(i, 0, (DWORD)vt); Set(i, 0xE40, (DWORD)body[i]); Set(i, 0x18C, (DWORD)body[i] + 0x1A60);
        float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, i * 3.0f, 5, 0, 1};
        memcpy(body[i] + 0x1A0, m, 64);
    }
    global = (DWORD)manager; manager[4] = (DWORD)body[0]; manager[5] = (DWORD)body[1];
    g_game = {(DWORD)&global, (DWORD)vt, (DWORD)&LivePlace};
    g_legs = {(DWORD)LiveGo, (DWORD)LiveSpeed, (DWORD)LiveStop, (DWORD)&LiveIdle, FakeMoves()};
    Set(0, 0x1A64, 7); Set(1, 0x1A64, 7); Set(1, 0xC8, 0x5000); t_worst = t_high = 0; t_height = 0;
    l_stops = l_places = 0; l_walk = l_frozen = t_hole = false; sp = 0; t_fell = 0;
}
static float Away3(const float* a, const float* b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }
static bool l_turns;                                       // the made-up game turns him when it is asked
// Seconds of play at 60 frames a second, the player going at vx, vz.
static void Go(float seconds, float vx, float vz, float vy = 0) {
    for (int f = 0; f < seconds * 60; f++) {
        t_now += f % 3 ? 17 : 16;
        P(0)[0] += vx / 60; P(0)[1] += vy / 60; P(0)[2] += vz / 60;
        memcpy(t_past[t_frame % 600], P(0), 12);
        static const float pace[4] = {1.7f, 2.8f, 5.9f, 5.9f};
        float d = Flat(P(1), l_to), g = l_walk && d > 0.3f && l_speed >= 0 ? pace[l_speed] * l_ratio : 0;
        bool foot = Read((DWORD)body[1] + 0x18C) == (DWORD)body[1] + 0x1A60 && !body[1][0x1A7C];
        sp += (g - sp) / 30;
        if (d > 0.05f && !l_frozen && foot) { P(1)[0] += (l_to[0] - P(1)[0]) / d * sp / 60; P(1)[2] += (l_to[2] - P(1)[2]) / d * sp / 60; }
        MoveFrame((DWORD)body[1], 1 / 60.0f, t_height);
        if (l_turns && m_who == (DWORD)body[1]) { float* m = (float*)(body[1] + 0x1A0); m[0] = m[10] = m_mind[1]; m[8] = m_mind[0]; m[2] = -m_mind[0]; m_who = 0; }
        Frame();
        const float* e = (const float*)(m_ladder + 0x70);
        if (t_hole && Read((DWORD)body[1] + 0x18C) == (DWORD)body[1] + 0x1A60 && Flat(P(1), e) < 0.35f && P(1)[1] > e[1] + t_height - 0.5f) { t_fell++; Set(1, 0x18C, (DWORD)body[1] + 0x1860); Set(1, 0x1870, 0); }
        if (t_frame >= 121) {
            const float *w = t_past[(t_frame - 120) % 600], *p = P(1);
            t_worst = fmaxf(t_worst, sqrtf((p[0] - w[0]) * (p[0] - w[0]) + (p[1] - w[1]) * (p[1] - w[1]) + (p[2] - w[2]) * (p[2] - w[2])));
        }
        if (t_frame >= 121 && t_past[(t_frame - 120) % 600][1] > e[1] + 0.3f) t_top = fmaxf(t_top, Away3(P(1), t_past[(t_frame - 120) % 600]));
        t_high = fmaxf(t_high, P(1)[1]);
        if (!body[1][0x1A7C]) t_near = fminf(t_near, fabsf(P(1)[2] - t_fence));
        t_frame++;
    }
}
// You jump a fence yourself, the way the game does it: 1.2 s, 3 m on, 2 m up. What it has about the jump is filled in like in the game.
alignas(16) static BYTE t_system[0x180];
static void Jump(float dir = 1, float before = 1.7f) {
    float at[3];
    Go(0.2f, 0, before * dir);                              // a run-up
    memcpy(at, P(0), 12);
    t_fence = at[2] + 1.5f * dir;
    memset(t_system, 0, sizeof t_system);
    for (int i = 0; i < 4; i++) { ((float*)(t_system + 0x30 * i))[2] = dir * i; }   // metres from where you stand, not places
    t_system[0x120] = 4;
    *(DWORD*)(t_system + 0x12C) = (DWORD)m_section;
    Set(0, 0x165C, (DWORD)t_system);
    body[0][0x1A7C] = 1;
    for (int f = 1; f <= 72; f++) {
        float k = f / 72.0f;
        P(0)[1] = at[1] + 8 * k * (1 - k); P(0)[2] = at[2] + 3 * k * dir;
        Go(0.016f, 0, 0);
    }
    body[0][0x1A7C] = 0;
    Set(0, 0x165C, 0);
}
// You get on a ladder, climb to one height after another, and get off at the end: at the top, at the bottom, or let go in between.
static void Climb(float height, float from, const float* stops, int n) {
    BYTE* c = body[0] + 0x16D0;
    m_anchor = 2.2f;
    float up = from, y0 = P(0)[1], foot = y0 + (from > 0 ? -height : m_anchor), z0 = P(0)[2];   // foot: the ladder's spot
    t_height = height;
    t_hole = from > 0;
    float* e = (float*)(m_ladder + 0x70);
    e[0] = P(0)[0]; e[1] = foot; e[2] = z0 + 0.6f;
    Set(0, 0x18C, (DWORD)c); *(DWORD*)(c + 0x28) = (DWORD)m_ladder; *(DWORD*)(c + 0x20) = 0x13; *(float*)(c + 0x34) = up;
    for (int i = 1; i <= 60; i++) { float k = i / 60.0f; P(0)[1] = y0 + (foot + from - y0) * k; P(0)[2] = z0 + 0.6f * k; Go(0.016f, 0, 0); }   // getting on: from below up to its spot, from the top out over the hole
    for (int i = 0; i < n; i++) {
        *(DWORD*)(c + 0x20) = stops[i] > up ? UP : DOWN;
        while (fabsf(stops[i] - up) > 0.011f) { up += (stops[i] > up ? 1.2f : -1.2f) / 60; *(float*)(c + 0x34) = up; P(0)[1] = foot + up; Go(0.016f, 0, 0); }
        *(DWORD*)(c + 0x20) = STILL;
        if (i < n - 1) Go(2, 0, 0);
    }
    if (up > height - 0.1f || up < 0.1f) { *(DWORD*)(c + 0x20) = up < 0.1f ? OFF_BOTTOM : OFF_TOP; Go(0.4f, 0, 0); P(0)[1] = foot + (up < 0.1f ? -m_anchor : height); }
    Set(0, 0x18C, (DWORD)body[0] + 0x1A60);
}
static void Press(int k) { t_key[k] = true; Go(0.05f, 0, 0); t_key[k] = false; Go(0.05f, 0, 0); }
static bool Next() { return g_live && Flat(P(0), P(1)) < 0.8f && fabsf(P(0)[1] - P(1)[1]) < 0.1f; }   // right next to you

int main() {
    bool faces = true;
    DWORD b = (DWORD)body[1];
    Fresh();
    Press(VK_F2);
    Check("F2 starts it and holds the partner", g_live && Held() == b);
    Go(3, 0, 0);
    Check("you stand: the partner comes, but not into you", Flat(P(0), P(1)) < 0.8f && Flat(P(0), P(1)) > 0.5f);
    Go(4, 0, 1.7f); Watch();
    Go(26, 0, 1.7f); Go(20, 0, 6.2f); Go(4, 0, 0);
    printf("     walk, run, stop: worst %.2f m from the right spot, longest step in one frame %.2f m\n", t_worst, m_farthest);
    Check("he is always within 1 m of the right spot, and no step in one frame is longer than 0.2 m", t_worst < 1 && m_farthest < 0.2f);
    Go(20, 1.7f, 0); Go(20, 6.2f, 0); Go(8, 0, 0);
    printf("     walking %.2f m off on average, running %.2f, standing %.2f, orders %d, moved %.0f m by us\n", g_follow.off[1].sum / g_follow.off[1].n, g_follow.off[2].sum / g_follow.off[2].n,
           g_follow.off[0].sum / g_follow.off[0].n, g_follow.orders, g_follow.pushed);
    Check("walking under 0.2 m off, running under 0.4 m", g_follow.off[1].n > 200 && g_follow.off[2].n > 150 && g_follow.off[1].sum / g_follow.off[1].n < 0.2 && g_follow.off[2].sum / g_follow.off[2].n < 0.4);
    Check("they stop next to you, the legs too, and nobody was put anywhere", !l_walk && !l_places && Next());
    Check("messages: about 20 a second, one in 50 lost", g_follow.mirror.got > 1800 && g_follow.mirror.lost > 30 && g_follow.mirror.lost < 50 && !g_follow.mirror.late);
    static BYTE path[0x200];                                   // the game's path object, only its state matters
    Go(3, 0, 6.2f);
    float ahead = Flat(l_to, g_follow.mirror.last);
    Set(1, 0xE40 + 0x1A0, (DWORD)path); *(int*)(path + 0xEC) = -1; Go(0.3f, 0, 6.2f);
    Check("no way there: the next order goes to a spot the other player really stood on", ahead > 1.5f && g_follow.failed > 0 && Flat(l_to, g_follow.mirror.last) < 1.5f);
    int f = g_follow.failed;
    *(int*)(path + 0xEC) = 2; Go(3, 0, 6.2f);
    Check("a good path changes nothing", g_follow.failed == f && Flat(l_to, g_follow.mirror.last) > 1.5f);
    Set(1, 0xE40 + 0x1A0, 0); Go(6, 0, 1.7f);
    int s = l_places;
    l_frozen = true; Watch(); Go(7, 0, 1.7f); Go(4, 0, 6.2f);
    printf("     legs that do not move at all: worst %.2f m from the right spot, longest step %.2f m\n", t_worst, m_farthest);
    Check("he cannot walk, at a corner or a door: he is moved along all the same, without a jump in place", t_worst < 1.2f && m_farthest < 0.2f && l_places == s);
    l_frozen = false; Go(5, 0, 1.7f);
    s = l_places;
    P(1)[0] += 20; Go(0.1f, 0, 1.7f);
    Check("20 metres off: put there at once, one time", l_places == s + 1 && g_follow.far_ == 1);
    Press(VK_F7); Press(VK_F8);
    Check("F7 and F8 do nothing meanwhile", g_live && g_mode == OFF && l_places == s + 1);
    Set(0, 0x18C, (DWORD)body[0] + 0x1CC4); Go(4, 0, 10); int sets = m_sets; Go(1, 0, 10);
    Check("you drive: they stand still and are not moved", g_live && !l_walk && m_sets == sets);
    P(0)[2] -= 50; Set(0, 0x18C, (DWORD)body[0] + 0x1A60); Go(6, 0, 1.7f);
    Check("you are back on foot: they go on", g_live && l_walk && Flat(P(0), P(1)) < 4);
    s = l_stops; Press(VK_F2);
    Check("F2 ends it, stops them and lets go", !g_live && !Held() && l_stops > s);
    int go = g_follow.orders; sets = m_sets; Go(3, 0, 1.7f);
    Check("after that nothing is ordered and nobody is moved", g_follow.orders == go && m_sets == sets);

    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Press(VK_F9);
    Check("F9 ends it and lets go, and does not hold again", !g_live && !Held());
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); P(0)[2] += 200; Go(4, 0, 0);
    Check("200 metres apart at once: not let go, put near you", g_live && Held() == b && Flat(P(0), P(1)) < 3);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); manager[5] = 0; Go(1, 0, 0);
    Check("partner gone, as in a load: ends without touching them", !g_live && !Held());
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Set(1, 0xE40, 0); s = l_stops; sets = m_sets; Go(1, 0, 0);
    Check("broken movement part: ends without touching it", !g_live && !Held() && l_stops == s && m_sets == sets);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Set(1, 0x18C, b + 0x1CC4); sets = m_sets; Go(7, 0, 0);
    Check("partner in a car: not moved, let go after 5 seconds", !g_live && !Held() && m_sets == sets);
    Fresh(); g_legs.moves = {}; Press(VK_F2); Go(4, 0, 1.7f); Go(3, 0, 0);
    Check("the new functions are not there: he still walks after you", g_live && !m_sets && Flat(P(0), P(1)) < 2); Press(VK_F2);

    // Fences: he jumps when you did, from the same spot.
    int jumped = 0, wrong = 0, moved = 0; float worst = 0, step = 0;
    for (int i = 0; i < 24; i++) {
        float v = i % 3 == 0 ? 1.7f : i % 3 == 1 ? 2.8f : 5.9f;
        Fresh(); Press(VK_F2); Go(4 + i * 0.013f, 0, v); Watch();
        Jump(1, v); if (i % 2) Go(0.4f, 0, v); else Go(3, 0, v);
        Go(4, 0, 0);
        jumped += g_follow.jumps; moved += g_follow.carried + g_follow.own; worst = fmaxf(worst, t_worst); step = fmaxf(step, m_farthest);
        wrong += m_wrong || m_jumps != 1 || l_places || !Next() || t_high < 6.8f;
        Press(VK_F2);
    }
    printf("     24 fences: jumped with you %d, only moved over %d, worst %.2f m from where you were 2 s before, longest step %.2f m\n", jumped, moved, worst, step);
    Check("you jump 24 fences: he makes every jump at the same moment, never more than a metre off", jumped == 24 && !moved && !wrong && worst < 1);
    wrong = 0;
    for (int i = 0; i < 10; i++) {
        Fresh(); Press(VK_F2); Go(4, 0, 1.7f);
        Jump(); Go(i * 0.3f, 0, 1.7f); Jump(-1); Go(5, 0, 0);
        wrong += m_wrong || g_follow.jumps != 2 || l_places || !Next();
        Press(VK_F2);
    }
    Check("over and back, 10 times: he makes both jumps every time", !wrong);
    for (int k = 0; k < 3; k++) {
        Fresh(); Press(VK_F2); Go(4, 0, 2.8f); Watch();
        (k == 0 ? m_no_jump : k == 1 ? m_other_jump : m_refuse) = true;
        Jump(1, 2.8f); Go(1.5f, 0, 0); bool waits = P(1)[2] < t_fence && !l_places && !l_walk; Go(2, 0, 2.8f); Go(4, 0, 0);
        printf("     %s: never nearer to the fence than %.2f m, highest %.2f\n", k == 0 ? "no jump found" : k == 1 ? "another jump found" : "the game refuses", t_near, t_high);
        Check("  then he waits in front of it, is put on the other side when you are down, and goes on", waits && !m_jumps && g_follow.carried == 1 && !m_wrong && t_near > 1 && t_high < 5.5f && l_places == 1 && Next());
        Press(VK_F2);
    }
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Set(1, 0x6FC, 0x77); Set(1, 0xFE0, 0); Jump(); Go(3, 0, 0);
    Check("what the game kept for its own jumps is put back", m_jumps == 1 && Read(b + 0x6FC) == 0x77 && !Read(b + 0xFE0));
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); body[1][0x1A7C] = 1; sets = m_sets; s = l_stops; int orders = g_follow.orders; Go(1, 0, 1.7f);
    Check("he jumps by himself: nobody moves or stops him", m_sets == sets && l_stops == s && g_follow.orders == orders);
    body[1][0x1A7C] = 0; Go(3, 0, 1.7f); Go(4, 0, 0);
    Check("  and after it he goes on", g_follow.own == 1 && Next());
    body[1][0x1A7C] = 1; Go(4.5f, 0, 1.7f); sets = m_sets; Go(4, 0, 1.7f);
    Check("a jump that never ends: after 4 seconds he is moved again", m_sets > sets + 20 && g_follow.own == 2 && Flat(P(0), P(1)) < 4);
    body[1][0x1A7C] = 0; Go(4, 0, 0);
    Press(VK_F2);

    // Ladders and drain pipes, 5 m.
    static const float up[] = {5}, down[] = {0}, part[] = {2, 3.5f, 1, 5}, half[] = {2.5f};
    static const struct { const char* name; float from; const float* stops; int n; } kClimbs[] = {{"up", 0, up, 1}, {"down", 5, down, 1}, {"up, stop, up, down, up to the top", 0, part, 4}};
    for (auto& k : kClimbs) {
        Fresh(); P(0)[1] = P(1)[1] = k.from ? 10 : 5; Press(VK_F2); Go(4, 0, 1.7f); Go(3, 0, 0); Watch();
        Climb(5, k.from, k.stops, k.n); Go(1, 0, 1); Go(4, 0, 0);
        printf("     ladder %s: got on %d times, fell %d times, worst %.2f m off, %.2f with the step off at the bottom, which is one jump of 2.2 m here\n", k.name, m_climbs, t_fell, t_top, t_worst);
        Check("  he is on it with you, does the same, and ends next to you", m_climbs == 1 && g_follow.climbs == 1 && !t_fell && !m_changes && !m_wrong && !l_places && t_top < 1.1f && t_worst < 2.4f && Next());
        Press(VK_F2);
    }
    Fresh(); Press(VK_F2); Go(4, 0, 0); Watch(); Climb(5, 0, half, 1); P(0)[1] = 5; Go(1, 0, 1); Go(6, 0, 0);
    printf("     climbs %d changes %d wrong %d, %.2f m away, %.2f and %.2f up, state %lx\n", m_climbs, m_changes, m_wrong, Flat(P(0), P(1)), P(0)[1], P(1)[1], Read(b + 0x18C) - b);
    Check("you let go half way up: he comes off too", m_climbs == 1 && m_changes == 1 && !m_wrong && Next());
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 0); Ladders(false); Watch(); Climb(5, 0, up, 1); Go(1, 0, 1); Go(4, 0, 0);
    Check("the ladder is not there: not on another one, counted once, moved up along your path", !m_climbs && g_follow.unclimbed == 1 && t_worst < 1.1f && Next());
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 0); Ladders(false); Climb(5, 0, half, 1);
    Set(0, 0x18C, (DWORD)body[0] + 0x16D0); Go(0.2f, 0, 0); int none = m_climbs; Ladders(true); Go(1.5f, 0, 0);
    Check("the ladder is there a moment later: he tries again while you are still on it", !none && m_climbs == 1 && !g_follow.unclimbed && Read(b + 0x18C) == b + 0x16D0 && !m_wrong);
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 0); Climb(5, 0, half, 1);
    Set(0, 0x18C, (DWORD)body[0] + 0x16D0); Go(1.2f, 0, 0);
    bool ours = body[1][0x16D0 + 0x8A] & 4; Press(VK_F2);
    Check("F2 while he is on it: the game goes on with him by itself", ours && !g_live && !(body[1][0x16D0 + 0x8A] & 4));

    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Watch();
    for (int i = 0; i < 12; i++) { P(0)[1] += 0.17f; Go(0.3f, 0, 0.9f); }   // a stair: up 0.17 m, then on
    Go(4, 0, 1.7f); Go(4, 0, 0);
    Check("a stair: he goes up with you, and it is not a jump", !g_follow.mirror.hops && !m_jumps && !g_follow.carried && t_worst < 0.8f && Next());
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 1.7f); Go(4, 0, 0); Watch();
    Set(0, 0x18C, (DWORD)body[0] + 0x1860); Go(1, 0, 2, -4); Go(3, 0, 0); bool lies = Down(b);
    Set(0, 0x18C, (DWORD)body[0] + 0x1A60); Go(4, 0, 1.7f); Go(5, 0, 0);
    printf("     fall: he fell %d times, was put on his feet %d times, worst %.2f m off\n", m_falls, g_follow.raised, t_worst);
    Check("you fall 4 m down: he falls with you, comes down with you, and is up when you are", g_live && lies && m_falls == 1 && g_follow.falls == 1 && !m_limps && !l_places && t_worst < 3 && Next() && !m_wrong);
    Press(VK_F2);
    Fresh(); Set(0, 0x9DC, 0x42C80000); Set(0, 0x9E0, 0x42C80000); Set(1, 0x9E0, 0x42C80000); Press(VK_F2); Go(4, 0, 1.7f); Set(0, 0x9E0, 0); Go(20, 0, 0);
    bool stays = Down(b) && *(float*)(b + 0x9E0) == 100; int fell_ = m_falls;
    Set(0, 0x9E0, 0x42C80000); P(0)[2] += 30; Go(5, 0, 0);
    Check("you die: he goes down once, stays down, and is not hurt by it", stays && fell_ == 1 && m_limps == 1 && g_follow.deaths == 1 && !m_wrong);
    Check("  you live again 30 m away: he is on his feet, next to you", !Down(b) && Next() && g_follow.raised == 1 && m_falls == 1 && l_places == 1);
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 0); m_no_getup = true; Set(1, 0x18C, b + 0x1860); Go(5, 0, 1); bool still_ = Down(b); Go(3, 0, 1); Go(3, 0, 0);
    Check("he falls and does not get up by himself: after 6 seconds he is put on his feet", still_ && !Down(b) && g_follow.raised == 1 && Next() && !m_wrong);
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 0); Set(1, 0x18C, b + 0x1B18); Go(2, 0, 0); bool acts = Acting(b); Go(2, 0, 1.7f); Go(2, 0, 0);
    Check("a small scene of his goes on while you stand, and ends when you walk on", acts && !Acting(b) && g_follow.acts == 1 && Next() && !l_places && !m_wrong);
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 0);
    static const float kLooks[4] = {1.5f, -1.5f, 3.0f, 0.2f};
    for (int k = 0; k < 8; k++) {
        float a = kLooks[k & 3], near_ = k < 4 ? 0.21f : 0.01f;       // first a game that does not do what it is asked, then one that does
        l_turns = k > 3;
        float* m = (float*)(body[0] + 0x1A0); m[0] = m[10] = cosf(a); m[8] = sinf(a); m[2] = -sinf(a); Go(5, 0, 0);
        float* h = (float*)(b + 0x1A0);
        printf("     you look at %.2f, he at %.2f\n", a, atan2f(h[8], h[10]));
        faces &= fabsf(sinf(atan2f(h[8], h[10]) - a)) < near_ && cosf(atan2f(h[8], h[10]) - a) > 0 && fabsf(h[0] * h[8] + h[2] * h[10]) < 0.001f && fabsf(h[5] - 1) < 0.001f;
    }
    Check("he looks where you look", faces && g_follow.asked >= 8);
    l_turns = false;
    Press(VK_F2);
    Fresh(); Press(VK_F2); Go(4, 0, 0); Set(1, 0x18C, b + 0x1860); P(1)[2] += 3.5f; sets = m_sets; Go(4, 0, 0);
    Check("a car knocks him down: nobody pulls at him while he lies there", g_live && m_sets == sets && g_follow.knocked == 1);
    Set(1, 0x18C, b + 0x1A60); Watch(); Go(1, 0, 0);
    printf("     back to you after it in under a second, longest step %.2f m\n", m_farthest);
    Check("  he is up: he comes back quickly, but not in one step", m_farthest < 0.25f && Next() && !l_places);
    Press(VK_F2);
    Fresh(); Set(0, 0x9DC, 0x42C80000); Set(0, 0x9E0, 0x42C80000); Set(1, 0x9E0, 0x42C80000); Press(VK_F2); Go(4, 0, 1.7f);
    Set(0, 0x18C, (DWORD)body[0] + 0x1860); Go(3, 0, 0); Set(0, 0x9E0, 0); Go(5, 0, 0);
    Check("you fall and then die: one death, no fall", g_follow.deaths == 1 && !g_follow.falls && !m_wrong);
    Press(VK_F2);
    Fresh(); Set(0, 0x18C, 0); Press(VK_F2);
    Check("does not start when you are not on foot", !g_live && !Held());
    printf("%d failed\n", bad);
    return bad;
}
