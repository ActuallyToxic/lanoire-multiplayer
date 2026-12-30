#pragma once
#include <windows.h>

struct EventPlaces {
    DWORD people, cars, player, happenings, cases, scenes, talks, weather, links, saving;
    const struct EventScreen* screens;
    int screen_count;
};
struct EventScreen { DWORD at; const char* name; };

bool OpenEvents(const wchar_t* folder, const wchar_t* name);
void CloseEvents();
void Event(const char* more, const char* fmt, ...);
void EventLine(const char* text);
void FlushEvents(DWORD now);

int HookEvents(DWORD slide);
void What(DWORD object, char* out, int size);
void ClassOf(DWORD object, char* out, int size);
DWORD EventLinked(DWORD link);
void EventLinks(DWORD links);

EventPlaces GamePlaces(DWORD slide);
void WatchEvents(const EventPlaces& g, DWORD now);
