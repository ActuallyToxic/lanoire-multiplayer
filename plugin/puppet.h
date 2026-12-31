// Moves the partner like a puppet: puts him on an exact spot every frame, and starts a jump or a climb with the game's own functions.
// Everything here only from the game's main thread.
#pragma once
#include "trick.h"

struct Moves {             // addresses of the game's functions. set 0: not found, use none of them
    DWORD set;             // move a person to a spot, the light way
    DWORD find_jump;       // is there something to jump over from here, in this direction? The same one the game uses for you
    DWORD jump;            // start a jump
    DWORD climbables;      // where the list of ladders and pipes is kept
    DWORD find_climb;      // the nearest end of a ladder or pipe
    DWORD clean, climb;    // get ready for it, get on it
    DWORD change;          // change what a person is doing
    DWORD fall, limp;      // let somebody fall; let somebody who fell stay down
    DWORD nudge, face;
    DWORD steps;
};
bool FindMoves(DWORD slide, Moves* m);                          // false: something is different, and then *m is empty
void SetSpot(const Moves& m, DWORD who, const float* p);
void Nudge(const Moves& m, DWORD who, const float* p);
void FaceWay(const Moves& m, DWORD who, const float* face);
const char* Lead(const Moves& m, DWORD who, int gait, const float* way, float ratio);
void Unlead(DWORD who);
void Unhook(DWORD who);
int GaitNow(DWORD who);
float LooksOff(DWORD who, const float* face);
bool InJump(DWORD who);                                         // on foot and in the air by the game's own jump
const char* JumpNow(const Moves& m, DWORD who, const Trick& a);   // 0: he jumps. Else why not
const char* ClimbOn(const Moves& m, DWORD who, const Trick& a, const Doing::Step& s);
void ClimbGo(DWORD who, const Doing::Step& s, DWORD ms);        // while he is on it: up, down or still, and as far up as they are
void ClimbFree(DWORD who);                                      // the game goes on with him by itself
void ClimbOff(const Moves& m, DWORD who);                       // on foot again
bool Down(DWORD who);                                           // he fell, or lies dead
bool KnockDown(const Moves& m, DWORD who);
void StayDown(const Moves& m, DWORD who);
void GetUp(const Moves& m, DWORD who);
bool Acting(DWORD who);                                         // he plays a small scene, like looking at his watch
void StopActing(const Moves& m, DWORD who);
float TurnTo(DWORD who, const float* face, DWORD ms);           // gives how far off he was
