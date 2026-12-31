// Tests the car replay with a made-up car: it has grip, bumps and uneven frame times, and drives where its body's speed takes it.
#include "drive.h"
#include "events.h"
#include "place.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

static int bad;
static std::string lines;
static void Check(const char* what, bool good) { printf("%s %s\n", good ? "ok  " : "FAIL", what); bad += !good; }
void Log(const char* fmt, ...) {
    char t[600];
    va_list a;
    va_start(a, fmt);
    vsnprintf(t, sizeof t, fmt, a);
    va_end(a);
    lines += t;
    lines += '\n';
}
static bool Says(const char* t) { bool h = lines.find(t) != std::string::npos; if (!h) printf("     not found: %s\n%s", t, lines.c_str()); return h; }

alignas(16) static BYTE pool[0x20000];
static DWORD used;
static DWORD New(int n) { DWORD a = (DWORD)pool + used; used += (n + 31) & ~31; return a; }
static DWORD& D(DWORD a) { return *(DWORD*)a; }
static float* F(DWORD a) { return (float*)a; }
static DWORD Kind(const char* name) {
    DWORD type = New(80), info = New(32), table = New(0x90);
    snprintf((char*)type + 8, 70, ".?AV%s@@", name);
    D(info + 12) = type;
    D(table) = info;
    return table + 4;
}
static DWORD car, body, physics, person, manager, manager_at, list, links, sitting, standing;
static int sets, places, tells;
static float spin_sign = 1, grip = 4;
static bool stuck;
extern "C" {
void __cdecl DoSpeed(const float* v, DWORD at) { sets++; memcpy((void*)(D(at) + 0x1A0), v, 16); }
void __cdecl DoPlace(const float* m, DWORD c) { places++; memcpy((void*)(c + 0xFE0), m, 64); memset((void*)(D(c + 0x115C) + 0x1A0), 0, 32); }
void FakeSpeed(); void FakePlace();
}
__asm__(".intel_syntax noprefix\n.globl _FakeSpeed\n_FakeSpeed:\n push dword ptr [esp+4]\n push eax\n call _DoSpeed\n add esp, 8\n ret 4\n"
        ".globl _FakePlace\n_FakePlace:\n push ecx\n push eax\n call _DoPlace\n add esp, 8\n ret\n.att_syntax prefix\n");
static void __attribute__((thiscall)) FakeSpin(DWORD motion, const float* v) { memcpy((void*)(motion + 0xE0), v, 16); }
static void __stdcall FakeTell(DWORD p) { tells += p == physics; }

static DriveGame g;
static Drive d;
static double now_;
static void Turn(float a) { float* m = F(car + 0xFE0); m[0] = cosf(a); m[2] = -sinf(a); m[8] = sinf(a); m[10] = cosf(a); m[5] = m[15] = 1; }
static float Angle() { float* m = F(car + 0xFE0); return atan2f(m[8], m[10]); }
static float Rand(float a, float b) { return a + (b - a) * rand() / RAND_MAX; }
static void World() {
    used = 0;
    memset(pool, 0, sizeof pool);
    lines.clear();
    d = {};
    sets = places = tells = 0;
    spin_sign = 1; grip = 4; stuck = false; now_ = 5000;
    car = New(0x1A00); body = New(0x400); physics = New(0x900); person = New(0x1E00);
    D(car) = Kind("VehicleInstance"); D(body) = Kind("hkpRigidBody"); D(physics) = Kind("CarDynamicsInstance");
    D(car + 0x115C) = body; D(car + 0x134C) = physics; D(body + 8) = 1;
    DWORD type = New(0x20), name = New(20);
    strcpy((char*)name, "Nash_600");
    D(type + 0xC) = name; D(car + 0xB0) = type;
    DWORD motion = Kind("hkpBoxMotion");
    D(motion + 0x44) = (DWORD)FakeSpin; D(body + 0xD0) = motion;
    sitting = New(16); standing = New(16); D(sitting) = Kind("Actor_Vehicle"); D(standing) = Kind("Actor_OnFoot");
    DWORD m = New(0x20), table = New(0x40);
    D(m + 8) = table; D(table + 8 + 4) = car;
    links = New(4); D(links) = m; EventLinks(links);
    D(person + 0x1CD4) = 1; D(person + 0x18C) = sitting;
    manager = New(0x220); manager_at = New(4); list = New(8);
    D(manager_at) = manager; D(list) = car; D(manager + 0x20C) = list; D(manager + 0x210) = list + 4;
    g = {(DWORD)FakePlace, (DWORD)FakeSpeed, (DWORD)FakeTell, manager_at, 0, 0};
    Turn(0.3f);
}
static void Frame(float dt, bool key = false) {
    now_ += dt * 1000;
    d.Frame(g, person, key, now_);
    float *v = F(body + 0x1A0), *w = F(body + 0x1B0), *p = F(car + 0x1010);
    if (stuck) return;
    if (d.doing != Drive::RECORD) {
        float fast = sqrtf(v[0] * v[0] + v[2] * v[2]), slow = fast > 0 ? fmaxf(0, fast - grip * dt) / fast : 0;
        v[0] = v[0] * slow + Rand(-0.1f, 0.1f);
        v[2] = v[2] * slow + Rand(-0.1f, 0.1f);
        w[1] *= 0.97f;
    }
    for (int i = 0; i < 3; i++) p[i] += v[i] * dt;
    Turn(Angle() + spin_sign * w[1] * dt);
}
static void Human(float seconds) {
    for (float t = 0; t < seconds;) {
        float dt = Rand(0.008f, 0.03f);
        float fast = t < 4 ? 4 * t : t > seconds - 4 ? 4 * (seconds - t) : 16, turn = sinf(t * 0.7f) * 0.6f;
        float *v = F(body + 0x1A0), a = Angle();
        v[0] = sinf(a) * fast; v[2] = cosf(a) * fast; v[1] = 0.3f * sinf(t);
        F(body + 0x1B0)[1] = spin_sign * turn;
        Frame(dt);
        t += dt;
    }
    memset((void*)(body + 0x1A0), 0, 32);
}
static void Record(float seconds) {
    Frame(0.016f, true);
    Human(seconds);
    D(person + 0x18C) = standing;
    Frame(0.016f);
}
static void Until(float most) { for (float t = 0; t < most && d.doing; t += 0.02f) Frame(Rand(0.008f, 0.035f)); }

