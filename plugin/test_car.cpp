#include "car.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>

static std::string g_log;
static void Log(const char* fmt, ...) {
    char line[400];
    va_list a;
    va_start(a, fmt);
    vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    g_log += line;
    g_log += "\n";
}
static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }
static bool Says(const char* t) { return g_log.find(t) != std::string::npos; }

alignas(16) static BYTE body[4][0x200], vehicle[0x1100], person[0x2000];
static DWORD table[64], weak[8], traffic[0x80], list[4], people[8];
static DWORD weak_ptr, traffic_ptr, stream_ptr, people_ptr, actor_vt[4], car_vt[8], stream_vt[4];
static int wait_ticks, came_in, grounds, spawns, despawns;
static bool never_comes, stuck_after_move, misaligned, short_write;
static const char* const names[4] = {"ambulance_van", "Detective_Buick", "Kelsos_Chevrolet", "police_wagon"};

struct S { DWORD vt, a; BYTE* data; DWORD size, at, b; };
static DWORD __attribute__((thiscall)) StreamRead(S* s, void* to, DWORD n) {
    DWORD k = s->size - s->at < n ? s->size - s->at : n;
    memcpy(to, s->data + s->at, k);
    s->at += k;
    if (k != n) s->at = s->size + 1;
    return k;
}
static DWORD __attribute__((thiscall)) StreamWrite(S* s, const void* from, DWORD n) {
    DWORD k = s->size - s->at < n ? s->size - s->at : n;
    memcpy(s->data + s->at, from, k);
    s->at += k;
    if (k != n) s->at = s->size + 1;
    return k;
}
typedef DWORD(__attribute__((thiscall)) * StreamFn)(DWORD, void*, DWORD);
static void Each(DWORD car, int method) {
    for (int i = 0; i < (short_write ? 15 : 16); i++) ((StreamFn)(*(DWORD**)stream_ptr)[method])(stream_ptr, (void*)(car + 0x150 + 4 * i), 4);
    ((StreamFn)(*(DWORD**)stream_ptr)[method])(stream_ptr, (void*)(car + 0x190), 1);
}
static void __attribute__((thiscall)) CarSave(DWORD car) { Each(car, 2); }
static void __attribute__((thiscall)) CarLoad(DWORD car) { Each(car, 1); }

extern "C" void __cdecl GroundC(const float* m, DWORD v) {
    grounds++;
    if ((DWORD)m & 15) misaligned = true;
    if (stuck_after_move && grounds > 1) return;
    memcpy((void*)(v + 0xFE0), m, 64);
}
__attribute__((naked)) static void FakeGround() {
    __asm__("pushl %ecx\n pushl %eax\n call _GroundC\n addl $8, %esp\n xorl %eax, %eax\n xorl %ecx, %ecx\n xorl %edx, %edx\n ret");
}
static WORD& Link(DWORD car) { return *(WORD*)(car + 0x138); }
static void __stdcall FakeSpawn(DWORD car, DWORD force) {
    spawns++;
    *(BYTE*)(car + 0xE4) = (BYTE)force;
    *(BYTE*)(car + 0x13E) = 1;
    came_in = wait_ticks;
}
static void __stdcall FakeDespawn(DWORD car, DWORD) {
    despawns++;
    *(BYTE*)(car + 0x13E) = 0;
    Link(car) = 0xFFFF;
}
static void Tick() {
    DWORD car = (DWORD)body[2];
    if (never_comes || !*(BYTE*)(car + 0x13E) || came_in-- > 0) return;
    memset(vehicle, 0, sizeof vehicle);
    memcpy(vehicle + 0xFE0, (void*)(car + 0x150), 64);
    ((float*)(vehicle + 0xFE0))[13] -= 0.3f;
    *(BYTE*)(car + 0x13E) = 0;
    Link(car) = 5;
}

static Cars cars;
static Game game;
static void Fresh() {
    g_log.clear();
    wait_ticks = 20;
    grounds = spawns = despawns = 0;
    never_comes = stuck_after_move = misaligned = short_write = false;
    stream_ptr = 0;
    memset(body, 0, sizeof body);
    memset(table, 0, sizeof table);
    for (int i = 0; i < 4; i++) {
        DWORD b = (DWORD)body[i];
        *(DWORD*)b = (DWORD)car_vt;
        *(DWORD*)(b + 0xC) = (DWORD)names[i];
        *(WORD*)(b + 0x28) = 3;
        *(BYTE*)(b + 0xE4) = 1;
        *(WORD*)(b + 0x138) = 0xFFFF;
        for (int k = 0; k < 4; k++) *(float*)(b + 0x150 + 20 * k) = 1;
        list[i] = b;
    }
    table[3 * 2 + 1] = (DWORD)names;
    table[5 * 2 + 1] = (DWORD)vehicle;
    weak[2] = (DWORD)table;
    weak_ptr = (DWORD)weak;
    traffic[0x174 / 4] = (DWORD)list;
    traffic[0x178 / 4] = (DWORD)(list + 4);
    traffic_ptr = (DWORD)traffic;
    memset(person, 0, sizeof person);
    *(DWORD*)person = (DWORD)actor_vt;
    *(DWORD*)(person + 0x18C) = (DWORD)person + 0x1A60;
    float t = 0.7f, m[16] = {cosf(t), 0, -sinf(t), 0, 0, 1, 0, 0, sinf(t), 0, cosf(t), 0, 100, 20, -50, 1};
    memcpy(person + 0x1A0, m, 64);
    people[4] = (DWORD)person;
    people_ptr = (DWORD)people;
}
static int Run(int limit) {
    int n = 0;
    for (; n < limit && CarTestRunning(); n++) {
        Tick();
        StepCarTest(cars, 50, Log);
    }
    return n;
}
static bool Untouched(const BYTE* before) { return !memcmp(before, body, sizeof body); }

