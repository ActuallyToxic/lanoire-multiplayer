#pragma once
#include "world.h"

struct Notes {
    Shared shared;
    DWORD case_manager_ptr;
    DWORD notebook_ptr;
    DWORD popup_ptr;
    DWORD list_vtable;
    DWORD group_vtable;
    DWORD clue_vtable;
    DWORD place_vtable;
    DWORD person_vtable;
    DWORD objective_vtable;
    DWORD add;
    DWORD refresh;
    DWORD popup;
};

struct Run {
    DWORD pid, born_low, born_high, base;
};

const char* PressNotes(const Notes& n, DWORD player, const Run& run, const wchar_t* file, LogFn log);
bool NotesShown();
