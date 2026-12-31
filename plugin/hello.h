// Keeps in touch with the friend: both sides send a counter and measure what arrives. Test B is only this, 20 times a second.
// The two-PC plugin uses it once a second, to know if the friend is there, their role, and if they are in the game.
#pragma once
#include "link.h"

struct Hi {
    DWORD run;             // different every time a side starts, so a restart is noticed
    DWORD count, clock;    // counts up by one a message; the sender's milliseconds
    DWORD echo, held;      // the newest clock heard from the other side, and how long ago it came
    DWORD role, front;     // 0 none, 1 host, 2 guest; and 0 not in the game window, 1 in it, 2 goodbye. One byte each when sent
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
    DWORD ping;                // the last trips, smoothed
    DWORD slow;                // trips of a second or more: one of the games stood still. Not in the average
    // Set these after Start, if wanted.
    DWORD every, role, front;  // milliseconds between messages; what to tell the friend
    bool plain;                // no numbers and no result in the log
    bool (*other)(void* me, const BYTE* data, int size, DWORD now);   // gets messages that are not a hello. false: not understood
    void* me;
    DWORD their_role, their_front;

    void Start(const Link& l, DWORD now, LogFn log);
    void Frame(DWORD now);     // once a frame
    void Stop(DWORD now);
    double Lost() const;       // percent
    void Numbers(DWORD now);
private:
    void Fresh(const Hi& h, DWORD now);
};
