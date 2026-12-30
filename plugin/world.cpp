#include "world.h"
#include <string.h>

BYTE ByteAt(DWORD a) { return (BYTE)Read(a); }

void TextAt(DWORD a, char* out, int size) {
    SIZE_T n = 0;
    memset(out, 0, size);
    for (int i = 0; i < size - 1; i++)
        if (!ReadProcessMemory(GetCurrentProcess(), (void*)(a + i), out + i, 1, &n) || !out[i]) break;
}

DWORD Linked(const Shared& s, DWORD at) {
    DWORD i = Read(at) & 0xFFFF, m = Read(s.weak_ptr), table = m ? Read(m + 8) : 0;
    return i != 0xFFFF && table ? Read(table + i * 8 + 4) : 0;
}

DWORD PlayerOnFoot(const Game& g) {
    DWORD m = Read(g.manager_ptr), p = m ? Read(m + 0x10) : 0;
    return p && Read(p) == g.actor_vtable && Read(p + 0x18C) == p + 0x1A60 ? p : 0;
}

struct Stream {
    DWORD vtable;
    DWORD unused1;
    BYTE* data;
    DWORD size, at;
    DWORD unused2;
};

__attribute__((noinline)) int RunStream(const Shared& s, DWORD object, int method, BYTE* bytes, int size) {
    volatile DWORD* global = (volatile DWORD*)s.stream_ptr;
    if (*global) return -1;
    volatile Stream stream = {s.stream_vtable, 0, bytes, (DWORD)size, 0, 0};
    *global = (DWORD)&stream;
    typedef void(__attribute__((thiscall)) * Fn)(DWORD);
    ((Fn)(*(DWORD**)object)[method])(object);
    *global = 0;
    return stream.at <= (DWORD)size ? (int)stream.at : -1;
}
