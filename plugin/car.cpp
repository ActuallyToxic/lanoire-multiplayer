#include "car.h"
#include <math.h>
#include <string.h>

static const DWORD kName = 0xC, kType = 0x28, kForce = 0xE4, kLink = 0x138, kRequested = 0x13E;
static const DWORD kStart = 0x150, kSpawned = 0x190, kLive = 0xFE0;
static const DWORD kList = 0x174;
static const int kSaveMethod = 4, kLoadMethod = 5;
static const char* const kNames[] = {"Kelsos_Chevrolet", "Galloways_Pontiac", "Earles_Cadillac", "Biggs_Hudson", "Detective_Buick"};

static BYTE ByteAt(DWORD a) { return (BYTE)Read(a); }

static void TextAt(DWORD a, char* out, int size) {
    SIZE_T n = 0;
    memset(out, 0, size);
    for (int i = 0; i < size - 1; i++)
        if (!ReadProcessMemory(GetCurrentProcess(), (void*)(a + i), out + i, 1, &n) || !out[i]) break;
}

static DWORD Linked(const Cars& c, DWORD at) {
    DWORD i = Read(at) & 0xFFFF, m = Read(c.weak_ptr), table = m ? Read(m + 8) : 0;
    return i != 0xFFFF && table ? Read(table + i * 8 + 4) : 0;
}

DWORD PlayerOnFoot(const Game& g) {
    DWORD m = Read(g.manager_ptr), p = m ? Read(m + 0x10) : 0;
    return p && Read(p) == g.actor_vtable && Read(p + 0x18C) == p + 0x1A60 ? p : 0;
}

static int List(const Cars& c, DWORD* first) {
    DWORD t = Read(c.traffic_ptr);
    if (!t) return 0;
    *first = Read(t + kList);
    DWORD end = Read(t + kList + 4);
    return *first && end >= *first && end - *first <= 4096 ? (int)(end - *first) / 4 : 0;
}

bool StillThere(const Cars& c, DWORD car) {
    DWORD first = 0;
    for (int i = 0, n = List(c, &first); i < n; i++)
        if (Read(first + 4 * i) == car) return Read(car) == c.car_vtable;
    return false;
}

DWORD LiveVehicle(const Cars& c, DWORD car) { return Linked(c, car + kLink); }

DWORD PickCar(const Cars& c, char* name, int size) {
    DWORD first = 0;
    int n = List(c, &first);
    for (const char* want : kNames)
        for (int i = 0; i < n; i++) {
            DWORD car = Read(first + 4 * i);
            if (!car || Read(car) != c.car_vtable) continue;
            TextAt(Read(car + kName), name, size);
            if (strcmp(name, want)) continue;
            if (!ByteAt(car + kSpawned) && !ByteAt(car + kRequested) && !LiveVehicle(c, car) && Linked(c, car + kType)) return car;
        }
    return 0;
}

struct Stream {
    DWORD vtable;
    DWORD unused1;
    BYTE* data;
    DWORD size, at;
    DWORD unused2;
};

static __attribute__((noinline)) bool Through(const Cars& c, DWORD car, int method, BYTE* bytes) {
    volatile DWORD* global = (volatile DWORD*)c.stream_ptr;
    if (*global) return false;
    volatile Stream s = {c.stream_vtable, 0, bytes, (DWORD)kSaveSize, 0, 0};
    *global = (DWORD)&s;
    typedef void(__attribute__((thiscall)) * Fn)(DWORD);
    ((Fn)(*(DWORD**)car)[method])(car);
    *global = 0;
    return s.at == (DWORD)kSaveSize;
}

bool SaveCar(const Cars& c, DWORD car, BYTE* bytes) { return Through(c, car, kSaveMethod, bytes); }

bool LoadCar(const Cars& c, DWORD car, const BYTE* bytes) {
    BYTE copy[kSaveSize];
    memcpy(copy, bytes, sizeof copy);
    return Through(c, car, kLoadMethod, copy);
}

