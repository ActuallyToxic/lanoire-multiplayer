// Tests the partner-moving code on made-up people in memory. Nothing here touches the game.
#include "hold.h"
#include "place.h"
#include "support.h"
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
    Check("this test program is not taken for the game", !RightBuild());
    printf("%d failed\n", bad);
    return bad;
}
