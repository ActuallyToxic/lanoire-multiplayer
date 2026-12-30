// Finds the game's functions the plugins call, and checks that the code there is what we expect.
#pragma once
#include "look.h"
#include "place.h"
#include "walk.h"

bool FindGame(Game* g, Legs* l, Looks* k);   // false: something is different, so do nothing
bool TakeHold();                             // puts our answer in PartnerBehavior's table, see hold.h
