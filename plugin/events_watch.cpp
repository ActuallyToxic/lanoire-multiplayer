#include "events.h"
#include "place.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char* const kSigns[32] = {
    "dead body", "knocked out and still", "has fired", "is aiming", "has a hostage", "is brawling", "is in player cover", "is arresting",
    "is a suspect", "last puncher", "interesting ped", "driving on the footpath", "driving on the wrong side", "driving dangerously", "damaged",
    "damaged recently", "siren on", "horn on", "nice car", "car collision", "chase", "clue", "explosion", "placeholder", "panicking", "murderer",
    "murdered", "in cover", "interesting man", "interesting woman", "designer fear", "small car collision"};
static const EventScreen kScreens[] = {
    {0x1526580, "UIBranchSelection"}, {0x15268A8, "UIBusyNotification"}, {0x152691C, "UICaseCompleteScreen"}, {0x1526758, "UICaseCompletionStats"},
    {0x1526820, "UICaseTitle"}, {0x1526880, "UICasesMenu3D"}, {0x1526958, "UICredits"}, {0x152775C, "UIDLCStore"}, {0x15267F0, "UIEstablishingShotLayer"},
    {0x1527770, "UIExtrasMenu3D"}, {0x1526824, "UIFailureScreen"}, {0x15268B8, "UIFullMap"}, {0x13F1184, "UIInspectionIcon"}, {0x152779C, "UIInstallScreen"},
    {0x1526964, "UILegalsScreen"}, {0x1527754, "UILegendLayer"}, {0x1526884, "UIMainMenu3D"}, {0x13F1190, "UIMiniMap"}, {0x1526920, "UINewspaperClose"},
    {0x1526978, "UINewspaperOpen"}, {0x1526594, "UINotebookUpdate"}, {0x1526924, "UIOptionsGameMenu"}, {0x1527774, "UIOptionsMenu"},
    {0x15277A8, "UIOutfitSelection"}, {0x15267D4, "UIPauseMenu"}, {0x152776C, "UISaveSelect"}, {0x1527768, "UISocialClub"}, {0x152777C, "UISocialClubIntro"},
    {0x1527788, "UISocialClubNews"}, {0x1527764, "UISocialClubSignIn"}, {0x1527780, "UISocialClubTOS"}, {0x1527784, "UISocialClubWelcome"},
    {0x152670C, "UIStreamingScreen"}, {0x1526618, "UISubtitleLayer"}, {0x1527760, "UITextBox"}, {0x152694C, "UITitleCardScreen"}, {0x1526834, "UITutorialLayer"},
    {0x1526850, "UIUnassignedCaseTitle"}, {0x15268D0, "UIYesNo"}, {0x1526A00, "VehicleShowRoom"}, {0x1526B24, "VehicleShowRoomInfo"}};

struct Thing {
    DWORD body, state, signs, car;
    float at[3], health, speed;
    char name[48], doing[40];
    bool here, flipped;
};
static const int kMany = 192;
static Thing g_people[kMany], g_cars[kMany];
static DWORD g_last, g_slow, g_here, g_player, g_partner, g_happening[64], g_talk[16], g_case[2], g_scene, g_weather, g_hour, g_frames;
static bool g_first;
static int g_screen[64];

EventPlaces GamePlaces(DWORD slide) {
    static EventScreen s[sizeof kScreens / sizeof *kScreens];
    int n = 0;
    for (const EventScreen& k : kScreens) s[n++] = {k.at + slide, k.name};
    return {0x152652C + slide, 0x1526530 + slide, 0x1526508 + slide, 0x1526648 + slide, 0x1526570 + slide, 0x1526664 + slide,
            0x1526584 + slide, 0x1526720 + slide, 0x15264D4 + slide, 0x13F1264 + slide, s, n};
}

static bool Copy(DWORD from, void* to, int size) {
    SIZE_T n = 0;
    return from > 0x10000 && ReadProcessMemory(GetCurrentProcess(), (void*)from, to, size, &n) && (int)n == size;
}
static float Far(const float* a, const float* b) {
    return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}
