// Decides whether the partner may be moved, and moves them once with the game's own function.
#pragma once
#include <windows.h>

struct Game {
    DWORD manager_ptr;     // where the PlayableCharacterManager pointer is kept
    DWORD actor_vtable;    // ActorInstance's method table
    DWORD place;           // the game's "put this person here" function
};

// 0 when it is safe, else the reason in plain words. Fills in both people.
const char* WhyNot(const Game& g, DWORD* player, DWORD* partner, float most = 50);

// The partner's own rotation, this many metres to the player's side and ahead of them.
// out must be on a 16-byte boundary.
void Target(DWORD player, DWORD partner, float side, float ahead, float* out);

// Calls the game's function. Only from the game's main thread.
void Place(const Game& g, DWORD person, const float* where);

const float* Pos(DWORD person);   // x, height, z
float Apart(DWORD a, DWORD b);
DWORD Read(DWORD address);        // 4 bytes, or 0 if the address is bad
