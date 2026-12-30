// Test B: both sides send a counter 20 times a second and measure what arrives.
#pragma once
#include "link.h"

struct Hi {
    DWORD run;             // different every time a side starts, so a restart is noticed
    DWORD count, clock;    // counts up by one a message; the sender's milliseconds
    DWORD echo, held;      // the newest clock heard from the other side, and how long ago it came
};
const int kHiSize = 28;
void PackHi(const Hi& h, BYTE* out);
bool UnpackHi(const BYTE* in, int size, Hi* h);

struct Hello {
    typedef void (*LogFn)(const char* fmt, ...);
    LogFn log;
    Link link;
    bool on, heard, open;
    DWORD run, count, sent, began, asked, said, frame, frame_gap;
    // about the other side
    DWORD their_run, first, last, got, again, bad, restarts, since, newest, newest_clock, silence, trips, best, worst;
    double trip_sum;
    int error;

    void Start(const Link& l, DWORD now, LogFn log);
    void Frame(DWORD now);     // once a frame
    void Stop(DWORD now);
    double Lost() const;       // percent
    void Numbers(DWORD now);
private:
    void Fresh(const Hi& h, DWORD now);
};
