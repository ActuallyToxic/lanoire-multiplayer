#include "look.h"
#include "place.h"
#include <string.h>

static const DWORD kActor = 0xC8, kWornOutfit = 0x600, kWornHat = 0x602, kHatOn = 0x164;   // in a person
static const DWORD kHead = 0x148, kHatOver = 0x14C, kOutfitOver = 0x14E, kPerson = 0x1B4;  // in an Actor
static const DWORD kHeadPart = 0xD0, kHeadUsed = 0xD7, kGender = 0xD8;                      // in an ActorHead

DWORD Linked(const Looks& g, DWORD slot) {
    DWORD i = Read(slot) & 0xFFFF, m = Read(g.links), table = m ? Read(m + 8) : 0;
    return i != 0xFFFF && table ? Read(table + i * 8 + 4) : 0;
}
void NameOf(DWORD object, char* out, int size) {
    lstrcpynA(out, "?", size);
    static const DWORD kAt[2] = {0xC, 0x8};
    for (DWORD at : kAt) {
        DWORD p = object ? Read(object + at) : 0;
        char t[40] = "";
        SIZE_T n = 0;
        if (p < 0x10000 || !ReadProcessMemory(GetCurrentProcess(), (void*)p, t, sizeof t - 1, &n)) continue;
        int k = 0;
        while (t[k] >= 33 && t[k] < 127) k++;
        if (k < 3 || t[k]) continue;
        lstrcpynA(out, t, size);
        return;
    }
}
const char* ReadLook(const Looks& g, DWORD person, Look* out) {
    DWORD actor = Read(person + kActor);
    if (Read(person) != g.person || !actor || Read(actor) != g.actor || Read(actor + kPerson) != person) return "a person does not look right";
    out->head = Linked(g, actor + kHead);
    out->outfit = Linked(g, person + kWornOutfit);
    out->hat = Linked(g, person + kWornHat);
    out->hat_on = Read(person + kHatOn) & 1;
    if (!out->head || Read(out->head) != g.head || !Read(out->head + kHeadPart)) return "a head was not found";
    if (!out->outfit || Read(out->outfit) != g.outfit) return "an outfit was not found";
    if (out->hat && Read(out->hat) != g.hat) return "a hat does not look right";
    return 0;
}

static __attribute__((noinline)) void SetLink(const Looks& g, DWORD slot, DWORD object) {
    DWORD fn = g.set_link;   // edi = the link, edx = the object
    __asm__ volatile("call *%%eax" : "+a"(fn), "+d"(object), "+D"(slot) : : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2",
                     "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
static void Refresh(const Looks& g, DWORD actor, bool hat_on) {
    DWORD person = Read(actor + kPerson);
    if (person && Read(person) == g.person && Read(person + kActor) == actor) ((void(__stdcall*)(DWORD, DWORD))g.refresh)(person, hat_on);
}
static void MoveCount(DWORD from, DWORD to) {   // the partner slot counts itself in its head, so the count follows the head
    BYTE *a = (BYTE*)(from + kHeadUsed), *b = (BYTE*)(to + kHeadUsed);
    if (from != to && *a && *b < 255) { --*a; ++*b; }
}

const char* SwapLooks(const Looks& g, DWORD player, DWORD partner, Swap* s) {
    Swap n = {};
    const char* no = ReadLook(g, player, &n.was[0]);
    if (!no) no = ReadLook(g, partner, &n.was[1]);
    if (no) return no;
    if ((Read(n.was[0].head + kGender) & 0xFF) != (Read(n.was[1].head + kGender) & 0xFF)) return "their bodies are not the same kind";
    if (n.was[0].head == n.was[1].head) return "they already have the same head";
    n.actor[0] = Read(player + kActor);
    n.actor[1] = Read(partner + kActor);
    for (int i = 0; i < 2; i++) {
        n.outfit_slot[i] = Linked(g, n.actor[i] + kOutfitOver);
        n.hat_slot[i] = Linked(g, n.actor[i] + kHatOver);
    }
    *s = n;
    for (int i = 0; i < 2; i++) {
        const Look& to = n.was[1 - i];
        SetLink(g, n.actor[i] + kHead, to.head);
        SetLink(g, n.actor[i] + kOutfitOver, to.outfit);
        SetLink(g, n.actor[i] + kHatOver, to.hat);
    }
    MoveCount(n.was[1].head, n.was[0].head);
    for (int i = 0; i < 2; i++) Refresh(g, n.actor[i], n.was[1 - i].hat_on);
    return 0;
}
bool UndoLooks(const Looks& g, Swap* s) {
    Swap o = *s;
    *s = {};
    bool all = true;
    for (int i = 0; i < 2; i++) {
        if (!o.actor[i] || Read(o.actor[i]) != g.actor || Read(o.was[i].head) != g.head) { all = false; continue; }
        SetLink(g, o.actor[i] + kHead, o.was[i].head);
        SetLink(g, o.actor[i] + kOutfitOver, o.outfit_slot[i]);
        SetLink(g, o.actor[i] + kHatOver, o.hat_slot[i]);
    }
    if (all) MoveCount(o.was[0].head, o.was[1].head);
    for (int i = 0; i < 2; i++)
        if (o.actor[i] && Read(o.actor[i]) == g.actor) Refresh(g, o.actor[i], o.was[i].hat_on);
    return all;
}
bool PutAgain(const Looks& g, Swap* s) {
    bool own = true;                                   // both have their own heads back
    for (int i = 0; i < 2; i++) {
        const Look& to = s->was[1 - i];
        DWORD a = s->actor[i], person = a && Read(a) == g.actor ? Read(a + kPerson) : 0;
        if (!person || Read(person) != g.person || Read(person + kActor) != a) return false;
        if (Read(to.head) != g.head || Read(to.outfit) != g.outfit || (to.hat && Read(to.hat) != g.hat)) return false;
        own &= Linked(g, a + kHead) == s->was[i].head;
    }
    for (int i = 0; i < 2; i++) {
        const Look& to = s->was[1 - i];
        DWORD a = s->actor[i], outfit = Linked(g, a + kOutfitOver), hat = Linked(g, a + kHatOver);
        if (outfit != to.outfit) s->outfit_slot[i] = outfit;       // what the load put there is what goes back at the end
        if (hat != to.hat) s->hat_slot[i] = hat;
        SetLink(g, a + kHead, to.head);
        SetLink(g, a + kOutfitOver, to.outfit);
        SetLink(g, a + kHatOver, to.hat);
    }
    if (own) MoveCount(s->was[1].head, s->was[0].head);
    for (int i = 0; i < 2; i++) Refresh(g, s->actor[i], s->was[1 - i].hat_on);
    return StillSwapped(g, *s);
}
bool StillSwapped(const Looks& g, const Swap& s) {
    for (int i = 0; i < 2; i++) {
        DWORD person = s.actor[i] && Read(s.actor[i]) == g.actor ? Read(s.actor[i] + kPerson) : 0;
        if (!person || Linked(g, s.actor[i] + kHead) != s.was[1 - i].head || Linked(g, person + kWornOutfit) != s.was[1 - i].outfit) return false;
    }
    return true;
}
