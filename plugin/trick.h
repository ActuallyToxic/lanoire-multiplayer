// The second message: a jump or a climb, with the numbers the other PC needs to play the same move at the same moment.
#pragma once
#include <windows.h>

enum { JUMP = 1, CLIMB = 2 };
enum { STILL = 2, UP = 3, DOWN = 4, SLIDE = 5, OFF_TOP = 6, OFF_BOTTOM = 7 };   // the game's own numbers for what someone on a ladder does
struct Trick {
    BYTE kind, n;          // n: counts up with every new jump or climb
    BYTE what;             // a climb: one of the numbers above. A jump: 1 if they were faster than a walk
    DWORD count, clock;    // the sender's milliseconds. A jump: when it began, so it is the same in every message about it
    float spot[3];         // a jump: where it began. A climb: the end of the ladder or pipe where they got on
    float to[3];           // a jump: where it ends, a place in the world
    float way[2];          // a jump: the direction they ran in, x and z
    float up;              // a climb: how far up, in metres
    DWORD anim;            // a jump: the game's number for the animation, only for the log
};
const int kTrickSize = 60;
void PackTrick(const Trick& a, BYTE* out);                 // writes kTrickSize bytes
bool UnpackTrick(const BYTE* in, int size, Trick* a);      // false: not ours, or a number is not sane

// The sending side: watches your own person. Call Look once a frame. True while there is something to tell.
struct Telling {
    Trick act;
    BYTE n;
    bool on;
    float old[2][3];       // where they were a moment ago, for the direction
    DWORD at[2];
    bool Look(DWORD player, DWORD now);
};

// The receiving side: keeps what the other player did, in their time.
struct Doing {
    static const int kMax = 32;
    Trick jump;              // the newest jump
    bool any, done;        // done: the partner made it, or it was too late for it
    Trick climb;             // where the newest climb is
    struct Step { DWORD t; float up; BYTE what, n; } s[kMax];
    int steps, next;
    void Clear();
    void Take(const Trick& a);
    bool Climbing(DWORD t, Step* out) const;           // what they did on the ladder at time t. false: they were not on one
};
