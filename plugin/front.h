#pragma once
#include "focus.h"

struct Front {
    Focus focus;
    DWORD told, black, asks, answer;
    void **blit, **clip, **place, **capture;
};

bool FindFront(DWORD slide, Front* f);
bool StayWindowed(const Front& f);
void GuardFront(const Front& f, void (*steam)());
const char* KeepFront(bool connected, bool front, DWORD now);
