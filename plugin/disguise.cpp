#include "disguise.h"
#include "place.h"
#include "support.h"

static void Say(const Looks& g, const char* who, DWORD person) {
    Look l = {};
    const char* no = ReadLook(g, person, &l);
    char h[40], o[40], t[40];
    NameOf(l.head, h, sizeof h);
    NameOf(l.outfit, o, sizeof o);
    NameOf(l.hat, t, sizeof t);
    if (no) Log("  %s: %s", who, no);
    else Log("  %s: head %s, clothes %s, hat %s %s", who, h, o, t, l.hat_on ? "on" : "off");
}
const char* Disguise::Put(const Looks& g, DWORD player, DWORD partner, DWORD now) {
    const char* no = SwapLooks(g, player, partner, &swap);
    if (no) return no;
    Log("Looks swapped");
    Say(g, "you", player);
    Say(g, "partner", partner);
    said = now;
    wait = 1000;
    was = true;
    return 0;
}
void Disguise::Off(const Looks& g, const char* why, bool there, DWORD player, DWORD partner) {
    bool all = UndoLooks(g, &swap);
    Log("Looks swapped back, %s%s", why, all ? "" : ". Someone was gone");
    if (there) { Say(g, "you", player); Say(g, "partner", partner); }
}
void Disguise::Watch(const Looks& g, bool there, DWORD player, DWORD partner, DWORD now) {
    if (!there) return;
    if (Read(player + 0xC8) != swap.actor[0] || Read(partner + 0xC8) != swap.actor[1]) {
        Off(g, "you or the partner became someone else", there, player, partner);
        return;
    }
    if (now - said < wait) return;
    said = now;
    wait = wait < 60000 ? wait * 4 : 60000;
    bool is = StillSwapped(g, swap);
    if (is != was) { Log("The look %s by itself", is ? "came back" : "was changed"); Say(g, "you", player); Say(g, "partner", partner); }
    else Log("Looks: still %s", is ? "swapped" : "not right");
    was = is;
}
