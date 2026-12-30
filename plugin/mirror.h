// The receiving side: keeps the last messages as a path and decides how the partner should walk along it.
#pragma once
#include "message.h"

struct Mirror {
    static const int kMax = 64;                    // a little over 3 seconds
    struct { DWORD t; float p[3]; } s[kMax];       // sender's time
    int n, next;
    bool any;
    DWORD count, heard, shift, creep;              // shift: our clock minus theirs, for the fastest message
    DWORD got, lost, late;
    BYTE state;
    float last[3];                                 // the newest spot, also in a car
    void Clear();
    bool Take(const Body& b, DWORD now);           // false: old or double
    DWORD Quiet(DWORD now) const { return any ? now - heard : 0xFFFFFFFF; }   // since the last message
    DWORD Time(DWORD now, DWORD behind) const { return now - shift - behind; }
    bool At(DWORD t, float* out) const;            // blends; past the newest it stays there. false if empty
    void Speed(float* v) const;                    // x and z, metres a second, over the last quarter second
private:
    int Back(int i) const { return (next + kMax - 1 - i) % kMax; }   // 0 is the newest
};

struct Order { int speed; float ratio, to[3]; };   // STAND: stop
// at: where the partner is. want: where they should be. v: how fast the other player goes. was: the last order's speed.
Order Steer(const float* at, const float* want, const float* v, int was);
