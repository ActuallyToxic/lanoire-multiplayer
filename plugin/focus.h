#pragma once
#include <windows.h>

struct Focus {
    DWORD option;
    DWORD window_ptr;
    DWORD devices_ptr;
    DWORD keyboard_vtable;
    DWORD mouse_vtable;
};

bool FindFocus(DWORD slide, Focus* f);
bool KeepRunning(const Focus& f, bool on);
bool IsFullscreen(const Focus& f);
int LetGoOfKeys(const Focus& f, bool away);
const char* Stay(const Focus& f, bool connected, bool front);