static Thing* Find(Thing* list, DWORD body) {
    for (int i = 0; i < kMany; i++)
        if (list[i].body == body) return &list[i];
    return 0;
}
static const char* Role(DWORD body) { return body == g_player ? " (you)" : body == g_partner ? " (partner)" : ""; }
static const char* Where(const float* p) {
    static char t[2][80];
    static int i;
    i ^= 1;
    const Thing* you = Find(g_people, g_player);
    if (you && g_player) snprintf(t[i], sizeof t[i], "  at %.1f %.1f %.1f, %.0f m from you", p[0], p[1], p[2], Far(p, you->at));
    else snprintf(t[i], sizeof t[i], "  at %.1f %.1f %.1f", p[0], p[1], p[2]);
    return t[i];
}
static void Signs(const char* kind, const Thing& t, DWORD now_on) {
    DWORD fresh = now_on & ~t.signs;
    for (int i = 0; i < 32; i++)
        if (fresh >> i & 1) Event(Where(t.at), "%s %s%s: %s", kind, t.name, Role(t.body), kSigns[i]);
}
static DWORD SignsOf(DWORD link) {
    DWORD e = EventLinked(link);
    return e ? Read(e + 0x68) | Read(e + 0x6C) : 0;
}

static void Person(Thing& t, bool fresh, float dt) {
    const char* kind = t.body == g_player ? "YOU   " : t.body == g_partner ? "PARTNER" : "PERSON";
    DWORD state = Read(t.body + 0x18C), signs = SignsOf(Read(t.body + 0x1DB2)), car = 0;
    float at[3], life[2];
    char doing[40];
    if (!Copy(t.body + 0x1D0, at, 12) || !Copy(t.body + 0x9DC, life, 8)) return;
    if (state != t.state || fresh) {
        ClassOf(state, doing, sizeof doing);
        const char* d = !strncmp(doing, "Actor_", 6) ? doing + 6 : doing;
        if (!strcmp(d, "Vehicle")) car = EventLinked(Read(t.body + 0x1CD4));
        if (!fresh) {
            char in[80] = "";
            if (car) { strcpy(in, ", car "); What(car, in + 6, sizeof in - 6); }
            Event(Where(at), "%s %s: %s -> %s%s", kind, t.name, t.doing, d, in);
        }
        t.state = state;
        lstrcpynA(t.doing, d, sizeof t.doing);
    }
    if (!fresh && life[0] > 0 && fabsf(life[1]) < 1e6f) {
        bool died = t.health > 0 && life[1] <= 0, back = t.health <= 0 && life[1] > 0;
        if (t.health - life[1] > life[0] * 0.005f || back) {
            char near_[120] = "";
            float best = 6;
            for (const Thing& c : g_cars)
                if (c.body && c.speed > 2 && Far(c.at, at) < best) {
                    best = Far(c.at, at);
                    snprintf(near_, sizeof near_, ", %s is %.1f m away and does %.0f km/h", c.name, best, c.speed * 3.6f);
                }
            char more[260];
            snprintf(more, sizeof more, "%s%s", near_, Where(at));
            Event(more, "%s %s: health %.0f -> %.0f of %.0f%s", kind, t.name, t.health, life[1], life[0], died ? ", DIED" : back ? ", alive again" : "");
        }
    }
    bool own = t.body == g_player || t.body == g_partner;
    float jump = Far(at, t.at);
    if (!fresh && jump > (own ? 4 : 15) && jump > 40 * dt) Event(Where(at), "%s %s: jumped %.0f m", kind, t.name, jump);
    if (signs != t.signs) { Signs(kind, t, signs); t.signs = signs; }
    if (dt > 0) t.speed = jump / dt;
    memcpy(t.at, at, 12);
    t.health = life[1];
}
static void Car(Thing& t, bool fresh, float dt) {
    DWORD signs = SignsOf(Read(t.body + 0x1354));
    float at[3], hurt;
    if (!Copy(t.body + 0x1010, at, 12) || !Copy(t.body + 0xF54, &hurt, 4)) return;
    bool flipped = (Read(t.body + 0x10DC) >> 8 & 0xFF) >= 2;
    float speed = dt > 0 ? Far(at, t.at) / dt : 0;
    if (!fresh) {
        char more[120];
        snprintf(more, sizeof more, ", %.0f -> %.0f km/h%s", t.speed * 3.6f, speed * 3.6f, Where(at));
        if (hurt - t.health > 0.01f && hurt < 1e6f) Event(more, "CAR    %s: damage %.2f -> %.2f", t.name, t.health, hurt);
        if (flipped && !t.flipped) Event(more, "CAR    %s: turned over", t.name);
        if (speed > 70) Event(Where(at), "CAR    %s: jumped %.0f m", t.name, Far(at, t.at));
    }
    memcpy(t.at, at, 12);
    if (signs != t.signs) { Signs("CAR   ", t, signs); t.signs = signs; }
    t.speed = speed > 70 ? 0 : speed;
    t.health = hurt;
    t.flipped = flipped;
}
static int Walk(Thing* list, const DWORD* bodies, int n, bool people, float dt) {
    int alive = 0;
    for (int i = 0; i < kMany; i++) list[i].here = false;
    for (int i = 0; i < n; i++) {
        if (!bodies[i]) continue;
        Thing* t = Find(list, bodies[i]);
        char kind[60];
        if (!t) {
            ClassOf(bodies[i], kind, sizeof kind);
            if (strcmp(kind, people ? "ActorInstance" : "VehicleInstance")) continue;
            t = Find(list, 0);
            if (!t) break;
            *t = {};
            t->body = bodies[i];
            What(t->body, t->name, sizeof t->name);
            people ? Person(*t, true, 0) : Car(*t, true, 0);
            if (!g_first) Event(Where(t->at), "%s %s%s appears", people ? "PERSON" : "CAR   ", t->name, Role(t->body));
        } else if (people) Person(*t, false, dt);
        else Car(*t, false, dt);
        t->here = true;
        alive++;
    }
    for (int i = 0; i < kMany; i++)
        if (list[i].body && !list[i].here) {
            Event(Where(list[i].at), "%s %s is gone", people ? "PERSON" : "CAR   ", list[i].name);
            list[i] = {};
        }
    return alive;
}
static int List(DWORD first, DWORD end, DWORD* out, int most) {
    int n = end > first ? (int)((end - first) / 4) : 0;
    if (n > most) n = most;
    return n && Copy(first, out, n * 4) ? n : 0;
}
static bool In(const DWORD* list, int n, DWORD x) {
    for (int i = 0; i < n; i++)
        if (list[i] == x) return true;
    return false;
}
static void Changed(DWORD* was, DWORD is, const char* kind) {
    if (is == *was) return;
    char a[80];
    What(is, a, sizeof a);
    Event(0, "%s %s", kind, is ? a : "over");
    *was = is;
}

