#include <windows.h>
#include <bcrypt.h>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef WATCH_SECONDS
#define WATCH_SECONDS 300
#endif
#ifndef LOG_EVERY_MS
#define LOG_EVERY_MS 10000
#endif

namespace {

constexpr char kExeSha256[] = "47faed877e2561187b391aee0781d4695e4371e1de2d27861878fa4a0a8b3681";
constexpr uint32_t kPreferredBase = 0x400000;
constexpr uint32_t kEnginePointer = 0x15264E0;
constexpr uint32_t kEngineTables[] = {0x124CC54, 0x124F7DC};
constexpr const char *kEngineNames[] = {"DX9_Engine", "DX11_Engine"};
constexpr uint32_t kFrameSlot = 126;
constexpr uint32_t kFrameFunction = 0xD4C0F0;
constexpr uint32_t kPlayerManagerPointer = 0x1526508;
constexpr uint32_t kActorInstanceTable = 0x112682C;
constexpr uint32_t kPositionOffset = 0x1D0;
constexpr LONG64 kPauseMicroseconds = 500000;

struct Target {
    uint32_t enginePointer;
    uint32_t tables[2];
    uint32_t frameFunction;
    uint32_t playerManagerPointer;
    uint32_t actorTable;
};

HMODULE g_self;
FILE *g_log;
Target g_target;
LARGE_INTEGER g_frequency;

volatile LONG g_calls;
volatile LONG64 g_lastTick;
volatile LONG64 g_activeMicroseconds;
volatile LONG64 g_gameMicroseconds;
volatile LONG64 g_worstMicroseconds;
volatile LONG g_pauses;
volatile LONG g_threads[8];

void Log(const char *format, ...) {
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(g_log, "%04d-%02d-%02d %02d:%02d:%02d  ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    va_list args;
    va_start(args, format);
    vfprintf(g_log, format, args);
    va_end(args);
    fputc('\n', g_log);
    fflush(g_log);
}

bool Read(uint32_t address, void *out, size_t size) {
    SIZE_T got = 0;
    return address > 0x10000 &&
           ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(address), out, size, &got) && got == size;
}

uint32_t Read32(uint32_t address) {
    uint32_t value = 0;
    return Read(address, &value, sizeof value) ? value : 0;
}

bool HashOfExe(char (&hex)[65]) {
    wchar_t path[MAX_PATH];
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return false;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
              BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    static unsigned char buffer[1 << 16];
    DWORD got = 0;
    while (ok) {
        if (!ReadFile(file, buffer, sizeof buffer, &got, nullptr)) ok = false;
        if (!ok || !got) break;
        ok = BCryptHashData(hash, buffer, got, 0) == 0;
    }
    unsigned char digest[32];
    ok = ok && BCryptFinishHash(hash, digest, sizeof digest, 0) == 0;
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    CloseHandle(file);
    for (int i = 0; ok && i < 32; ++i) snprintf(hex + 2 * i, 3, "%02x", digest[i]);
    return ok;
}

bool FindTarget() {
    char hash[65] = "";
    if (!HashOfExe(hash)) {
        Log("Could not read the program file. Doing nothing.");
        return false;
    }
    Log("Program file SHA-256 %s", hash);
    uint32_t base = reinterpret_cast<uint32_t>(GetModuleHandleW(nullptr));
#ifdef WATCHER_TEST
    auto test = reinterpret_cast<void(__cdecl *)(Target *)>(
        reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(nullptr), "TestTarget")));
    if (!test) return false;
    test(&g_target);
    Log("TEST BUILD, loaded at %#x", base);
#else
    if (strcmp(hash, kExeSha256) != 0) {
        Log("This is not the build the addresses belong to. Doing nothing.");
        return false;
    }
    uint32_t slide = base - kPreferredBase;
    g_target = {kEnginePointer + slide,
                {kEngineTables[0] + slide, kEngineTables[1] + slide},
                kFrameFunction + slide,
                kPlayerManagerPointer + slide,
                kActorInstanceTable + slide};
    Log("Build 2675.1, loaded at %#x", base);
