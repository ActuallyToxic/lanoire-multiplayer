#include "calm.h"
#include "watch.h"

typedef int(__attribute__((thiscall)) * WantsFn)(void* self, DWORD person, void* data);
static const int kKinds = 48, kMost = 256;
static struct { DWORD table; WantsFn real; } g_kinds[kKinds];
static int g_count;
static volatile LONG g_calm[kMost], g_top;

bool IsCalm(DWORD person) {
    for (int i = 0, n = g_top; i < n; i++) if ((DWORD)g_calm[i] == person) return person != 0;
    return false;
}
static int __attribute__((thiscall)) Wants(void* self, DWORD person, void* data) {
    if (IsCalm(person)) return 0;
    DWORD table = *(DWORD*)self;
    for (int i = 0; i < g_count; i++) if (g_kinds[i].table == table) return g_kinds[i].real(self, person, data);
    return 0;
}
bool InstallCalm(const DWORD* tables, const DWORD* expected, int n) {
    if (g_count || n > kKinds) return false;
    for (int i = 0; i < n; i++) if (*(DWORD*)(tables[i] + 8) != expected[i]) return false;
    for (int i = 0; i < n; i++) g_kinds[i] = {tables[i], (WantsFn)expected[i]};
    g_count = n;
    for (int i = 0; i < n; i++) if (!SwapOne((void**)(tables[i] + 8), (void*)Wants)) return false;
    return true;
}
void Calm(DWORD person, bool on) {
    int free_ = -1;
    for (int i = 0; i < g_top; i++) {
        if ((DWORD)g_calm[i] == person) {
            if (!on) InterlockedExchange(&g_calm[i], 0);
            return;
        }
        if (!g_calm[i] && free_ < 0) free_ = i;
    }
    if (!on || !person) return;
    if (free_ < 0) {
        if (g_top >= kMost) return;
        free_ = g_top;
        InterlockedExchange(&g_calm[free_], (LONG)person);
        InterlockedIncrement(&g_top);
        return;
    }
    InterlockedExchange(&g_calm[free_], (LONG)person);
}
void CalmNobody() {
    for (int i = 0; i < g_top; i++) InterlockedExchange(&g_calm[i], 0);
}