void WatchEvents(const EventPlaces& g, DWORD now) {
    static bool any;
    static DWORD people_n, cars_n;
    if (!any) {
        any = g_first = true;
        g_last = g_slow = g_here = now;
        g_hour = 99;
        EventLinks(g.links);
    }
    g_frames++;
    if (now - g_last >= 500) Event(0, "GAME   stood still for %.1f seconds", (now - g_last) / 1000.0);
    DWORD m = Read(g.player), you = m ? Read(m + 0x10) : 0, partner = m ? Read(m + 0x14) : 0;
    if (you != g_player) {
        char t[80];
        What(you, t, sizeof t);
        g_player = you;
        Event(0, "WORLD  %s%s", you ? "you are now " : "there is no player, a load?", you ? t : "");
    }
    if (partner != g_partner) {
        char t[80];
        What(partner, t, sizeof t);
        g_partner = partner;
        Event(0, "WORLD  the partner is now %s", partner ? t : "nobody");
    }
    float dt = (now - g_last) / 1000.0f;
    g_last = now;
    FlushEvents(now);
    if (now - g_slow < 100 && !g_first) {
        static DWORD before;
        Thing* a = you ? Find(g_people, you) : 0;
        DWORD state = a ? Read(you + 0x18C) : 0;
        if (a && state != before) Person(*a, false, dt);
        before = state;
        return;
    }
    dt = (now - g_slow) / 1000.0f;
    g_slow = now;

    static DWORD list[kMany];
    DWORD v = Read(g.cars), p = Read(g.people);
    cars_n = Walk(g_cars, list, v ? List(Read(v + 0x20C), Read(v + 0x210), list, kMany) : 0, false, dt);
    DWORD first = p ? Read(p + 0x38) : 0;
    people_n = Walk(g_people, list, first ? List(first, first + 4 * Read(p + 0x60), list, kMany) : 0, true, dt);

    DWORD h = Read(g.happenings), found[64];
    int n = h ? List(Read(h + 0x10), Read(h + 0x14), found, 64) : 0;
    for (int i = 0; i < n; i++) {
        if (In(g_happening, 64, found[i]) || !found[i]) continue;
        DWORD w = Read(found[i] + 0xC), who = w ? EventLinked(Read(w + 0x10)) : 0, signs = Read(found[i] + 0x68) | Read(found[i] + 0x6C);
        if (g_first || (who && (Find(g_people, who) || Find(g_cars, who)))) continue;
        char t[80], s[300] = "";
        What(who ? who : w, t, sizeof t);
        for (int b = 0, k = 0; b < 32; b++)
            if (signs >> b & 1 && k < 260) k += snprintf(s + k, sizeof s - k, "%s%s", k ? ", " : "", kSigns[b]);
        Event(0, "EVENT  %s: %s", t, s[0] ? s : "no name");
    }
    memset(g_happening, 0, sizeof g_happening);
    memcpy(g_happening, found, n * 4);

    DWORD c = Read(g.talks), talk[16];
    n = c ? List(Read(c + 0x1C8), Read(c + 0x1CC), talk, 16) : 0;
    for (int i = 0; i < n; i++)
        if (talk[i] && !In(g_talk, 16, talk[i])) { char t[80]; What(talk[i], t, sizeof t); Event(0, "TALK   begins: %s", t); }
    for (DWORD old : g_talk)
        if (old && !In(talk, n, old)) Event(0, "TALK   a conversation is over");
    memset(g_talk, 0, sizeof g_talk);
    memcpy(g_talk, talk, n * 4);

    DWORD k = Read(g.cases), s = Read(g.scenes), w = Read(g.weather);
    Changed(&g_case[0], k ? EventLinked(Read(k + 0x5C)) : 0, "CASE   main:");
    Changed(&g_case[1], k ? EventLinked(Read(k + 0x5E)) : 0, "CASE   second:");
    Changed(&g_scene, s ? EventLinked(Read(s + 8)) : 0, "SCENE  cutscene:");
    Changed(&g_weather, w ? Read(w + 0x94) : 0, "WORLD  weather:");
    DWORD second = k ? Read(k + 0x288) % 86400 : 0;
    if (k && second / 3600 != g_hour) { g_hour = second / 3600; Event(0, "WORLD  it is %02lu:%02lu", g_hour, second / 60 % 60); }
    for (int i = 0; i < g.screen_count && i < 64; i++) {
        DWORD o = Read(g.screens[i].at);
        int state = o ? (int)Read(o + 0xB0) : 0;
        if (state != g_screen[i] && (state == 2 || state == 0)) Event(0, "SCREEN %s %s", g.screens[i].name, state ? "is showing" : "is gone");
        if (state == 2 || state == 0) g_screen[i] = state;
    }
    if (now - g_here >= 5000) {
        const Thing *a = you ? Find(g_people, you) : 0, *b = partner ? Find(g_people, partner) : 0;
        char t[300] = "nobody";
        int q = 0;
        if (a) q = snprintf(t, sizeof t, "you %s %.1f %.1f %.1f health %.0f", a->doing, a->at[0], a->at[1], a->at[2], a->health);
        if (a && b) snprintf(t + q, sizeof t - q, ", partner %s %.1f m away health %.0f", b->doing, Far(a->at, b->at), b->health);
        Event(0, "HERE   %s, %02lu:%02lu, %.0f fps, %lu people, %lu cars", t, second / 3600, second / 60 % 60, g_frames * 1000.0 / (now - g_here), people_n, cars_n);
        g_here = now;
        g_frames = 0;
    }
    g_first = false;
}
