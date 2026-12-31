// Makes a person walk with the game's own movement functions, and records and replays a path.
#pragma once
#include "puppet.h"

struct Legs {          // addresses of the game's functions
    DWORD go;          // go to a point
    DWORD speed;       // set walk, jog, run or sprint
    DWORD stop;        // stop walking
    DWORD end_idle;    // the idle behaviour's own "I am ending" step
    Moves moves;       // the exact spot, jumps and ladders
};
enum { STAND = -2, WALK = 0, JOG = 1, RUN = 2, SPRINT = 3 };   // the game's own numbers

// True if this person's movement part looks right. Check before every call below.
bool LegsOk(DWORD person);
void GoTo(const Legs& f, DWORD person, const float* spot, int speed, bool map = true, float ratio = 1);   // map: only use spots on the walking map. ratio: faster or slower, the game uses 0.5 to 1.2
void SetPace(const Legs& f, DWORD person, int speed, float ratio);
void StopWalk(const Legs& f, DWORD person);
bool Going(DWORD person);
enum { NO_PATH = 9 };
int PathState(DWORD person);   // below 0: the game found no way there, 0: still working on it, above: fine, NO_PATH: there is none
void EndIdle(const Legs& f, DWORD person);
void Describe(DWORD person, char* out);   // movement and idle state in one line, out holds 200

const int kMaxSamples = 201;   // 20 seconds, 10 a second
struct Track {
    int n;
    DWORD ms[kMaxSamples];
    float p[kMaxSamples][3];
    void Clear() { n = 0; }
    bool Add(DWORD t, const float* pos);          // false when full
    DWORD Length() const { return n ? ms[n - 1] : 0; }
    void At(DWORD t, float* out) const;           // in between samples it blends
    float SpeedAt(DWORD t) const;                 // metres a second, over half a second
    float Distance() const;
};
// Notices when someone has stopped although they should be walking.
struct Stuck {
    float p[3];
    DWORD since;
    void Reset(const float* pos, DWORD now);
    DWORD For(const float* pos, DWORD now);   // milliseconds without moving a quarter metre
};
// Notices a jump over a fence. The game calls that "on foot" the whole time, so only the height tells. Measured on 20 real jumps on
// 2026-12-30: 1.1 to 1.9 s long, 1.75 to 2.1 m up, and up to a second nearly still on top.
struct Hop {
    bool on, up, any, landed;  // landed: the last one ended on the ground, not by taking too long
    float base, top, p[3];     // height before it, highest point, the spot at the last look
    float rose, low;           // how fast it went up or down at the last look, and the height at the look before that
    DWORD since, last, first;  // since: the last look before it began. first: the look before the last one
    int steady;
    void Reset() { on = any = false; }
    bool Step(const float* pos, DWORD now);   // looks 5 times a second. True once, when a jump is over
};
// Spots the player stood on, so the ground height there is known.
struct Trail {
    int n, next;
    float p[64][3];
    void Add(const float* pos);                        // skips spots under a metre from the last one
    const float* Near(const float* pos, float want) const;   // 3 to 15 metres away, closest to want; 0 if none
};
int SpeedName(float metres_a_second);             // which of the game's speeds fits
float Flat(const float* a, const float* b);       // distance, ignoring height
