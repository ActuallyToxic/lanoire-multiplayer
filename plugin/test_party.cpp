#include "test_two.h"
#include "party.cpp"
#include "invite.cpp"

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
static void* pals_table[44];
static void** pals = pals_table;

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
    p[c].Frame(Clock(c), keys, front[c], away[c]);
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
    stranger = no_rich = false;
    t_accepts = 0;
    for (int c = 0; c < 2; c++) { Fresh(c); t_knocks[c] = t_sends[c] = rich_calls[c] = 0; extra[c] = 0; }
}
static bool Paired() { return p[0].both.role == HOST && p[1].both.role == GUEST && held[0] == P(0, 1) && held[1] == P(1, 1); }
static bool Apart() { return !p[0].both.role && !p[1].both.role && !held[0] && !held[1]; }
static void Meet() { New(10); One(0, KEY_OPEN); Go(1); Click(1); Go(8); }
static int Count(int c, const char* text) {
    int n = 0;
    for (size_t at = 0; (at = lines[c].find(text, at)) != std::string::npos; at++) n++;
    return n;
}

int main() {
    srand(7);
    t_now = 0xFFFF0000;
    t_strict = true;
    step = PartyStep;
    for (void*& f : pals_table) f = (void*)&Wrong;
    pals_table[10] = (void*)&Has;
    pals_table[34] = (void*)&Rich;

    New(10);
    SteamEvent *e = events[0][0], *k = events[0][1];
    Check("the events look like Steam's own", (DWORD)&e->flags - (DWORD)e == 4 && (DWORD)&e->number - (DWORD)e == 8 && e->number == 337 && k->number == 1202);
    typedef int(__attribute__((thiscall)) * SizeFn)(SteamEvent*);
    Check("and give the right sizes", ((SizeFn)e->table[2])(e) == 264 && ((SizeFn)k->table[2])(k) == 8);
    BYTE d[264] = {};
    SteamId id = B;
    memcpy(d, &id, 8);
    ((void(__attribute__((thiscall))*)(SteamEvent*, const void*, bool, unsigned long long))e->table[0])(e, d, false, 0);
    Check("the longer way of calling works too", inv[0].joins == B);

    New(10); Go(2);
    Check("nothing is shown or sent before F8", rich[0].empty() && !rich_calls[0] && !t_sends[0] && !Click(1));
    One(0, KEY_OPEN); Go(5);
    Check("F8 shows Join Game, with the version", rich[0] == "+secondbadge 1" && rich_calls[0] == 1);
    Check("and still sends nothing to anyone", !t_sends[0] && !t_sends[1] && !t_accepts);
    One(0, KEY_OPEN); Go(1);
    Check("F8 again takes it away", rich[0].empty() && rich_calls[0] == 2 && !p[0].Busy());

    New(10); One(0, KEY_OPEN); Go(1); Click(1); One(1); One(1);
    Check("the friend asks first, the host has sent nothing yet", p[1].both.role == GUEST && t_sends[1] && !t_sends[0] && !t_accepts);
    Go(8);
    Check("they walk together, with no key and no ID from the friend", Paired() && t_accepts >= 1 && dressed[1] == 1 && !dressed[0]);
    Check("Join Game is gone while they play", rich[0].empty());
    Walk(0, 0, 1.7f); Go(10); Walk(0, 0, 0); Go(3);
    Check("and each partner stands where the friend is", Off(0) < 1.5f && Off(1) < 1.5f);
    for (int i = 1; i <= 3; i++) {
        One(1, KEY_OPEN); Go(5);
        bool over = Apart() && p[0].open && !rich[0].empty() && undressed[1] == i;
        Go(10); over &= Apart();
        Click(1); Go(8);
        printf("     time %d: ended %d, together again %d\n", i, over, Paired());
        Check("  the friend leaves with F8, the host stays open, and they can join again", over && Paired());
    }
    One(0, KEY_OPEN); Go(5);
    Check("the host's F8 ends it for both and closes", Apart() && rich[0].empty() && !p[0].Busy() && !p[1].Busy() && Says(1, "Your friend ended it"));
    Go(20);
    Check("and nothing starts again by itself", Apart());
    Check("no Steam ID in the log", !Says(0, "7656") && !Says(1, "7656"));

    Meet(); One(0, KEY_END); Go(5);
    Check("the host's F3 ends it for both, and stays open", Apart() && p[0].open && !rich[0].empty());
    Click(1); Go(8); One(1, KEY_END); Go(1); Joins(1, A, "+secondbadge 1"); Go(20);
    Check("leaving and joining again within a second works", Paired());

    New(10); stranger = true; One(0, KEY_OPEN); Go(1); extra[0] = C; Go(1); extra[0] = C; Go(5);
    Check("not a friend: ignored, never let in, said once", !p[0].both.role && !t_accepts && !t_sends[0] && Count(0, "not on your friends list") == 1);
    New(10); extra[0] = B; Go(5);
    Check("a friend who knocks while it is closed: ignored", !p[0].both.role && !t_accepts && !t_sends[0]);
    Meet(); int let = t_accepts; extra[0] = C; Go(1); extra[0] = C; Go(3);
    Check("a second friend while two play: waits, the two go on", Paired() && t_accepts == let && Count(0, "Only two can play") == 1);

    New(10); Joins(1, A, "+secondbadge 2"); Go(3);
    Check("another version: told, nothing starts", !p[1].Busy() && !t_sends[1] && Says(1, "another version"));
    Joins(1, A, "+connect 1.2.3.4"); Go(1); Joins(1, A, ""); Go(1);
    Check("an invite that is not ours: told, nothing starts", !p[1].Busy() && !t_sends[1] && Count(1, "not from this plugin") == 2);
    std::string big(400, '9');
    Joins(1, A, ("+secondbadge " + big).c_str()); Go(1); Joins(1, 5, "+secondbadge 1"); Go(1);
    Check("rubbish in an invite: nothing starts", !p[1].Busy() && !t_sends[1]);

    New(10); One(0, KEY_OPEN); Go(1); std::string old = rich[0]; One(0, KEY_OPEN); Go(1); Joins(1, A, old.c_str()); Go(50);
    Check("the host closed it just before: the friend waits", p[1].both.role == GUEST && !p[0].both.role && !t_accepts);
    Go(15);
    Check("and gives up after a minute, with a reason", !p[1].Busy() && Count(1, "did not let you in") == 1);

    Meet(); frozen[1] = true; Go(20);
    Check("the friend's game hangs: Join Game stays away at first", rich[0].empty() && p[0].both.role == HOST);
    Go(15);
    Check("and comes back after half a minute", !rich[0].empty());
    Fresh(1); frozen[1] = false; Click(1); Go(10);
    Check("the friend starts the game again and joins", Paired() && rich[0].empty());

    Meet(); Joins(0, C, "+secondbadge 1"); Go(3);
    Check("joining another friend ends this one first", p[0].both.role == GUEST && p[0].both.hello.link.with == C && !p[0].open && rich[0].empty());
    New(10); One(1, KEY_OPEN); One(0, KEY_OPEN); Go(1); Click(1); Go(8);
    Check("both were open: the one who joins is the partner", Paired() && rich[1].empty() && !p[1].open);
    New(10); One(0, KEY_OPEN);
    Check("the game keeps running while it waits for a friend", p[0].Busy());

    New(10);
    for (int c = 0; c < 2; c++) { who = c; Link l = {&net[c], c ? A : B, 0}; p[c].Direct(c ? GUEST : HOST, l, Clock(c)); }
    Go(8);
    Check("the old way with F3 and F4 still works", Paired());
    One(0, KEY_OPEN); Go(1);
    Check("F8 during it changes nothing and says why", Paired() && rich[0].empty() && Says(0, "already connected with F3 or F4"));
    One(0, KEY_END); Go(5);
    Check("it ends as before, only for the one who ended it", !p[0].both.role && p[1].both.role == GUEST);
    New(10); p[0].steam = 0; One(0, KEY_OPEN); Go(1);
    Check("a Steam file we do not know: F8 says so", !p[0].Busy() && Says(0, "does not work with this Steam file"));
    New(10); no_rich = true; One(0, KEY_OPEN); Go(5);
    Check("Steam does not take the button: said once", Count(0, "did not take") == 1);
    printf("%d failed\n", bad);
    return bad;
}
