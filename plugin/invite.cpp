#include "invite.h"
#include "name.h"
#include <stdio.h>
#include <string.h>

#define METHOD(object, n, type) ((type)(*(void***)(object))[n])
typedef bool(__attribute__((thiscall)) * HasFn)(void*, SteamId, int);
typedef bool(__attribute__((thiscall)) * RichFn)(void*, const char*, const char*);

static const int kJoinEvent = 337, kKnockEvent = 1202, kFriend = 4;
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
bool IsFriend(const Invites& i, SteamId who) { return GoodId(who) && METHOD(i.friends, 10, HasFn)(i.friends, who, kFriend); }
bool ShowJoin(const Invites& i, bool show) {
    char text[64] = "";
    if (show) snprintf(text, sizeof text, "%s%d", kText, kJoinVersion);
    return METHOD(i.friends, 34, RichFn)(i.friends, "connect", text);
}
int JoinVersion(const char* t) {
    if (strncmp(t, kText, sizeof kText - 1)) return 0;
    int v = 0;
    for (t += sizeof kText - 1; *t >= '0' && *t <= '9' && v < 100000; t++) v = v * 10 + (*t - '0');
    return v;
}
