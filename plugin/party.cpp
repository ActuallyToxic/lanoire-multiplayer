#include "party.h"
#include "support.h"
#include <string.h>

void Party::Begin(const Game& g, const Legs& le, const Looks& lo) {
    memset(this, 0, sizeof *this);
    game = g;
    legs = le;
    looks = lo;
}
bool Party::Silent(DWORD now) const { return now - (both.hello.heard ? both.hello.newest : both.hello.began) > 30000; }

void Party::Direct(Role r, const Link& l, DWORD now) {
    open = by_steam = ending = false;
    next = 0;
    with = l.with;
    both.Start(r, l, game, legs, looks, now);
}

void Party::Tell(int what, SteamId who, DWORD now) {
    news = what;
    news_who = who;
    news_at = now;
}

int Party::Toggle() {
    if (both.role && !by_steam) { Log("You are already connected with F3 or F4. End that first"); return 0; }
    if (open || both.role || next) {
        open = false;
        next = 0;
        Log("Closed. Nobody can join through Steam now");
        return both.role ? KEY_END : 0;
    }
    if (!steam) { Log("Joining through Steam does not work with this Steam file. F3 and F4 still do"); return 0; }
    open = true;
    told_full = told_stranger = false;
    Log("Open for your Steam friends. They pick Join under Multiplayer in the pause menu, or right-click your name in Steam and pick Join Game. F8 closes it");
    return 0;
}

bool Party::Ask(int act, SteamId who) {
    if (act == ACT_LOOKS) { asked |= both.role ? KEY_LOOKS : 0; return both.role; }
    if (act == ACT_END) {
        if (!Busy()) return false;
        asked |= both.role && !by_steam ? KEY_END : Toggle();
        return true;
    }
    if (!steam) return false;
    if (act == ACT_JOIN) {
        if (both.role || next || !ReadJoin(*steam, who, steam->text, sizeof steam->text)) return false;
        steam->joins = who;
        return true;
    }
    if (both.role || next) return false;
    if (!open) Toggle();
    if (act != ACT_INVITE) return open;
    bool sent = SendInvite(*steam, who);
    Log(sent ? "Invited a friend through Steam" : "Steam did not send the invite");
    return sent;
}

void Party::TakeJoin(DWORD now) {
    SteamId who = steam->joins;
    if (!who) return;
    steam->joins = 0;
    int v = JoinVersion(steam->text);
    const char* no = !v ? "that invite is not from this plugin" : v != kJoinVersion ? "your friend has another version. Both need the same one"
                   : !IsFriend(*steam, who) ? "they are not on your Steam friends list" : 0;
    if (no) {
        Log("Not joined, %s", no);
        if (v && v != kJoinVersion && IsFriend(*steam, who)) Tell(NEWS_VERSION, who, now);
        return;
    }
    if (both.role == GUEST && by_steam && with == who && !ending && !Silent(now)) return;
    Log("Joining your friend through Steam");
    open = false;
    news = NEWS_NONE;
    next = who;
    next_role = GUEST;
}

void Party::TakeKnocks(DWORD now) {
    int count = steam->knock_count;
    steam->knock_count = 0;
    for (int i = 0; i < count; i++) {
        SteamId who = steam->knocks[i];
        if (both.role && with == who && !ending) { LetIn({steam->net, who, 0}); continue; }
        if (!open || next == who || (last == who && now - ended < 5000)) continue;
        if (!IsFriend(*steam, who)) {
            if (!told_stranger) Log("Someone who is not on your friends list wants to join. Ignored");
            told_stranger = true;
        } else if (next || (both.role && !Silent(now))) {
            if (!told_full) Log("Another friend wants to join. Only two can play, so they have to wait");
            told_full = true;
        } else {
            Log("Your friend joins through Steam");
            next = who;
            next_role = HOST;
        }
    }
}

bool Party::Over(DWORD now) {
    const Hello& h = both.hello;
    if (h.heard && h.their_front == 2) {
        if (!gone) gone = now | 1;
        if (now - gone < 2000 || now - gone >= 0x80000000) return false;
        Tell(NEWS_LEFT, with, now);
        return true;
    }
    gone = 0;
    if (both.role == GUEST && !h.heard && now - h.began > 60000) { Log("Your friend did not let you in. Are they still in the game, and is it open?"); Tell(NEWS_SHUT, with, now); return true; }
    return false;
}

void Party::Frame(DWORD now, int keys, bool front, DWORD away) {
    time = now;
    int pass = (keys & (KEY_END | KEY_LOOKS | KEY_HANDS | KEY_CAR)) | asked;
    asked = 0;
    if (keys & KEY_OPEN) pass |= Toggle();
    if (steam) {
        TakeJoin(now);
        TakeKnocks(now);
    }
    if (both.role && !ending && (next || (by_steam && Over(now)))) pass |= KEY_END;
    if (both.role && (pass & KEY_END)) ending = true;

    bool ran = both.role;
    if (ran && both.hello.heard && now - both.hello.since < 1000) news = NEWS_NONE;
    DWORD was_quiet = ran && both.hello.heard ? now - both.hello.newest : 0;
    both.Frame(now, pass, front, away);
    if (ran && !both.role) {
        if (!news && was_quiet > 5000) Tell(NEWS_LOST, with, now);
        last = with;
        ended = now;
        with = 0;
        by_steam = ending = false;
    }
    if (next && !both.role) {
        Link l = {steam->net, next, 0};
        with = next;
        next = 0;
        gone = 0;
        by_steam = true;
        told_full = false;
        if (next_role == HOST) LetIn(l);
        both.Start(next_role, l, game, legs, looks, now);
    }
    bool show = steam && open && !next && (!both.role || Silent(now));
    if (show != shown && steam) {
        shown = show;
        if (!ShowJoin(*steam, show)) Log("Steam did not take the Join Game button");
    }
}
