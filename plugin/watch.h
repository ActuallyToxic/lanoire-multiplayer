// Counts calls to three methods without changing what they do.
// Each table entry is swapped for a small stub that counts, then jumps to the original.
#pragma once
#include <windows.h>

extern "C" {
extern volatile LONG g_calls[3];    // times each method was called
extern volatile LONG g_tid[3];      // thread that called it last
extern volatile LONG g_switch[3];   // times the calling thread differed from the one before
extern void* g_orig[3];
void Stub0(); void Stub1(); void Stub2();
}

// Swaps all three entries, or none if any does not hold the expected address.
// Works for a class's method table and for the program's import table.
bool SwapMethods(void** const slots[3], void* const expected[3]);

// The entry in a program's import table for dll!func, or 0 if it is not there or no longer
// points at the real function.
void** FindImport(HMODULE program, const char* dll, const char* func);

// Changes one table entry and puts the page protection back.
bool SwapOne(void** slot, void* to);
