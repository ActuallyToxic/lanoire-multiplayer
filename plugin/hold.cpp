#include "hold.h"
#include "watch.h"

typedef int(__attribute__((thiscall)) * WantsFn)(void* self, DWORD person, void* data);
static WantsFn g_real;
static volatile LONG g_held, g_answers;

// May be called from any thread, so it only reads one number and counts.
static int __attribute__((thiscall)) Wants(void* self, DWORD person, void* data) {
    if (person && (DWORD)g_held == person) {
        InterlockedIncrement(&g_answers);
        return 0;
    }
    return g_real(self, person, data);
}

bool InstallHold(void** slot, void* expected) {
    if (*slot != expected) return false;
    g_real = (WantsFn)expected;
    return SwapOne(slot, (void*)Wants);
}
void Hold(DWORD person) { InterlockedExchange(&g_held, (LONG)person); }
DWORD Held() { return (DWORD)g_held; }
LONG HoldAnswers() { return g_answers; }
