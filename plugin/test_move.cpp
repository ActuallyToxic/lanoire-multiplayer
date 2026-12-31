// Tests the partner-moving code on made-up people in memory. Nothing here touches the game.
#include "hold.h"
#include "place.h"
#include "support.h"
#include "walk.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

void Start() {}
static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }

static struct { DWORD self; float m[16]; int a[7]; bool aligned; int calls; } got;
static void __attribute__((thiscall, noinline)) FakePlace(DWORD self, const float* m, int a, int b, int c, int d, int e, int f, int g) {
    int v[7] = {a, b, c, d, e, f, g};
    got.self = self; memcpy(got.m, m, 64); memcpy(got.a, v, sizeof v); got.aligned = !((DWORD)m & 15); got.calls++;
}
static DWORD vt[4], other[4], manager[8], global;
alignas(16) static BYTE body[2][0x2000];
static DWORD P(int i) { return (DWORD)body[i]; }
static void Set(int i, DWORD off, DWORD v) { *(DWORD*)(body[i] + off) = v; }
static void Person(int i, float x, float y, float z, float turn) {
    memset(body[i], 0, sizeof body[i]);
    Set(i, 0, (DWORD)vt);
    Set(i, 0x18C, P(i) + 0x1A60);
    float m[16] = {cosf(turn), 0, -sinf(turn), 0, 0, 1, 0, 0, sinf(turn), 0, cosf(turn), 0, x, y, z, 1};
    memcpy(body[i] + 0x1A0, m, 64);
}
static void Fresh() {
    Person(0, 100, 20, -50, 0.7f); Person(1, 105, 20, -50, 2.0f);
    manager[4] = P(0); manager[5] = P(1); global = (DWORD)manager;
}

// Stand-ins for the game's walking functions. They note the registers and values, spoil the registers a function
// may change, and remove the same number of values from the stack as the real ones do.
extern "C" { DWORD w_esi, w_ecx, w_eax, w_args[9], w_n; void FakeGo(); void FakeSpeed(); void FakeStop(); }
__asm__(".intel_syntax noprefix\n"
        ".globl _FakeGo\n_FakeGo:\n mov [_w_esi], esi\n mov ecx, 9\n"
        "1: mov eax, [esp+ecx*4]\n mov [_w_args+ecx*4-4], eax\n dec ecx\n jnz 1b\n"
        "mov edx, 0x55555555\n mov eax, edx\n inc dword ptr [_w_n]\n ret 36\n"
        ".globl _FakeSpeed\n_FakeSpeed:\n mov [_w_ecx], ecx\n mov [_w_eax], eax\n mov eax, [esp+4]\n mov [_w_args], eax\n"
        "mov eax, [esp+8]\n mov [_w_args+4], eax\n mov edx, 0x55555555\n mov ecx, edx\n inc dword ptr [_w_n]\n ret 8\n"
        ".globl _FakeStop\n_FakeStop:\n mov [_w_ecx], ecx\n mov [_w_eax], eax\n mov edx, 0x55555555\n mov ecx, edx\n"
        "inc dword ptr [_w_n]\n ret\n.att_syntax prefix\n");
static DWORD g_idle[2], g_idles;
static void __attribute__((thiscall)) FakeIdle(DWORD, DWORD p, DWORD d) { g_idle[0] = p; g_idle[1] = d; g_idles++; }
extern "C" void __cdecl CallGo(DWORD, DWORD, const DWORD*);

struct Fake {   // same shape as PartnerBehavior's question: third method, two values, answer 0 or 1
    DWORD yes = P(1);
    virtual void A() {}
    virtual void B() {}
    virtual int __thiscall Wants(DWORD person, void* data) { return data == this && person == yes; }
};

