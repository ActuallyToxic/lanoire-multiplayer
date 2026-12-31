// The receiving side: keeps the last messages as a path and decides how the partner should walk along it.
#pragma once
#include "message.h"
#include "walk.h"

// Where the partner should be, and what is coming.
struct Ahead {
    float want[3];         // where they should be now
    float known[3];        // the newest spot the other player really stood on
    float aim[3];          // where to send them: about a second ahead, on the real path as far as it is known
    float v[2];            // the speed to go, already up when a run is coming
};

struct Mirror {
    static const int kMax = 64;                    // a little over 3 seconds
    struct { DWORD t; float p[3]; } s[kMax];       // sender's time
    int n, next;
    bool any;
    DWORD count, heard, shift, creep;              // shift: our clock minus theirs, for the fastest message
    DWORD got, lost, late;
    BYTE state;
    float last[3];                                 // the newest spot, also in a car
    Hop hop;                                       // they jump: spots in the air are not kept, the path goes from take-off to landing
    DWORD hops;                                    // real jumps, counted when they land
    struct { DWORD t; float p[3], face[2], way[2]; BYTE state, gait; } raw[kMax];   // every spot, also in the air and on a ladder. Not in a car
    int raws, raw_next;
    void Clear();
    bool Take(const Body& b, DWORD now);           // false: old or double
    DWORD Quiet(DWORD now) const { return any ? now - heard : 0xFFFFFFFF; }   // since the last message
    DWORD Time(DWORD now, DWORD behind) const { return now - shift - behind; }
    bool At(DWORD t, float* out) const;            // blends; past the newest it stays there. false if empty
    bool Raw(DWORD t, float* out, BYTE* state, float* face = 0) const;   // the same for every spot, what they were doing and which way they looked
    bool Pace(DWORD t, float* v) const;
    bool Stick(DWORD t, int* gait, float* way) const;
    bool Look(DWORD t, Ahead* a) const;            // all of the above for time t. false if empty
    void Speed(float* v) const;                    // x and z, metres a second, over the last quarter second
private:
    int Back(int i) const { return (next + kMax - 1 - i) % kMax; }   // 0 is the newest
};

struct Order { int speed; float ratio, to[3]; };   // STAND: stop
// at: where the partner is. was: the last order's speed.
Order Steer(const float* at, const Ahead& a, int was);