#endif
    return true;
}

LONG64 Load(volatile LONG64 &value) { return InterlockedCompareExchange64(&value, 0, 0); }

bool DescribePerson(uint32_t offset, char *out, size_t size) {
    uint32_t manager = Read32(g_target.playerManagerPointer);
    uint32_t person = manager ? Read32(manager + offset) : 0;
    float p[3];
    if (!person)
        snprintf(out, size, "none");
    else if (Read32(person) != g_target.actorTable)
        snprintf(out, size, "unexpected object");
    else if (!Read(person + kPositionOffset, p, sizeof p))
        snprintf(out, size, "unreadable");
    else {
        snprintf(out, size, "%.1f %.1f %.1f", p[0], p[1], p[2]);
        return true;
    }
    return false;
}

int ThreadCount() {
    int count = 0;
    for (LONG id : g_threads) count += id != 0;
    return count;
}

bool SwapEntry(uint32_t entry, uint32_t from, uint32_t to) {
    DWORD old = 0;
    void *address = reinterpret_cast<void *>(entry);
    if (!VirtualProtect(address, 4, PAGE_READWRITE, &old)) return false;
    LONG before = InterlockedCompareExchange(reinterpret_cast<volatile LONG *>(entry), static_cast<LONG>(to),
                                             static_cast<LONG>(from));
    DWORD ignored = 0;
    VirtualProtect(address, 4, old, &ignored);
    return static_cast<uint32_t>(before) == from;
}

}  // namespace

extern "C" {

uint32_t g_original;

__attribute__((used, force_align_arg_pointer)) void __cdecl OnFrame(const float *arguments) {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    LONG64 last = InterlockedExchange64(&g_lastTick, now.QuadPart);
    InterlockedIncrement(&g_calls);
    if (last) {
        LONG64 gap = (now.QuadPart - last) * 1000000 / g_frequency.QuadPart;
        if (gap > kPauseMicroseconds) {
            InterlockedIncrement(&g_pauses);
        } else {
            InterlockedExchangeAdd64(&g_activeMicroseconds, gap);
            InterlockedExchangeAdd64(&g_gameMicroseconds, static_cast<LONG64>(arguments[0] * 1e6f));
            if (gap > Load(g_worstMicroseconds)) InterlockedExchange64(&g_worstMicroseconds, gap);
        }
    }
    LONG id = static_cast<LONG>(GetCurrentThreadId());
    for (volatile LONG &slot : g_threads) {
        LONG seen = InterlockedCompareExchange(&slot, id, 0);
        if (seen == 0 || seen == id) break;
    }
}

__attribute__((naked, used)) void FrameThunk() {
    __asm__(
        "pushfl\n\t"
        "pushal\n\t"
        "movl %esp, %ebp\n\t"
        "subl $528, %esp\n\t"
        "andl $-16, %esp\n\t"
        "fxsave (%esp)\n\t"
        "leal 40(%ebp), %eax\n\t"
        "subl $12, %esp\n\t"
        "pushl %eax\n\t"
        "fninit\n\t"
        "call _OnFrame\n\t"
        "addl $16, %esp\n\t"
        "fxrstor (%esp)\n\t"
        "movl %ebp, %esp\n\t"
        "popal\n\t"
        "popfl\n\t"
        "jmp *_g_original\n\t");
}

}  // extern "C"