int main() {
    Game g = {(DWORD)&global, (DWORD)vt, (DWORD)&FakePlace};
    DWORD a, b;
    auto says = [&](const char* want) { const char* w = WhyNot(g, &a, &b); return w ? want && !strcmp(w, want) : !want; };
    Fresh(); Check("allowed on foot and close", says(0) && a == P(0) && b == P(1));
    global = 0; Check("refuses with no manager", says("no player"));
    Fresh(); manager[4] = 0; Check("refuses with no player", says("no player"));
    Fresh(); manager[5] = 0; Check("refuses with no partner", says("no partner"));
    Fresh(); manager[5] = 0xDEAD0000; Check("refuses a bad partner address without crashing", says("no partner"));
    Fresh(); Set(1, 0, (DWORD)other); Check("refuses when it is not a person", says("no partner"));
    Fresh(); manager[5] = P(0); Check("refuses when both are the same", says("player and partner are the same person"));
    Fresh(); Set(0, 0x18C, P(0) + 0x1CC4); Check("refuses when you drive", says("you are not on foot"));
    Fresh(); Set(1, 0x18C, P(1) + 0x1CC4); Check("refuses when the partner is in a car", says("the partner is not on foot"));
    Fresh(); Person(1, 151, 20, -50, 0); Check("refuses at 51 metres", says("the partner is more than 50 metres away"));
    Fresh(); *(float*)(body[1] + 0x1A0 + 48) = NAN; Check("refuses a broken position", says("a position does not look right"));
    Fresh(); *(float*)(body[0] + 0x1A0) = 5; Check("refuses a broken rotation", says("a position does not look right"));

    Fresh(); WhyNot(g, &a, &b);
    alignas(16) float to[16];
    Target(a, b, 2, 0, to);
    float dx = to[12] - 100, dz = to[14] + 50, fwd = dx * sinf(.7f) + dz * cosf(.7f);
    Check("spot is 2 metres away, to the side, same height", fabsf(hypotf(dx, dz) - 2) < 1e-4f && fabsf(fwd) < 1e-4f && to[13] == 20 && to[15] == 1);
    Target(a, b, 0, 10, to);
    Check("10 metres ahead is straight ahead, same height", fabsf(to[12] - 100 - 10 * sinf(.7f)) < 1e-4f && fabsf(to[14] + 50 - 10 * cosf(.7f)) < 1e-4f && to[13] == 20);
    Check("partner keeps their own facing", !memcmp(to, body[1] + 0x1A0, 48));
    volatile DWORD guard = 0x12345678;
    for (int i = 0; i < 100000; i++) Place(g, b, to);
    const int want[7] = {0, 0, 1, 1, 0, 0, 0};
    Check("calls the function the way the game does, stack stays level", got.calls == 100000 && got.self == b && got.aligned &&
          !memcmp(got.a, want, sizeof want) && !memcmp(got.m, to, 64) && guard == 0x12345678);

    Fake* volatile hf = new Fake;
    Fake* f = hf;
    void** vt2 = *(void***)f;
    void* real = vt2[2];
    Check("hold refuses an unexpected function", !InstallHold(vt2 + 2, (void*)1) && vt2[2] == real);
    Check("hold goes in", InstallHold(vt2 + 2, real) && vt2[2] != real);
    bool pass = true;
    for (int i = 0; i < 100000; i++) { f = hf; pass &= f->Wants(b, f) == 1 && f->Wants(a, f) == 0; }
    Check("with nobody held the game's own answer comes through", pass && HoldAnswers() == 0);
    f->yes = a; Hold(b); pass = true;
    for (int i = 0; i < 100000; i++) { f = hf; pass &= f->Wants(b, f) == 0 && f->Wants(a, f) == 1; }
    Check("held person gets no, others are not affected", pass && HoldAnswers() == 100000 && Held() == b);
    f->yes = b; Hold(0);
    Check("letting go brings the game's answer back", f->Wants(b, f) == 1);

    Fresh(); Set(1, 0xE40, P(1));
    Check("movement part is checked", LegsOk(b) && !LegsOk(a) && !LegsOk(0));
    Legs legs = {(DWORD)&FakeGo, (DWORD)&FakeSpeed, (DWORD)&FakeStop, (DWORD)&FakeIdle, {}};
    DWORD nine[9] = {11, 12, 13, 14, 15, 16, 17, 18, 19};
    CallGo(legs.go, 77, nine);
    Check("go-there gets its nine values in order", w_esi == 77 && !memcmp(w_args, nine, sizeof nine));
    float spot[3] = {1, 2, 3}, sum = 0;
    w_n = 0;
    for (int i = 0; i < 100000; i++) { GoTo(legs, b, spot, JOG); sum += 1; }
    float one = 1;
    Check("walk order sets the speed, stack and registers stay level", w_n == 200000 && sum == 100000 && w_ecx == JOG && !(w_eax & 0xFF) &&
          w_args[0] == b + 0xE40 && !memcmp(&w_args[1], &one, 4) && w_esi == b + 0xE40);
    StopWalk(legs, b);
    Check("stop order gets the right values", w_ecx == b + 0xE40 && w_eax == 1);

    for (int i = 0; i < 1000; i++) EndIdle(legs, b);
    Check("end-idle order gets the person, stack stays level", g_idles == 1000 && g_idle[0] == b && g_idle[1] == 0);
    char line[200];
    Describe(b, line);
    Check("state line is safe with empty data and fits", strstr(line, "active") && strlen(line) < 190);
    static Track tr;
    tr.Clear();
    for (int i = 0; i <= 200; i++) { float q[3] = {i * 0.15f, 5, 0}; tr.Add(i * 100, q); }   // 1.5 m/s for 20 s
    float mid[3], end[3];
    tr.At(1050, mid); tr.At(99999, end);
    Check("path blends between samples and stops at its end", fabsf(mid[0] - 1.575f) < 1e-4f && fabsf(end[0] - 30) < 1e-3f && mid[1] == 5);
    Check("path length, distance and speed", tr.Length() == 20000 && fabsf(tr.Distance() - 30) < 1e-2f && fabsf(tr.SpeedAt(0) - 1.5f) < 1e-3f &&
          fabsf(tr.SpeedAt(10000) - 1.5f) < 1e-2f && fabsf(tr.SpeedAt(20000) - 1.5f) < 1e-2f);
    Check("a full recording takes no more", !tr.Add(20100, end));
    tr.Clear(); tr.At(5, mid);
    Check("an empty path is safe", mid[0] == 0 && tr.SpeedAt(5) == 0 && tr.Length() == 0);
    GoTo(legs, b, spot, WALK);
    bool with = w_args[6] == 1 && w_args[5] == 2;
    GoTo(legs, b, spot, WALK, false);
    Check("walking map can be on or off", with && w_args[6] == 0 && w_args[5] == 2);
    Stuck st;
    float s0[3] = {0, 0, 0}, s1[3] = {0.1f, 9, 0}, s2[3] = {0.5f, 0, 0};
    st.Reset(s0, 1000);
    Check("standing still counts up, height is ignored", st.For(s0, 1600) == 600 && st.For(s1, 2600) == 1600);
    Check("moving starts the count again", st.For(s2, 2700) == 0 && st.For(s2, 2900) == 200);
    static Trail trail;
    float here[3] = {0, 50, 0};
    Check("no trail gives no spot", !trail.Near(here, 10));
    trail.Add(here);
    Check("a spot too close is not used", !trail.Near(here, 10));
    for (int i = 0; i <= 200; i++) { float q[3] = {i * 0.1f, 50 + i * 0.01f, 0}; trail.Add(q); }
    const float* hit = trail.Near(here, 10);
    Check("spot about 10 metres back, with its own height", hit && fabsf(hit[0] - 10) < 0.6f && fabsf(hit[1] - 50 - hit[0] / 10) < 1e-3f);
    for (int i = 0; i < 500; i++) { float q[3] = {100 + i * 2.0f, 0, 0}; trail.Add(q); }
    Check("a long trail stays in its space and drops old spots", trail.n == 64 && !trail.Near(here, 10));
    Check("speeds map to the game's names", SpeedName(0) == STAND && SpeedName(1.5f) == WALK && SpeedName(3) == JOG && SpeedName(5) == RUN && SpeedName(7) == SPRINT);
    Check("this test program is not taken for the game", !RightBuild());
    printf("%d failed\n", bad);
    return bad;
}
