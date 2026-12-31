#include "test_party.h"
#include "status.h"
#include <set>

static Status st[2];
static Lines l;
static const Lines& See(int c, bool paused = false) { who = c; st[c].Look(p[c], P(c, 0), paused, Ticks(c), &l); return l; }
static bool Is(int light, const wchar_t* name, const wchar_t* text) {
    bool good = l.light == light && !wcscmp(l.name, name) && !wcscmp(l.text, text);
    if (!good) printf("     light %d | %ls | %ls | %ls | %ls | %ls\n", l.light, l.name, l.text, l.more[0], l.more[1], l.more[2]);
    return good;
}
static bool Same(const Lines& a, const NameColour& c) { return !memcmp(a.colour, c.c, 12); }

int main() {
    srand(11);
    t_now = 0xFFFF0000;
    t_strict = true;
    step = PartyStep;
    FriendsTable();

    New(10); Go(2); See(0);
    Check("alone and nothing open: no box at all", Is(DARK, L"", L""));
    See(0, true);
    Check("in the pause menu it says so, and how many friends are there", Is(WAIT, L"", L"Not connected") && !wcscmp(l.more[0], L"1 friend in L.A. Noire, 0 open") && !l.more[1][0]);
    playing[1] = false; Go(6); See(0, true);
    Check("no friend in the game", !wcscmp(l.more[0], L"No friend in L.A. Noire"));
    playing[1] = playing[2] = true; rich[1] = "+secondbadge 3"; Go(6); See(0, true);
    Check("two friends, one is open", !wcscmp(l.more[0], L"2 friends in L.A. Noire, 1 open"));

    New(10); st[0] = st[1] = {}; One(0, KEY_OPEN); Go(1); See(0);
    Check("open: the box says it waits", Is(WAIT, L"", L"Open, waiting for a friend"));
    Click(1); One(1); One(1); See(1);
    Check("the one who joins sees with whom", Is(WAIT, L"", L"Connecting to Ann"));
    Go(3); See(0);
    Check("the first seconds: connected, with a green light", p[0].both.role == HOST && p[1].both.role == GUEST && Is(GOOD, L"Bob", L"connected"));
    Go(8); See(0);
    Check("then the time a message takes there and back", l.light == GOOD && !wcscmp(l.name, L"Bob") && wcsstr(l.text, L" ms") && _wtoi(l.text) > 20 && _wtoi(l.text) < 150 && !l.more[0][0]);
    printf("     %ls %ls\n", l.name, l.text);
    At(0, 0)[0] = 0; At(0, 0)[2] = 0; At(1, 0)[0] = 30; At(1, 0)[2] = 40; Go(3); See(0, true);
    printf("     %ls | %ls | %ls\n", l.more[0], l.more[1], l.more[2]);
    Check("in the pause menu: how long, how good, where", !wcsncmp(l.more[0], L"Connected for 1", 15) && wcsstr(l.more[1], L"% lost") && !wcscmp(l.more[2], L"On foot, 50 m away"));
    See(1, true); Check("the other side too", !wcscmp(l.name, L"Ann") && !wcscmp(l.more[2], L"On foot, 50 m away"));
    front[1] = false; Go(3); See(0);
    Check("the friend left the game's window: away, still green", Is(GOOD, L"Bob", L"away"));
    front[1] = true; Go(3); See(0);
    Check("and back", l.light == GOOD && wcsstr(l.text, L" ms"));
    t_delay = 400; Go(20); See(0);
    Check("a slow connection is yellow", l.light == WEAK && _wtoi(l.text) > 500);
    t_delay = 21; Go(30); See(0);
    Check("and green when it is good again", l.light == GOOD && _wtoi(l.text) < 150);
    frozen[1] = true; Go(3.2f); See(0);
    Check("nothing for 3 seconds: yellow", l.light == WEAK);
    Go(9); See(0, true);
    Check("nothing for longer: red, with the seconds", l.light == GONE && !wcsncmp(l.text, L"no answer 1", 11) && !l.more[2][0]);
    frozen[1] = false; Go(4); See(0);
    Check("they are back: green", l.light == GOOD);
    Go(80); See(0, true);
    Check("minutes after a minute", !wcscmp(l.more[0], L"Connected for 2 min"));

    One(1, KEY_OPEN); Go(5); See(0);
    Check("the friend leaves: the box says who", Apart() && Is(GONE, L"", L"Bob left"));
    See(0, true); Check("and in the pause menu also that it is still open", !wcscmp(l.more[0], L"Open, waiting for a friend"));
    See(1); Check("nothing for the one who left", Is(DARK, L"", L""));
    Go(8); See(0);
    Check("after a few seconds it just waits again", Is(WAIT, L"", L"Open, waiting for a friend"));
    Click(1); Go(8); See(0);
    Check("they come back: the old news is gone", Paired() && !p[0].news && l.light == GOOD);
    frozen[1] = true; Go(10); One(0, KEY_OPEN); Go(1); See(0);
    Check("ended while there was no answer: lost", Is(GONE, L"", L"Lost Bob"));

    New(10); st[0] = st[1] = {}; Joins(1, A, "+secondbadge 1"); Go(1); See(1);
    Check("another version: said on the screen, not only in the log", Is(GONE, L"", L"Ann has another version"));
    Go(9); See(1); Check("and gone again", Is(DARK, L"", L""));
    New(10); Joins(1, A, "+secondbadge 3"); Go(66); See(1);
    Check("not let in after a minute: said", Is(GONE, L"", L"Ann did not let you in"));
    New(10); p[0].steam = 0; See(0, true);
    Check("no Steam yet: said in the pause menu only", !wcscmp(l.more[0], L"Steam is not ready"));
    New(10); st[0] = {}; std::string big(300, 'w'); names[1] = big.c_str(); One(0, KEY_OPEN); Go(1); Click(1); Go(3); See(0); 
    Check("a very long name fits", wcslen(l.name) == 32 && l.light == GOOD);

    std::set<int> seen;
    bool differ = true, bright = true, both = true;
    for (int i = 0; i < 4000; i++) {
        DWORD a = (rand() << 16 ^ rand() << 3) | 1, b = i % 3 ? (rand() << 16 ^ rand()) | 1 : a + 2 * (rand() % 50);
        NameColour guest = ColourOf(b, a, true), host = ColourOf(a, b, false), again_ = ColourOf(b, a, true);
        differ &= memcmp(&guest, &host, sizeof guest) != 0;
        both &= !memcmp(&guest, &again_, sizeof guest);
        bright &= guest.c[0] * 0.3f + guest.c[1] * 0.59f + guest.c[2] * 0.11f > 0.5f;
        seen.insert((int)(guest.c[0] * 100) * 10000 + (int)(guest.c[1] * 100) * 100 + (int)(guest.c[2] * 100));
    }
    Check("every colour comes up, all are easy to read, the two players never have the same", (int)seen.size() == kNameColours && differ && both && bright);
    seen.clear();
    bool fits = true;
    for (int i = 0; i < 12; i++) {
        New(10); st[0] = st[1] = {}; t_now += 1000 * (1 + rand() % 900); One(0, KEY_OPEN); Go(1); Click(1); Go(3);
        Lines a = See(0), b = See(1);
        fits &= Same(a, ColourOf(p[1].both.hello.run, p[0].both.hello.run, true)) && Same(b, ColourOf(p[0].both.hello.run, p[1].both.hello.run, false)) && memcmp(a.colour, b.colour, 12);
        Go(20); fits &= !memcmp(See(0).colour, a.colour, 12);
        seen.insert((int)(a.colour[0] * 100) * 10000 + (int)(a.colour[1] * 100) * 100 + (int)(a.colour[2] * 100));
    }
    printf("     12 times connected: %d different colours\n", (int)seen.size());
    Check("a new colour each time you connect, the same on both PCs, and it stays while you play", fits && seen.size() >= 4);
    Check("no name and no Steam ID in the log", !Says(0, "Bob") && !Says(1, "Ann") && !Says(0, "7656") && !Says(1, "7656"));
    printf("%d failed\n", bad);
    return bad;
}
