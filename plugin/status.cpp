#include "status.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static const DWORD kNewsTime = 8000, kHail = 5000;
static const NameColour kColours[kNameColours] = {{{1, 0.42f, 0.42f}}, {{1, 0.66f, 0.30f}}, {{1, 0.88f, 0.40f}}, {{0.75f, 0.92f, 0.30f}}, {{0.41f, 0.86f, 0.49f}}, {{0.25f, 0.88f, 0.72f}},
                                                 {{0.40f, 0.85f, 0.95f}}, {{0.50f, 0.76f, 1}}, {{0.62f, 0.69f, 1}}, {{0.76f, 0.62f, 1}}, {{1, 0.58f, 0.76f}}, {{0.97f, 0.97f, 0.97f}}};

static int Pick(DWORD x) {
    x ^= x >> 16; x *= 0x7FEB352D;
    x ^= x >> 15; x *= 0x846CA68B;
    x ^= x >> 16;
    return (int)(x % kNameColours);
}
NameColour ColourOf(DWORD theirs, DWORD mine, bool they_are_guest) {
    int a = Pick(theirs);
    if (they_are_guest && a == Pick(mine)) a = (a + 5) % kNameColours;
    return kColours[a];
}
DWORD QuietFor(const Party& p, DWORD now) {
    const Together& b = p.both;
    if (!b.role || !b.hello.heard) return 0;
    DWORD q = now - b.hello.newest, m = b.follow.mirror.Quiet(now);
    return m < q ? m : q;
}
int NewsText(const Party& p, DWORD now, DWORD most, wchar_t* out, int room) {
    out[0] = 0;
    if (!p.news || now - p.news_at > most) return 0;
    wchar_t who[kNameSize] = L"Your friend";
    if (p.steam && p.news_who) NameOfPal(*p.steam, p.news_who, who);
    const wchar_t* what = p.news == NEWS_LEFT ? L"%ls left" : p.news == NEWS_LOST ? L"Lost %ls" : p.news == NEWS_SHUT ? L"%ls did not let you in" : L"%ls has another version";
    _snwprintf(out, room - 1, what, who);
    out[room - 1] = 0;
    return p.news;
}
const wchar_t* Status::Name(const Party& p, DWORD now) {
    SteamId is = p.Friend();
    if (is && (is != who || now - asked >= 5000)) {
        who = is;
        asked = now;
        wcscpy(name, L"Friend");
        if (p.steam) NameOfPal(*p.steam, is, name);
    }
    return is ? name : L"";
}
#define SAY(to, ...) _snwprintf(to, sizeof to / sizeof *to - 1, __VA_ARGS__)

static void Time(DWORD ms, wchar_t* out) {
    DWORD s = ms / 1000;
    if (s < 60) _snwprintf(out, 23, L"%lu s", s);
    else if (s < 3600) _snwprintf(out, 23, L"%lu min", s / 60);
    else _snwprintf(out, 23, L"%lu h %lu min", s / 3600, s / 60 % 60);
}
void Status::Look(Party& p, DWORD player, bool paused, DWORD now, Lines* out) {
    static const wchar_t* const kDoing[] = {L"On foot", L"In a car", L"Busy", L"Down", L"Dead"};
    Lines& l = *out;
    memset(&l, 0, sizeof l);
    const Together& b = p.both;
    const Hello& h = b.hello;
    const Mirror& m = b.follow.mirror;
    Stage stage = p.Now();
    wchar_t time[24] = L"";
    int more = 0;
    if (stage == PLAYING) {
        colour = ColourOf(h.their_run, h.run, b.role == HOST);
        memcpy(l.colour, colour.c, 12);
        wcscpy(l.name, Name(p, now));
        DWORD quiet = QuietFor(p, now);
        Time(now - h.since, time);
        if (quiet >= 5000) {
            l.light = GONE;
            SAY(l.text, L"no answer %lu s", quiet / 1000);
        } else {
            l.light = quiet >= 2500 || h.ping > 250 ? WEAK : GOOD;
            if (now - h.since < kHail) SAY(l.text, L"connected");
            else if (!h.their_front) SAY(l.text, L"away");
            else if (h.ping) SAY(l.text, L"%lu ms", h.ping);
            else SAY(l.text, L"connected");
        }
        if (!paused) return;
        SAY(l.more[more++], L"Connected for %ls", time);
        if (h.ping) SAY(l.more[more++], L"%lu ms, %.1f%% lost", h.ping, h.Lost());
        if (m.any && quiet < 5000) {
            const wchar_t* does = kDoing[m.state <= DEAD ? m.state : 2];
            const float* me = player ? Pos(player) : 0;
            float x = me ? me[0] - m.last[0] : 0, z = me ? me[2] - m.last[2] : 0, d = sqrtf(x * x + z * z);
            if (me && d < 20000) SAY(l.more[more++], L"%ls, %.0f m away", does, d);
            else SAY(l.more[more++], L"%ls", does);
        }
        return;
    }
    if (stage == JOINING) {
        l.light = WAIT;
        SAY(l.text, L"Connecting to %ls", Name(p, now));
        return;
    }
    l.light = NewsText(p, now, paused ? 120000 : kNewsTime, l.text, sizeof l.text / 2) ? GONE : stage == WAITING ? WAIT : DARK;
    bool news = l.text[0];
    if (!news && stage == WAITING) SAY(l.text, L"Open, waiting for a friend");
    if (!paused) return;
    if (l.light == DARK) { l.light = WAIT; SAY(l.text, L"Not connected"); }
    if (news && stage == WAITING) SAY(l.more[more++], L"Open, waiting for a friend");
    if (!p.steam) { SAY(l.more[more++], L"Steam is not ready"); return; }
    if (!counted || now - counted >= 5000) {
        counted = now ? now : 1;
        Pal pals[24];
        friends = FindPals(*p.steam, pals, 24);
        open = 0;
        for (int i = 0; i < friends; i++) open += pals[i].version != 0;
    }
    if (!friends) SAY(l.more[more++], L"No friend in L.A. Noire");
    else SAY(l.more[more++], L"%d %ls in L.A. Noire, %d open", friends, friends == 1 ? L"friend" : L"friends", open);
}
