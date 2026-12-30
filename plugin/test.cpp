// Tests outside the game: the stubs must not disturb the call they sit in, and the plugin must
// do nothing in a program that is not the game.
#include "watch.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

struct Thing {
    int k = 7;
    virtual int Zero() { return 1; }
    virtual int __thiscall One(int a, int b) { return k * 1000 + a * 10 + b; }
    virtual double __thiscall Two(double a, float b) { return k + a * b; }
    virtual void* __thiscall Three() { return this; }
};
static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }
static DWORD WINAPI Other(void* p) { for (int i = 0; i < 100000; i++) ((Thing*)p)->One(1, 2); return 0; }

// Same stubs, placed in this program's own import table.
static int Imports() {
    HMODULE me = GetModuleHandleA(0);
    void** s[3] = {FindImport(me, "KERNEL32.dll", "GetTickCount"), FindImport(me, "KERNEL32.dll", "MulDiv"),
                   FindImport(me, "kernel32.DLL", "GetACP")};
    Check("finds imports, any letter case in the file name", s[0] && s[1] && s[2]);
    Check("says no to an unknown function or file", !FindImport(me, "KERNEL32.dll", "NoSuch") && !FindImport(me, "none.dll", "MulDiv"));
    if (bad) return bad;
    void* w[3] = {*s[0], *s[1], *s[2]};
    UINT cp = GetACP();
    Check("swaps imports", SwapMethods(s, w));
    Check("says no once an entry was changed", !FindImport(me, "KERNEL32.dll", "MulDiv"));
    bool good = true;
    for (int i = 1; i <= 100000; i++) good &= MulDiv(i, 6, 3) == i * 2 && GetACP() == cp && GetTickCount() != 0;
    Check("imported calls still work, counts are exact", good && g_calls[0] == 100000 && g_calls[1] == 100000 && g_calls[2] == 100000);
    printf("%d failed\n", bad);
    return bad;
}

int main(int argc, char** argv) {
    if (argc > 1 && !strcmp(argv[1], "imports")) return Imports();
    Thing* volatile hold = new Thing;
    Thing* t = hold;
    void** vt = *(void***)t;
    void** slots[3] = {vt + 1, vt + 2, vt + 3};
    void* want[3] = {vt[1], vt[2], vt[3]};
    void* wrong[3] = {vt[1], vt[2], (void*)1};
    Check("refuses when an address is unexpected", !SwapMethods(slots, wrong) && vt[1] == want[0] && vt[2] == want[1]);
    Check("swaps when all match", SwapMethods(slots, want) && vt[1] != want[0]);
    MEMORY_BASIC_INFORMATION mi;
    VirtualQuery(vt, &mi, sizeof mi);
    Check("table is read-only again", mi.Protect == PAGE_READONLY);
    bool good = true;
    for (int i = 0; i < 1000000; i++) {
        t = hold;
        good &= t->One(i % 9, 3) == 7000 + (i % 9) * 10 + 3 && fabs(t->Two(i, .5f) - (7 + i * .5)) < 1e-9 && t->Three() == t;
    }
    Check("a million calls give the right answers", good);
    Check("counts are exact", g_calls[0] == 1000000 && g_calls[1] == 1000000 && g_calls[2] == 1000000);
    Check("thread id is right", g_tid[0] == (LONG)GetCurrentThreadId() && g_switch[0] == 1);
    HANDLE h[4];
    for (auto& x : h) x = CreateThread(0, 0, Other, t, 0, 0);
    WaitForMultipleObjects(4, h, TRUE, INFINITE);
    Check("counts are exact from 4 threads, and thread changes are seen", g_calls[0] == 1400000 && g_switch[0] > 1);
    if (argc > 1) { Check("plugin file loads", LoadLibraryA(argv[1]) != 0); Sleep(1500); }
    printf("%d failed\n", bad);
    return bad;
}