static __attribute__((noinline)) void Ground(DWORD fn, DWORD vehicle, const float* where) {
    __asm__ volatile("call *%%edx" : "+a"(where), "+c"(vehicle), "+d"(fn) : : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3",
                     "xmm4", "xmm5", "xmm6", "xmm7");
}

const char* ApplyCar(const Cars& c, DWORD car) {
    typedef void(__stdcall * Fn)(DWORD, DWORD);
    DWORD live = LiveVehicle(c, car);
    bool want = ByteAt(car + kSpawned), asked = ByteAt(car + kRequested);
    if (want && live) {
        Ground(c.ground, live, (const float*)(car + kStart));
        return "moved the car there";
    }
    if (want) {
        if (!asked) ((Fn)c.spawn)(car, ByteAt(car + kForce));
        return "asked the game for the car";
    }
    if (live || asked) {
        ((Fn)c.despawn)(car, 1);
        return "took the car away";
    }
    return "nothing to do";
}

enum Stage { Idle, Appear, Settle, Moved, Back1, Back3, Gone, Again, AgainSettle, Clean };
static Stage g_stage;
static DWORD g_car, g_clock;
static BYTE g_before[kSaveSize], g_saved[kSaveSize];
static int g_failed;
static char g_name[40];

static const float* Live(const Cars& c) { return (const float*)(LiveVehicle(c, g_car) + kLive); }
static float* Start() { return (float*)(g_car + kStart); }

struct Gap { float flat, height; };
static Gap From(const float* at, const BYTE* bytes) {
    float m[16];
    memcpy(m, bytes, 64);
    float x = at[12] - m[12], z = at[14] - m[14];
    return {sqrtf(x * x + z * z), fabsf(at[13] - m[13])};
}

static void Go(Stage s) { g_stage = s; g_clock = 0; }
static void Check(LogFn log, const char* what, bool ok) { log("  %s: %s", ok ? "PASS" : "NOT PASSED", what); g_failed += !ok; }

static bool Put(const Cars& c, const BYTE* bytes, const char* what, LogFn log) {
    BYTE again[kSaveSize];
    bool ok = LoadCar(c, g_car, bytes) && SaveCar(c, g_car, again) && !memcmp(bytes, again, sizeof again);
    Check(log, what, ok);
    if (ok) log("  the game %s", ApplyCar(c, g_car));
    return ok;
}

static void CleanUp(const Cars& c, LogFn log) {
    Put(c, g_before, "the car's own old bytes loaded", log);
    Go(Clean);
}

bool CarTestRunning() { return g_stage != Idle; }

const char* StartCarTest(const Cars& c, DWORD player, LogFn log) {
    if (g_stage != Idle) return "a test is already running";
    if (!player) return "you are not on foot";
    if (Read(c.stream_ptr)) return "the game is saving right now";
    g_car = PickCar(c, g_name, sizeof g_name);
    if (!g_car) return "there is no free car in this case";
    g_failed = 0;
    const float *p = Pos(player), *m = p - 12;
    log("---- car test, %s, you are at %.1f %.1f %.1f", g_name, p[0], p[1], p[2]);
    BYTE twice[kSaveSize];
    if (!SaveCar(c, g_car, g_before) || !SaveCar(c, g_car, twice)) return "the game did not write 65 bytes";
    Check(log, "the absent car saves as the same 65 bytes twice", !memcmp(g_before, twice, sizeof twice));
    float n = sqrtf(m[8] * m[8] + m[10] * m[10]);
    if (!(n > 0.1f)) return "your direction does not look right";
    float fx = m[8] / n, fz = m[10] / n;
    float to[16] = {fz, 0, -fx, 0, 0, 1, 0, 0, fx, 0, fz, 0, p[0] + 8 * fx, p[1] + 0.3f, p[2] + 8 * fz, 1};
    BYTE bytes[kSaveSize];
    memcpy(bytes, to, 64);
    bytes[64] = 1;
    if (!Put(c, bytes, "bytes for a car 8 metres ahead of you loaded", log)) {
        CleanUp(c, log);
        return 0;
    }
    Go(Appear);
    return 0;
}