int main() {
    car_vt[4] = (DWORD)CarSave;
    car_vt[5] = (DWORD)CarLoad;
    stream_vt[1] = (DWORD)StreamRead;
    stream_vt[2] = (DWORD)StreamWrite;
    cars = {{(DWORD)&weak_ptr, (DWORD)&stream_ptr, (DWORD)stream_vt}, (DWORD)&traffic_ptr, (DWORD)car_vt,
            (DWORD)FakeGround, (DWORD)FakeSpawn, (DWORD)FakeDespawn};
    game = {(DWORD)&people_ptr, (DWORD)actor_vt, 0};
    static BYTE before[sizeof body];

    Fresh();
    memcpy(before, body, sizeof body);
    Check("on foot is seen", PlayerOnFoot(game) == (DWORD)person);
    *(DWORD*)(person + 0x18C) = (DWORD)person + 0x1CC4;
    Check("driving is refused", !PlayerOnFoot(game) && StartCarTest(cars, 0, Log) && !CarTestRunning());

    Fresh();
    Check("starts", !StartCarTest(cars, (DWORD)person, Log) && CarTestRunning());
    Check("a second start is refused", StartCarTest(cars, (DWORD)person, Log));
    const float* s = (const float*)(body[2] + 0x150);
    Check("the car goes 8 metres ahead", fabsf(s[12] - 100 - 8 * sinf(.7f)) < 1e-3f && fabsf(s[14] + 50 - 8 * cosf(.7f)) < 1e-3f);
    int n = Run(5000);
    printf("%s", g_log.c_str());
    Check("normal run passes", Says("RESULT: PASS") && !Says("NOT PASSED") && !CarTestRunning());
    Check("it took 20 to 40 seconds", n * 50 > 20000 && n * 50 < 40000);
    Check("came twice, left twice, moved twice", spawns == 2 && despawns == 2 && grounds == 2 && !misaligned);
    Check("every car is byte for byte as before, stream is free", Untouched(before) && !stream_ptr);
    Check("a second run passes too", !StartCarTest(cars, (DWORD)person, Log) && Run(5000) && Untouched(before));

    Fresh();
    never_comes = true;
    StartCarTest(cars, (DWORD)person, Log);
    Run(5000);
    Check("car never comes: not passed, cleaned up", Says("RESULT: NOT PASSED") && Untouched(before) && despawns == 1);

    Fresh();
    stuck_after_move = true;
    StartCarTest(cars, (DWORD)person, Log);
    Run(5000);
    Check("car does not come back: test 3 not passed, cleaned up", Says("NOT PASSED: TEST 3") && Says("RESULT: NOT PASSED") && Untouched(before));

    Fresh();
    StartCarTest(cars, (DWORD)person, Log);
    Run(120);
    int calls = grounds + spawns + despawns;
    traffic[0x178 / 4] = (DWORD)list;
    Run(10);
    Check("another case loads halfway: stops and touches nothing", Says("RESULT: STOPPED") && calls == grounds + spawns + despawns && !CarTestRunning());

    Fresh();
    stream_ptr = 1;
    Check("does not start while the game saves", StartCarTest(cars, (DWORD)person, Log) && stream_ptr == 1 && Untouched(before));
    stream_ptr = 0;
    StartCarTest(cars, (DWORD)person, Log);
    Run(120);
    stream_ptr = 1;
    calls = grounds + spawns + despawns;
    Run(1000);
    Check("waits while the game saves", calls == grounds + spawns + despawns && CarTestRunning() && stream_ptr == 1);
    stream_ptr = 0;
    Run(5000);
    Check("and finishes after it", Says("RESULT: PASS") && Untouched(before));

    Fresh();
    *(BYTE*)(body[2] + 0x190) = 1;
    char name[40];
    Check("skips a car that is in use", PickCar(cars, name, sizeof name) == (DWORD)body[1] && !strcmp(name, "Detective_Buick"));
    *(WORD*)(body[1] + 0x28) = 0xFFFF;
    Check("no free car: refused", StartCarTest(cars, (DWORD)person, Log) && !CarTestRunning());

    Fresh();
    short_write = true;
    Check("wrong number of bytes: refused, nothing called", StartCarTest(cars, (DWORD)person, Log) && !CarTestRunning() && !spawns);
    printf("%d failed\n", bad);
    return bad;
}
