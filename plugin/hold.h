// Holding: makes the game stop treating one person as "the partner who follows you".
// The game asks PartnerBehavior "do you want to run for this person?". While someone is held we
// answer no for them, so the game itself ends the behaviour and picks another, normally standing idle.
#pragma once
#include <windows.h>

// Puts our answer in the method table, only if it holds the expected function.
bool InstallHold(void** slot, void* expected);
void Hold(DWORD person);   // 0 lets go
DWORD Held();
LONG HoldAnswers();        // how often we answered no
