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
    DWORD objective_vtable;
    DWORD add;
    DWORD refresh;
    DWORD popup;
};

const char* PressNotes(const Notes& n, DWORD player, LogFn log);
bool NotesShown();
