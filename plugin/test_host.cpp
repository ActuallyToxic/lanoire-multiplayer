#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

struct Engine {
    void **table;
    int marker;
};

struct Target {
    uint32_t enginePointer, tables[2], frameFunction, playerManagerPointer, actorTable;
};

static void *g_table[287];
static void *g_actorTable[4];
static Engine g_engine = {g_table, 1234};
static Engine *g_enginePointer;
static uint32_t g_person[0x400], g_manager[16], *g_managerPointer;
static volatile long g_frames, g_bad;
static const char *g_mode = "ok";

static float __attribute__((thiscall, noinline)) Frame(Engine *self, float dt) {
    if (self != &g_engine || self->marker != 1234 || dt <= 0 || dt > 1) InterlockedIncrement(&g_bad);
    InterlockedIncrement(&g_frames);
    return dt * 2;
}

static void __attribute__((thiscall)) Other(Engine *) {}

extern "C" __declspec(dllexport) void __cdecl TestTarget(Target *t) {
    *t = {reinterpret_cast<uint32_t>(&g_enginePointer),
          {1, reinterpret_cast<uint32_t>(g_table)},
          reinterpret_cast<uint32_t>(!strcmp(g_mode, "taken") ? reinterpret_cast<void *>(&Other)
                                                             : reinterpret_cast<void *>(&Frame)),
          reinterpret_cast<uint32_t>(&g_managerPointer), reinterpret_cast<uint32_t>(g_actorTable)};
}

static void CallFrame(float dt) {
    typedef float(__attribute__((thiscall)) * Fn)(Engine *, float);
    Engine *volatile engine = g_enginePointer;
    double keep = 0.1234567890123;
    __asm__ volatile("movsd %0, %%xmm7" : : "m"(keep) : "xmm7");
    float back = reinterpret_cast<Fn>(engine->table[126])(engine, dt);
    double after;
    __asm__ volatile("movsd %%xmm7, %0" : "=m"(after));
    if (back != dt * 2 || after != keep) InterlockedIncrement(&g_bad);
}

static DWORD WINAPI SecondThread(void *) {
    for (int i = 0; i < 100; ++i, Sleep(16)) CallFrame(0.016f);
    return 0;
}

int main(int argc, char **argv) {
    double seconds = argc > 3 ? atof(argv[3]) : 6;
    if (argc > 2) g_mode = argv[2];
    timeBeginPeriod(1);
    for (void *&f : g_table) f = reinterpret_cast<void *>(&Other);
    g_table[126] = reinterpret_cast<void *>(&Frame);
    if (!LoadLibraryA(argv[1])) return printf("could not load, error %lu\n", GetLastError()), 2;
    Sleep(300);
    g_enginePointer = &g_engine;
    g_person[0] = reinterpret_cast<uint32_t>(g_actorTable);
    float where[3] = {10.5f, 2, -30};
    memcpy(reinterpret_cast<char *>(g_person) + 0x1D0, where, sizeof where);
    g_managerPointer = g_manager;

    LARGE_INTEGER f, last, now, start;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&start);
    last = start;
    bool swapped = false, second = false, paused = false;
    for (;;) {
        Sleep(15);
        QueryPerformanceCounter(&now);
        double t = double(now.QuadPart - start.QuadPart) / f.QuadPart;
        float dt = float(double(now.QuadPart - last.QuadPart) / f.QuadPart);
        last = now;
        if (t > seconds) break;
        if (t > 1) g_manager[4] = reinterpret_cast<uint32_t>(g_person);
        if (t > 2 && !paused && !strcmp(g_mode, "ok")) {
            paused = true;
            Sleep(900);
            QueryPerformanceCounter(&last);
        }
        if (t > 2 && !second && !strcmp(g_mode, "threads")) {
            second = true;
            CloseHandle(CreateThread(nullptr, 0, SecondThread, nullptr, 0, nullptr));
        }
        CallFrame(dt);
        swapped |= g_table[126] != reinterpret_cast<void *>(&Frame);
    }
    printf("frames=%ld bad=%ld swapped=%d restored=%d\n", g_frames, g_bad, swapped,
           g_table[126] == reinterpret_cast<void *>(&Frame));
    return 0;
}