void StepCarTest(const Cars& c, DWORD ms, LogFn log) {
    if (g_stage == Idle) return;
    char name[40];
    TextAt(Read(g_car + kName), name, sizeof name);
    if (!StillThere(c, g_car) || strcmp(name, g_name)) {
        log("RESULT: STOPPED. The game loaded something else, the test car is gone with it.");
        g_stage = Idle;
        return;
    }
    if (Read(c.stream_ptr)) return;
    g_clock += ms;
    DWORD live = LiveVehicle(c, g_car);
    bool needs = g_stage != Appear && g_stage != Gone && g_stage != Again && g_stage != Clean;
    if (needs && !live) {
        Check(log, "the car stayed in the world", false);
        CleanUp(c, log);
        return;
    }
    switch (g_stage) {
        case Appear:
        case Again:
            if (live) {
                log("  the car is in the world after %.1f seconds", g_clock / 1000.0);
                Go(g_stage == Appear ? Settle : AgainSettle);
            } else if (g_clock > 20000) {
                Check(log, "the car came within 20 seconds", false);
                CleanUp(c, log);
            }
            break;
        case Settle: {
            if (g_clock < 4000) break;
            BYTE twice[kSaveSize];
            memcpy(Start(), Live(c), 64);
            bool ok = SaveCar(c, g_car, g_saved) && SaveCar(c, g_car, twice) && !memcmp(g_saved, twice, sizeof twice);
            Check(log, "TEST 2, the parked car saves as the same 65 bytes twice", ok);
            if (!ok) {
                CleanUp(c, log);
                break;
            }
            float* s = Start();
            log("  saved at %.2f %.2f %.2f", s[12], s[13], s[14]);
            for (int i = 0; i < 3; i++) s[12 + i] += 6 * s[i];
            log("  the game %s, 6 metres to the side", ApplyCar(c, g_car));
            Go(Moved);
            break;
        }
        case Moved: {
            if (g_clock < 4000) break;
            Gap d = From(Live(c), g_saved);
            log("  now %.2f metres from the saved spot", d.flat);
            Check(log, "the car really moved away", d.flat > 4);
            if (Put(c, g_saved, "the saved bytes loaded in the middle of play", log)) Go(Back1);
            else CleanUp(c, log);
            break;
        }
        case Back1:
        case Back3: {
            if (g_clock < (g_stage == Back1 ? 1000u : 2000u)) break;
            Gap d = From(Live(c), g_saved);
            log("  %d s after loading: %.3f metres from the saved spot, height off by %.3f", g_stage == Back1 ? 1 : 3, d.flat, d.height);
            if (g_stage == Back1) {
                Go(Back3);
                break;
            }
            Check(log, "TEST 3, the car came back", d.flat < 0.5f && d.height < 0.5f);
            if (Put(c, g_before, "the absent car's bytes loaded", log)) Go(Gone);
            else CleanUp(c, log);
            break;
        }
        case Gone:
            if (g_clock < 3000) break;
            Check(log, "the car went away", !live);
            if (Put(c, g_saved, "the parked car's bytes loaded again", log)) Go(Again);
            else CleanUp(c, log);
            break;
        case AgainSettle: {
            if (g_clock < 4000) break;
            Gap d = From(Live(c), g_saved);
            Check(log, "the car came back from nothing, on the saved spot", d.flat < 1 && d.height < 1);
            log("  %.3f metres from the saved spot, height off by %.3f", d.flat, d.height);
            CleanUp(c, log);
            break;
        }
        case Clean: {
            if (g_clock < 3000) break;
            BYTE now[kSaveSize];
            Check(log, "everything is as it was before the test", SaveCar(c, g_car, now) && !memcmp(now, g_before, sizeof now) && !live);
            if (g_failed) log("RESULT: NOT PASSED, %d checks failed.", g_failed);
            else log("RESULT: PASS. Loading a car's bytes in the middle of play works.");
            g_stage = Idle;
            break;
        }
        case Idle: break;
    }
}