namespace {

void Watch() {
    Log("Watcher started. It counts frames and changes nothing in the world.");
    if (!FindTarget()) return;

    uint32_t table = 0;
    int which = -1;
    for (int i = 0; i < 6000 && which < 0; ++i) {
        uint32_t engine = Read32(g_target.enginePointer);
        table = engine ? Read32(engine) : 0;
        for (int k = 0; k < 2; ++k)
            if (table && table == g_target.tables[k]) which = k;
        if (which < 0) Sleep(100);
    }
    if (which < 0) {
        Log("The engine did not show up in 10 minutes. Doing nothing.");
        return;
    }
    uint32_t entry = table + 4 * kFrameSlot;
    uint32_t held = Read32(entry);
    Log("Engine is %s. Slot %u holds %#x.", kEngineNames[which], kFrameSlot, held);
    if (held != g_target.frameFunction) {
        Log("That is not the expected address. Something else may be using it. Doing nothing.");
        return;
    }
    g_original = held;
    uint32_t thunk = reinterpret_cast<uint32_t>(&FrameThunk);
    if (!SwapEntry(entry, held, thunk)) {
        Log("Could not swap the table entry. Doing nothing.");
        return;
    }
    Log("Watching until %d seconds of play with a player in the world.", WATCH_SECONDS);

    LONG64 activeBefore = 0, gameBefore = 0;
    LONG callsBefore = 0;
    double playSeconds = 0, playGame = 0, playCalls = 0;
    bool playerBefore = false;
    while (playSeconds < WATCH_SECONDS) {
        Sleep(LOG_EVERY_MS);
        LONG64 activeNow = Load(g_activeMicroseconds), gameNow = Load(g_gameMicroseconds);
        LONG callsNow = g_calls;
        double seconds = (activeNow - activeBefore) / 1e6;
        char player[64], partner[64];
        bool playerNow = DescribePerson(0x10, player, sizeof player);
        DescribePerson(0x14, partner, sizeof partner);
        Log("calls %ld  per second %.1f  slowest gap %.1f ms  threads %d  pauses %ld  player %s  partner %s", callsNow,
            seconds > 0 ? (callsNow - callsBefore) / seconds : 0.0,
            InterlockedExchange64(&g_worstMicroseconds, 0) / 1e3, ThreadCount(), g_pauses, player, partner);
        if (playerNow && playerBefore) {
            playSeconds += seconds;
            playGame += (gameNow - gameBefore) / 1e6;
            playCalls += callsNow - callsBefore;
        }
        activeBefore = activeNow;
        gameBefore = gameNow;
        callsBefore = callsNow;
        playerBefore = playerNow;
    }

    bool restored = SwapEntry(entry, thunk, held);
    Log(restored ? "Table entry put back." : "Table entry was changed by something else, left alone.");
    double match = 100.0 * playGame / playSeconds;
    int threads = ThreadCount();
    Log("Total: %.0f calls in %.0f seconds of play, %.1f per second.", playCalls, playSeconds, playCalls / playSeconds);
    Log("Frame times the game passed in add up to %.1f%% of real time.", match);
    Log("Threads that called it: %d (first %ld).", threads, g_threads[0]);
    bool pass = threads == 1 && match > 90 && match < 110;
    Log(pass ? "RESULT: PASS. Runs once per frame, always on the same thread."
             : "RESULT: NOT PASSED. See the numbers above.");
}

DWORD WINAPI Worker(void *) {
    wchar_t path[MAX_PATH];
    DWORD length = GetModuleFileNameW(g_self, path, MAX_PATH);
    if (length > 4 && length < MAX_PATH) {
        wcscpy(path + length - 4, L".log");
        g_log = _wfopen(path, L"w");
    }
    if (!g_log && GetTempPathW(MAX_PATH - 32, path)) {
        wcscat(path, L"lanoire-watcher.log");
        g_log = _wfopen(path, L"w");
    }
    QueryPerformanceFrequency(&g_frequency);
    Watch();
    if (g_log) fclose(g_log);
    g_log = nullptr;
    return 0;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = instance;
        DisableThreadLibraryCalls(instance);
        HMODULE pinned;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                           reinterpret_cast<const wchar_t *>(&DllMain), &pinned);
        HANDLE thread = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread);
    }
    return TRUE;
}
