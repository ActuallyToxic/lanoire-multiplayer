#pragma once
#include "place.h"

struct Clock {
    DWORD cases_ptr;
    DWORD set;
};
const int kClockSize = 12, kDay = 86400;

bool FindClock(DWORD slide, Clock* c);
int DaySecond(const Clock& c);
bool SetDaySecond(const Clock& c, int second);
int ClockOff(int mine, int theirs);
void PackClock(int second, BYTE* out);
int UnpackClock(const BYTE* in, int size);
