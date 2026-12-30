#include "link.h"
#include <string.h>

// Order of the methods in SteamNetworking005, from the public headers: 0 send, 1 is there one, 2 read, 3 accept,
// 4 close, 5 close channel, 6 state. The game's compiler passes `this` in ecx and the callee clears the stack.
#define METHOD(object, n, type) ((type)(*(void***)(object))[n])
typedef bool(__attribute__((thiscall)) * SendFn)(void*, SteamId, const void*, DWORD, int, int);
typedef bool(__attribute__((thiscall)) * AnyFn)(void*, DWORD*, int);
typedef bool(__attribute__((thiscall)) * ReadFn)(void*, void*, DWORD, DWORD*, SteamId*, int);
typedef bool(__attribute__((thiscall)) * CloseFn)(void*, SteamId);
typedef bool(__attribute__((thiscall)) * StateFn)(void*, SteamId, void*);
typedef SteamId*(__attribute__((thiscall)) * IdFn)(void*, SteamId*);
static const int kChannel = 7;   // the game uses none of this, but stay off the usual one

bool GoodId(SteamId id) { return id >> 32 == 0x01100001 && (DWORD)id; }

SteamId IdIn(const char* t) {
    for (; *t; t++) {
        SteamId v = 0;
        int n = 0;
        while (t[n] >= '0' && t[n] <= '9' && n < 18) v = v * 10 + (t[n++] - '0');
        if (n == 17 && GoodId(v)) return v;
        if (n) t += n - 1;
    }
    return 0;
}
SteamId MyId(void* user) {
    SteamId id = 0;
    if (user) METHOD(user, 2, IdFn)(user, &id);
    return GoodId(id) ? id : 0;
}
bool Send(const Link& l, const void* data, int size, bool wait) {
    if (!l.net || !GoodId(l.with) || size <= 0 || size > 1200) return false;
    return METHOD(l.net, 0, SendFn)(l.net, l.with, data, size, wait ? 0 : 1, kChannel);
}
int Receive(Link* l, void* to, int room) {
    BYTE all[1200];                       // the most one message can hold
    for (int i = 0; l->net && i < 200; i++) {
        DWORD size = 0, got = 0;
        SteamId from = 0;
        if (!METHOD(l->net, 1, AnyFn)(l->net, &size, kChannel)) return 0;
        if (!METHOD(l->net, 2, ReadFn)(l->net, all, sizeof all, &got, &from, kChannel)) return 0;
        if (from != l->with) { l->strangers++; continue; }
        if (!got || got > (DWORD)room || size > sizeof all) continue;
        memcpy(to, all, got);
        return got;
    }
    return 0;
}
LinkState StateOf(const Link& l) {
    BYTE s[32] = {};                      // the real one is 20 bytes
    LinkState r = {};
    if (l.net && METHOD(l.net, 6, StateFn)(l.net, l.with, s)) r = {s[0] != 0, s[1] != 0, s[3] != 0, s[2]};
    return r;
}
void LetIn(const Link& l) {
    if (l.net && GoodId(l.with)) METHOD(l.net, 3, CloseFn)(l.net, l.with);
}
void Close(const Link& l) {
    if (l.net) METHOD(l.net, 4, CloseFn)(l.net, l.with);
}
const char* ErrorName(int e) {
    static const char* const k[5] = {"no error", "your friend is not running the game", "this account does not own the game",
                                     "your friend is not connected to Steam", "no answer from your friend"};
    return e >= 0 && e < 5 ? k[e] : "unknown error";
}
