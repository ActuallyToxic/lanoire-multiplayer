#pragma once
#include "place.h"

typedef void (*LogFn)(const char* fmt, ...);

struct Shared {
    DWORD weak_ptr;
    DWORD stream_ptr;
    DWORD stream_vtable;
};

const int kSaveMethod = 4, kLoadMethod = 5;

BYTE ByteAt(DWORD a);
void TextAt(DWORD a, char* out, int size);
DWORD Linked(const Shared& s, DWORD at);
DWORD PlayerOnFoot(const Game& g);
int RunStream(const Shared& s, DWORD object, int method, BYTE* bytes, int size);
