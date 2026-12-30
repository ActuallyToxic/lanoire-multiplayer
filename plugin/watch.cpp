#include "watch.h"

extern "C" {
volatile LONG g_calls[3];
volatile LONG g_tid[3];
volatile LONG g_switch[3];
void* g_orig[3];
}

// Keeps every register, the flags and the stack as they were. fs:[0x24] is the current thread id.
#define STUB(n, off)                                  \
    __asm__(".intel_syntax noprefix\n"                \
            ".globl _Stub" #n "\n_Stub" #n ":\n"      \
            "pushfd\n push eax\n"                     \
            "mov eax, fs:[0x24]\n"                    \
            "xchg dword ptr [_g_tid+" #off "], eax\n" \
            "cmp eax, fs:[0x24]\n je 1f\n"            \
            "lock inc dword ptr [_g_switch+" #off "]\n" \
            "1: lock inc dword ptr [_g_calls+" #off "]\n" \
            "pop eax\n popfd\n"                       \
            "jmp dword ptr [_g_orig+" #off "]\n"      \
            ".att_syntax prefix\n");
STUB(0, 0)
STUB(1, 4)
STUB(2, 8)

bool SwapMethods(void** const slots[3], void* const expected[3]) {
    void* const stubs[3] = {(void*)Stub0, (void*)Stub1, (void*)Stub2};
    for (int i = 0; i < 3; i++)
        if (*slots[i] != expected[i]) return false;
    for (int i = 0; i < 3; i++) g_orig[i] = expected[i];
    DWORD old[3];
    int open = 0;
    while (open < 3 && VirtualProtect(slots[open], 4, PAGE_READWRITE, &old[open])) open++;
    if (open == 3)
        for (int i = 0; i < 3; i++) InterlockedExchangePointer(slots[i], stubs[i]);
    DWORD x;
    while (open-- > 0) VirtualProtect(slots[open], 4, old[open], &x);
    return *slots[0] == stubs[0];
}

void** FindImport(HMODULE program, const char* dll, const char* func) {
    BYTE* b = (BYTE*)program;
    auto nt = (IMAGE_NT_HEADERS32*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
    DWORD rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!rva) return 0;
    for (auto d = (IMAGE_IMPORT_DESCRIPTOR*)(b + rva); d->Name; d++) {
        if (lstrcmpiA((char*)b + d->Name, dll) || !d->OriginalFirstThunk) continue;
        auto names = (IMAGE_THUNK_DATA32*)(b + d->OriginalFirstThunk);
        auto addrs = (void**)(b + d->FirstThunk);
        for (int i = 0; names[i].u1.AddressOfData; i++) {
            if (IMAGE_SNAP_BY_ORDINAL32(names[i].u1.Ordinal)) continue;
            if (lstrcmpA((char*)((IMAGE_IMPORT_BY_NAME*)(b + names[i].u1.AddressOfData))->Name, func)) continue;
            HMODULE m = GetModuleHandleA(dll);
            return m && addrs[i] == (void*)GetProcAddress(m, func) ? &addrs[i] : 0;
        }
    }
    return 0;
}

bool SwapOne(void** slot, void* to) {
    DWORD old, x;
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) return false;
    InterlockedExchangePointer(slot, to);
    VirtualProtect(slot, 4, old, &x);
    return true;
}