int main() {
    setvbuf(stdout, 0, _IONBF, 0);
    srand(4);
    static Route r;
    r.Clear();
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    for (int i = 0; i <= 40; i++) { float a = i * 0.05f; m[12] = 10 * sinf(a); m[14] = 10 * (1 - cosf(a)); m[8] = cosf(a); m[10] = sinf(a); r.Add(a, m); }
    float off = 0, sp = 0;
    for (float t = 0.1f; t < 1.9f; t += 0.013f) { Want w = r.At(t); off = fmaxf(off, hypotf(w.at[0] - 10 * sinf(t), w.at[2] - 10 * (1 - cosf(t)))); sp = fmaxf(sp, fabsf(hypotf(w.speed[0], w.speed[2]) - 10)); }
    printf("     between the spots: %.4f m off, speed %.3f off, turn %.3f\n", off, sp, r.At(1).turn);
    Check("the road between two spots is smooth", off < 0.01f && sp < 0.1f && fabsf(r.At(1).turn + 1) < 0.01f);
    Check("after the end it stands still", !r.At(5).speed[0] && !r.At(5).turn && fabsf(r.At(5).at[0] - 10 * sinf(2)) < 0.001f);
    Check("a spot from the past is not taken", !r.Add(1, m));

    World(); D(person + 0x18C) = standing; Frame(0.016f, true);
    Check("F6 on foot without a drive", Says("get in a car first") && !sets && !places);

    World(); Record(20);
    Check("20 seconds are written down", Says("written down: 20.") && Says("you got out") && Says("press F6 on foot"));
    Check("the body's numbers fit", Says("the real one: 1.0") || Says("the real one: 0.99"));
    Check("nothing is moved while you drive", !sets && !places);
    Frame(0.016f, true); Until(40);
    printf("%s", lines.c_str());
    Check("it drives the same road by itself", Says("RESULT: PASS, the end of the road") && places == 1 && sets > 500 && tells == sets);
    lines.clear(); Frame(0.016f, true); Until(40);
    Check("and again", Says("RESULT: PASS"));

    World(); spin_sign = -1; Record(20); Frame(0.016f, true); Until(40);
    Check("a body that counts turns the other way", Says("real turn: -1.0") && Says("RESULT: PASS"));
    World(); grip = 12; Record(20); Frame(0.016f, true); Until(40);
    Check("strong brakes against it", Says("RESULT: "));
    printf("%s", lines.c_str());

    World(); Frame(0.016f, true); for (float t = 0; t < 6; t += 0.016f) { F(body + 0x1A0)[2] = 10; Frame(0.016f); F(car + 0x1010)[2] += 0.1f; }
    D(person + 0x18C) = standing; Frame(0.016f);
    Check("numbers that do not fit: nothing is moved", Says("RESULT: STOPPED"));
    Frame(0.016f, true);
    Check("and F6 says so", Says("no good drive") && !sets && !places);
    World(); Record(1);
    Check("too short", Says("Too short"));
    World(); Record(20); Frame(0.016f, true); stuck = true; Until(40);
    Check("a car that cannot move", Says("it could not stay on the road"));
    World(); Record(20); Frame(0.016f, true); for (int i = 0; i < 200; i++) Frame(0.016f); D(body + 8) = 0; Until(40);
    Check("a body that is taken out of the world", Says("lost its body"));
    World(); Record(20); Frame(0.016f, true); for (int i = 0; i < 200; i++) Frame(0.016f); D(manager + 0x210) = list; int n = sets; Until(40);
    Check("a car that is gone is not touched", Says("the car is gone") && sets == n && !d.doing);
    Frame(0.016f, true);
    Check("then F6 asks for another one", d.doing == Drive::NOTHING);
    World(); Record(20); Frame(0.016f, true); for (int i = 0; i < 200; i++) Frame(0.016f); D(person + 0x18C) = sitting; Frame(0.016f);
    Check("you get in: it lets go", Says("NOT PASSED, you got in"));
    World(); Record(20); Frame(0.016f, true); for (int i = 0; i < 200; i++) Frame(0.016f); Frame(0.016f, true);
    Check("F6 stops it", Says("you pressed F6. F6"));
    World(); Record(20); Frame(0.016f, true); for (int i = 0; i < 200; i++) Frame(0.016f); now_ += 6000; Frame(0.016f); Until(40);
    Check("a pause of 6 seconds: it goes on", Says("putting it on the road") && Says("the end of the road"));
    World(); Frame(0.016f, true); Human(70);
    Check("a minute is the most", Says("a minute is the most") && d.route.n <= Route::kMost);
    D(manager_at) = 0x20001; Frame(0.016f, true); Until(3);
    Check("a broken list does no harm", true);
    printf("%d failed\n", bad);
    return bad;
}
