#include "lobby.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

static int bad;
static std::string lines;
static void Check(const char* what, bool good) { printf("%s %s\n", good ? "ok  " : "FAIL", what); bad += !good; }
void Log(const char* fmt, ...) {
    char t[600];
    va_list a;
    va_start(a, fmt);
    vsnprintf(t, sizeof t, fmt, a);
    va_end(a);
    lines += t;
    lines += '\n';
}
static bool Says(const char* t) { return lines.find(t) != std::string::npos; }

static void* table[36];
static void** steam = table;
static int kind, room, made, left_;
static SteamId gone;
static unsigned long long ticket;
static SteamEvent* waits;
static unsigned long long waits_for;

static void Wrong() { printf("FAIL a method of Steam was called that we never use\n"); exit(1); }
static unsigned long long __attribute__((thiscall)) Create(void* self, int type, int most) {
    if (self != &steam) Wrong();
    made++; kind = type; room = most;
    return ticket;
}
static void __attribute__((thiscall)) Leave(void*, SteamId lobby) { left_++; gone = lobby; }
static void __cdecl Wait(SteamEvent* e, unsigned long long call) { waits = e; waits_for = call; }

struct Answer { int result, pad; SteamId lobby; };
static void Comes(int result, SteamId lobby, bool failed) {
    Answer a = {result, 0x55555555, lobby};
    typedef void(__attribute__((thiscall)) * Result)(SteamEvent*, const void*, bool, unsigned long long);
    ((Result)waits->table[0])(waits, &a, failed, waits_for);
}
static void Ask(unsigned long long number) {
    lines.clear();
    made = left_ = 0; gone = 0; waits = 0; waits_for = 0; ticket = number;
    TryLobby(&steam, Wait);
}

int main() {
    for (auto& m : table) m = (void*)Wrong;
    table[12] = (void*)Create;
    table[14] = (void*)Leave;
    const SteamId lobby = 0x0186000012345678ull;

    Ask(0x1122334455ull);
    Check("asks once, for a private lobby of two", made == 1 && kind == 0 && room == 2 && !left_ && lines.empty());
    typedef int(__attribute__((thiscall)) * Size)(SteamEvent*);
    Check("waits for the right answer", waits && waits_for == 0x1122334455ull && waits->number == 513 && ((Size)waits->table[2])(waits) == (int)sizeof(Answer));
    Comes(1, lobby, false);
    Check("made: said in the log, and the lobby is left at once", Says("Steam lobbies work for this game") && left_ == 1 && gone == lobby);
    Comes(1, lobby, false);
    Check("the same answer twice changes nothing", left_ == 1 && lines.find("lobbies") == lines.rfind("lobbies"));

    Ask(7); Comes(15, 0, false);
    Check("Steam says no: the reason is in the log, nothing to leave", Says("Steam says 15, access denied") && !left_);
    Ask(7); Comes(1, lobby, true);
    Check("no answer from Steam: said, nothing to leave", Says("no answer") && !left_);
    Ask(7); Comes(1, 0, false);
    Check("an answer without a lobby is not believed", !Says("Steam lobbies work") && !left_);
    Ask(0);
    Check("Steam does not take the question: said, nothing waits", Says("did not take the question") && !waits);
    Check("no lobby number in the log", !Says("0186") && !Says("305419896"));
    printf("%d failed\n", bad);
    return bad;
}
