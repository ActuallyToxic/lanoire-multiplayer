// Gives a person another person's head, clothes and hat, with the game's own functions, and gives the old look back.
#pragma once
#include <windows.h>

struct Looks {             // addresses in the running game
    DWORD links;           // where the pointer to the table of links is kept
    DWORD actor, person;   // method tables: Actor, ActorInstance
    DWORD head, outfit, hat;
    DWORD set_link;        // puts an object in a 2-byte link and keeps the counts right
    DWORD refresh;         // rebuilds how a person looks
};
struct Look {
    DWORD head, outfit, hat;   // objects. hat may be 0
    bool hat_on;
};
struct Swap {              // everything needed to undo it
    DWORD actor[2];        // 0 player, 1 partner. 0 when nothing is swapped
    Look was[2];
    DWORD outfit_slot[2], hat_slot[2];   // what the override slots held before
};

DWORD Linked(const Looks& g, DWORD slot);              // the object a 2-byte link points to, or 0
const char* ReadLook(const Looks& g, DWORD person, Look* out);   // 0 when fine, else the reason
const char* SwapLooks(const Looks& g, DWORD player, DWORD partner, Swap* s);
bool UndoLooks(const Looks& g, Swap* s);               // false if a person was gone, the other one is still put right
bool PutAgain(const Looks& g, Swap* s);                // a load gave the clothes back: put them on again. true when it took
bool StillSwapped(const Looks& g, const Swap& s);
void NameOf(DWORD object, char* out, int size);
