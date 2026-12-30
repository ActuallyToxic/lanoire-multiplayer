#include "car.h"
#include "name.h"
#include "notes.h"
#include "support.h"
#include "watch.h"
#include <string.h>
#include <wchar.h>

static const DWORD kBase = 0x400000;
static Game g_game;
static Cars g_cars;
static Notes g_notes;
static Run g_run;
static wchar_t g_file[MAX_PATH];
static void(__cdecl* g_steam)();

static bool InFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

static bool Hit(int key, bool front, bool* was) {
    bool down = front && (GetAsyncKeyState(key) & 0x8000), hit = down && !*was;
    *was = down;
    return hit;
}

static void Frame() {
    static bool f11, f6;
    static DWORD then;
    DWORD now = GetTickCount(), ms = now - then;
    then = now;
    bool front = InFront(), notes = Hit(VK_F11, front, &f11), car = Hit(VK_F6, front, &f6);
    if (!notes && !car && !CarTestRunning()) return;
    DWORD player = PlayerOnFoot(g_game);
    if (notes) {
        const char* no = CarTestRunning() ? "the car test is running" : PressNotes(g_notes, player, g_run, g_file, Log);
        if (no) Log("F11: %s", no);
    } else if (car) {
        const char* no = StartCarTest(g_cars, player, Log);
        if (no) Log("F6: %s", no);
    } else if (front && player) {
        StepCarTest(g_cars, ms > 100 ? 100 : ms, Log);
    }
}

extern "C" __attribute__((force_align_arg_pointer)) void __cdecl SteamHook() {
    g_steam();
    Frame();
}

struct Code { DWORD at; BYTE start[9]; };
static const Code kCode[] = {
    {0xB44470, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x4C}},
    {0x95C7C0, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68}},
    {0x95C970, {0x51, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x10, 0x8B, 0x8D}},
    {0x95BC60, {0x51, 0x56, 0x8B, 0xF1, 0x8D, 0x86, 0x50, 0x01, 0x00}},
    {0x95BCA0, {0x51, 0x56, 0x57, 0x8B, 0xF9, 0x8D, 0xB7, 0x50, 0x01}},
    {0x9D5440, {0x57, 0x8B, 0xF9, 0x80, 0x7F, 0x51, 0xFF, 0x74, 0x06}},
    {0x9CE190, {0x0F, 0xB7, 0x8E, 0x98, 0x01, 0x00, 0x00, 0x0F, 0xB7}},
    {0x9D5DA0, {0x56, 0x8B, 0xF1, 0x57, 0x8D, 0x7E, 0x3C, 0xE8, 0x14}},
    {0x9D5DD0, {0x56, 0x8B, 0xF1, 0x57, 0x8D, 0x7E, 0x3C, 0xE8, 0x34}},
    {0xC146C8, {0x33, 0xC4, 0x50, 0x8D, 0x44, 0x24, 0x38, 0x64, 0xA3}},
};
struct Entry { DWORD table, holds; };
static const Entry kEntries[] = {
    {0x11E400C + 16, 0x95BC60}, {0x11E400C + 20, 0x95BCA0}, {0x11E4ACC + 16, 0x9D5DA0},
    {0x11E4ACC + 20, 0x9D5DD0}, {0x11AF5CC + 4, 0xD0B1B0}, {0x11AF5CC + 8, 0xD0B210},
};

static bool FindRun() {
    HMODULE self = 0;
    FILETIME born, a, b, c;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&Frame, &self);
    DWORD n = GetModuleFileNameW(self, g_file, MAX_PATH);
    wchar_t* cut = wcsrchr(g_file, L'\\');
    if (!n || !cut || cut - g_file > MAX_PATH - 40) return false;
    wcscpy(cut + 1, L"" MOD "-notebook.bin");
    if (!GetProcessTimes(GetCurrentProcess(), &born, &a, &b, &c)) return false;
    g_run = {GetCurrentProcessId(), born.dwLowDateTime, born.dwHighDateTime, (DWORD)GetModuleHandleW(0)};
    return true;
}

void Start() {
    Log("---- shared world test plugin loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) {
        Log("Not build 2675.1. Doing nothing.");
        return;
    }
    DWORD s = (DWORD)GetModuleHandleW(0) - kBase;
    bool same = true;
    for (const Entry& e : kEntries) same = same && Read(e.table + s) == e.holds + s;
    for (const Code& c : kCode) same = same && !memcmp((void*)(c.at + s), c.start, sizeof c.start);
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!same || !slot) {
        Log("The game's code was not as expected. Doing nothing.");
        return;
    }
    if (!FindRun()) {
        Log("Could not find a place for the notebook file. Doing nothing.");
        return;
    }
    Shared shared = {0x15264D4 + s, 0x13F1264 + s, 0x11AF5CC + s};
    g_game = {0x1526508 + s, 0x112682C + s, 0x541340 + s};
    g_cars = {shared, 0x1526690 + s, 0x11E400C + s, 0xB44470 + s, 0x95C7C0 + s, 0x95C970 + s};
    g_notes = {shared,         0x1526570 + s, 0x1526578 + s, 0x1526594 + s, 0x11E4ACC + s, 0x12476F4 + s,
               0x11E4C8C + s, 0x11E4B30 + s, 0x11E4768 + s, 0x11E3D48 + s, 0x9D5440 + s, 0x9CE190 + s, 0xC146B0 + s};
    g_steam = (void(__cdecl*)()) * slot;
    if (!SwapOne(slot, (void*)SteamHook)) {
        Log("Could not swap the entry. Doing nothing.");
        return;
    }
    Log("Ready. F11 in a case with a notebook: restart test, F11 again puts it back. F6 in the open: car test.");
}
