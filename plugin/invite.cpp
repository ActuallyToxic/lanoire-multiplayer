#include "invite.h"
#include "name.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#define METHOD(object, n, type) ((type)(*(void***)(object))[n])
typedef bool(__attribute__((thiscall)) * HasFn)(void*, SteamId, int);
typedef bool(__attribute__((thiscall)) * RichFn)(void*, const char*, const char*);
typedef int(__attribute__((thiscall)) * CountFn)(void*, int);
typedef SteamId*(__attribute__((thiscall)) * NumberFn)(void*, SteamId*, int, int);
typedef const char*(__attribute__((thiscall)) * NameFn)(void*, SteamId);
typedef bool(__attribute__((thiscall)) * PlaysFn)(void*, SteamId, void*);
typedef const char*(__attribute__((thiscall)) * TheirsFn)(void*, SteamId, const char*);
typedef bool(__attribute__((thiscall)) * AskFn)(void*, SteamId, const char*);

static const int kJoinEvent = 337, kKnockEvent = 1202, kFriend = 4;
static const DWORD kThisGame = 110800;
static const char kText[] = "+" MOD " ";

static void Take(SteamEvent* e, const void* data) {
    Invites& i = *e->to;
    SteamId who;
    memcpy(&who, data, sizeof who);
    if (e == &i.join) {
        i.joins = who;
        memcpy(i.text, (const char*)data + 8, sizeof i.text - 1);
        i.text[sizeof i.text - 1] = 0;
        return;
    }
    for (int n = 0; n < i.knock_count; n++)
        if (i.knocks[n] == who) return;
    if (i.knock_count < 8) i.knocks[i.knock_count++] = who;
}
static void __attribute__((thiscall, force_align_arg_pointer)) RunResult(SteamEvent* e, const void* data, bool, unsigned long long) { Take(e, data); }
static void __attribute__((thiscall, force_align_arg_pointer)) Run(SteamEvent* e, const void* data) { Take(e, data); }
static int __attribute__((thiscall)) SizeOf(SteamEvent* e) { return e == &e->to->join ? 264 : 8; }
static void* g_table[3] = {(void*)&RunResult, (void*)&Run, (void*)&SizeOf};

void Listen(Invites* i, void* friends, void* net, RegisterFn reg) {
    memset(i, 0, sizeof *i);
    i->friends = friends;
    i->net = net;
    i->join = {g_table, 0, kJoinEvent, i};
    i->knock = {g_table, 0, kKnockEvent, i};
    reg(&i->join, kJoinEvent);
    reg(&i->knock, kKnockEvent);
}
static void OurText(char* out, int size) { snprintf(out, size, "%s%d", kText, kJoinVersion); }
bool IsFriend(const Invites& i, SteamId who) { return GoodId(who) && METHOD(i.friends, 10, HasFn)(i.friends, who, kFriend); }
bool ShowJoin(const Invites& i, bool show) {
    char text[64] = "";
    if (show) OurText(text, sizeof text);
    return METHOD(i.friends, 34, RichFn)(i.friends, "connect", text);
}
int JoinVersion(const char* t) {
    if (strncmp(t, kText, sizeof kText - 1)) return 0;
    int v = 0;
    for (t += sizeof kText - 1; *t >= '0' && *t <= '9' && v < 100000; t++) v = v * 10 + (*t - '0');
    return v;
}
bool SendInvite(const Invites& i, SteamId who) {
    char text[64];
    OurText(text, sizeof text);
    return IsFriend(i, who) && METHOD(i.friends, 39, AskFn)(i.friends, who, text);
}
bool ReadJoin(const Invites& i, SteamId who, char* out, int size) {
    const char* t = METHOD(i.friends, 36, TheirsFn)(i.friends, who, "connect");
    snprintf(out, size, "%s", t ? t : "");
    return JoinVersion(out) != 0;
}
void NameOfPal(const Invites& i, SteamId who, wchar_t* out) {
    wchar_t all[128] = L"";
    const char* t = METHOD(i.friends, 7, NameFn)(i.friends, who);
    if (!t || !MultiByteToWideChar(CP_UTF8, 0, t, -1, all, 128)) all[127] = 0;
    int n = 0;
    bool any = false;
    for (const wchar_t* c = all; *c && n < kNameSize - 1; c++) {
        bool letter = (*c >= '0' && *c <= '9') || (*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') || (*c >= 0xC0 && *c <= 0xFF && *c != 0xD7 && *c != 0xF7);
        if (letter || wcschr(L" ._-'", *c)) out[n++] = *c;
        any |= letter;
    }
    out[n] = 0;
    if (!any) wcscpy(out, L"A friend");
}
int FindPals(const Invites& i, Pal* out, int room) {
    int n = 0, all = METHOD(i.friends, 3, CountFn)(i.friends, kFriend);
    for (int k = 0; k < all && n < room; k++) {
        SteamId who = 0;
        DWORD game[8] = {};
        METHOD(i.friends, 4, NumberFn)(i.friends, &who, k, kFriend);
        if (!GoodId(who) || !METHOD(i.friends, 8, PlaysFn)(i.friends, who, game) || (game[0] & 0xFFFFFF) != kThisGame) continue;
        char text[64];
        Pal& p = out[n++];
        p.who = who;
        p.version = ReadJoin(i, who, text, sizeof text) ? JoinVersion(text) : 0;
        NameOfPal(i, who, p.name);
    }
    return n;
}
