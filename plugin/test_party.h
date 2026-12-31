// Two made-up PCs with a made-up Steam friends list, for the tests of joining and of the menu.
#pragma once
#include "test_two.h"
#include "party.cpp"
#include "invite.cpp"
static const std::string kOurs = "+secondbadge " + std::to_string(kJoinVersion);
#define kOurText kOurs.c_str()

static Party p[2];
static Invites inv[2];
static SteamEvent* events[2][2];
static std::string rich[2];
static int rich_calls[2];
static bool stranger, no_rich;
static SteamId extra[2];

static void __cdecl Register(SteamEvent* e, int number) { e->flags |= 1; e->number = number; events[who][number == 1202] = e; }
static void __attribute__((thiscall)) Wrong(void*) { printf("FAIL a Steam function we do not know was called\n"); exit(1); }
static bool __attribute__((thiscall)) Has(void*, SteamId w, int flags) { return flags == 4 && !stranger && (w == A || w == B || w == C); }
static bool __attribute__((thiscall)) Rich(void*, const char* key, const char* v) {
    if (strcmp(key, "connect") || no_rich) return false;
    rich[who] = v;
    rich_calls[who]++;
    return true;
}
static bool playing[3], no_invite;                  // A, B and C have the game open; Steam refuses invites
static const char* names[3];
static SteamId invited[2];
static int Which(SteamId w) { return w == A ? 0 : w == B ? 1 : w == C ? 2 : 3; }
static int __attribute__((thiscall)) HowMany(void*, int flags) { return flags == 4 ? 3 : -1; }
static SteamId* __attribute__((thiscall)) ByNumber(void*, SteamId* to, int i, int flags) {
    const SteamId all[3] = {who ? A : B, C, 5};        // the last one is broken
    *to = flags == 4 && i >= 0 && i < 3 ? all[i] : 0;
    return to;
}
static const char* __attribute__((thiscall)) NameIs(void*, SteamId w) { return Which(w) < 3 ? names[Which(w)] : 0; }
static bool __attribute__((thiscall)) Plays(void*, SteamId w, void* out) {
    DWORD* game = (DWORD*)out;
    memset(game, 0xCC, 24);                            // the real one is 24 bytes
    game[0] = Which(w) < 3 && playing[Which(w)] ? 110800 : 220;
    game[1] = 0;
    return Which(w) < 3;
}
static const char* __attribute__((thiscall)) Theirs(void*, SteamId w, const char* key) {
    static std::string s;
    s = strcmp(key, "connect") || Which(w) > 1 ? "" : rich[Which(w)];
    return s.c_str();
}
static bool __attribute__((thiscall)) Invited(void*, SteamId w, const char* text) {
    if (no_invite || strcmp(text, kOurText)) return false;
    invited[who] = w;
    return true;
}
static void* pals_table[44];
static void** pals = pals_table;
static void FriendsTable() {
    for (void*& f : pals_table) f = (void*)&Wrong;
    pals_table[3] = (void*)&HowMany; pals_table[4] = (void*)&ByNumber; pals_table[7] = (void*)&NameIs; pals_table[8] = (void*)&Plays;
    pals_table[10] = (void*)&Has; pals_table[34] = (void*)&Rich; pals_table[36] = (void*)&Theirs; pals_table[39] = (void*)&Invited;
}

static void Tell(int c, int which, const void* data) {
    SteamEvent* e = events[c][which];
    who = c;
    ((void(__attribute__((thiscall))*)(SteamEvent*, const void*))e->table[1])(e, data);
}
static void Joins(int c, SteamId id, const char* text) {
    BYTE d[264] = {};
    memcpy(d, &id, 8);
    lstrcpynA((char*)d + 8, text, 256);
    Tell(c, 0, d);
}
static bool Click(int c) {
    if (rich[!c].empty()) return false;
    Joins(c, c ? A : B, rich[!c].c_str());
    return true;
}
static void PartyStep(int c, int keys) {
    if (t_knocks[c]) {
        SteamId id = c ? A : B;
        t_knocks[c] = 0;
        if (!t_let[c]) Tell(c, 1, &id);
    }
    if (extra[c]) { Tell(c, 1, &extra[c]); extra[c] = 0; }
    p[c].Frame(Ticks(c), keys, front[c], away[c]);
}
static void Fresh(int c) {
    who = c;
    p[c].Begin(game[c], legs, Looks());
    Listen(&inv[c], &pals, &net[c], Register);
    p[c].steam = &inv[c];
    rich[c].clear();
    box[c].clear();
    t_let[c] = false;
    held[c] = 0;
}
static void New(float apart) {
    World(apart);
    stranger = no_rich = no_invite = false;
    playing[0] = playing[1] = true; playing[2] = false;
    names[0] = "Ann"; names[1] = "Bob"; names[2] = "Cem";
    invited[0] = invited[1] = 0;
    t_accepts = 0;
    for (int c = 0; c < 2; c++) { Fresh(c); t_knocks[c] = t_sends[c] = rich_calls[c] = 0; extra[c] = 0; }
}
static bool Paired() { return p[0].both.role == HOST && p[1].both.role == GUEST && held[0] == P(0, 1) && held[1] == P(1, 1); }
static bool Apart() { return !p[0].both.role && !p[1].both.role && !held[0] && !held[1]; }
[[maybe_unused]] static void Meet() { New(10); One(0, KEY_OPEN); Go(1); Click(1); Go(8); }
[[maybe_unused]] static int Count(int c, const char* text) {
    int n = 0;
    for (size_t at = 0; (at = lines[c].find(text, at)) != std::string::npos; at++) n++;
    return n;
}
