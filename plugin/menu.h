#pragma once
#include "party.h"

struct Page {
    wchar_t text[160];
    const wchar_t* yes;
    int act;
    SteamId who;
};
const int kPages = 12;
int MenuPages(const Party& p, Page* out);

struct MenuGame {
    DWORD links_ptr, screens_ptr, box_ptr, input_ptr;
    DWORD label_type, box_table;
    void **opening, **frame, **pick;
    DWORD show, size, words, pressed;
    DWORD after_pick;
};
bool FindMenu(DWORD slide, MenuGame* g);
bool AddMenu(const MenuGame& g, Party* p);
void MenuThread();
