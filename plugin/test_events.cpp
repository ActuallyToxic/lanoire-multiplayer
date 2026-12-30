// Tests the event log. With the path of LANoire.exe it maps the program as plain data, never runs it, and hooks all its tables.
#include "event_table.h"
#include "events.h"
#include "place.h"
#include <stdio.h>
#include <string.h>
#include <string>

static int bad;
static void Check(const char* what, bool good) { printf("%s %s\n", good ? "ok  " : "FAIL", what); bad += !good; }
static wchar_t folder[MAX_PATH];
static std::string All(int i = 0) {
    wchar_t p[MAX_PATH];
    if (i) swprintf(p, MAX_PATH, L"%lstest-events-%d.log", folder, i);
    else swprintf(p, MAX_PATH, L"%lstest-events.log", folder);
    std::string s;
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    char b[4096];
    DWORD n;
    while (f != INVALID_HANDLE_VALUE && ReadFile(f, b, sizeof b, &n, 0) && n) s.append(b, n);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    return s;
}
static int Count(const std::string& s, const char* t) {
    int n = 0;
    for (size_t i = s.find(t); i != std::string::npos; i = s.find(t, i + 1)) n++;
    return n;
}
static bool Has(const char* t) { bool h = Count(All(), t) > 0; if (!h) printf("     not found: %s\n", t); return h; }

extern "C" {
DWORD g_in[8], g_got[8], g_target, g_arg[2], g_flags;
void Probe();
void CallSlot();
}
__asm__(".intel_syntax noprefix\n"
        ".globl _Probe\n_Probe:\n"
        "pop dword ptr [_g_target]\n"
        "pushfd\n pop dword ptr [_g_flags]\n"
        "mov [_g_got], eax\n mov [_g_got+4], ecx\n mov [_g_got+8], edx\n mov [_g_got+12], ebx\n"
        "mov [_g_got+16], esi\n mov [_g_got+20], edi\n mov [_g_got+24], ebp\n mov [_g_got+28], esp\n"
        "mov eax, [esp+4]\n mov [_g_arg], eax\n mov eax, [esp+8]\n mov [_g_arg+4], eax\n"
        "mov eax, 0x12345\n ret 8\n"
        ".globl _CallSlot\n_CallSlot:\n"
        "pushad\n"
        "push 0x2222\n push dword ptr [_g_in+28]\n"
        "mov eax, [_g_in]\n mov ecx, [_g_in+4]\n mov edx, [_g_in+8]\n mov ebx, [_g_in+12]\n"
        "mov esi, [_g_in+16]\n mov edi, [_g_in+20]\n mov ebp, [_g_in+24]\n"
        "stc\n call dword ptr [_g_target]\n"
        "popad\n ret\n"
        ".att_syntax prefix\n");

static BYTE* pool;
static DWORD used, slide;
static DWORD New(int size) { DWORD a = (DWORD)pool + used; used += (size + 31) & ~31; return a; }
static DWORD& D(DWORD a) { return *(DWORD*)a; }
static float& F(DWORD a) { return *(float*)a; }
static DWORD Str(const char* s) { DWORD a = New((int)strlen(s) + 1); strcpy((char*)a, s); return a; }
static DWORD Table(const char* name) {
    for (const EventKind& k : kEventKinds) if (!strcmp(k.name, name)) return k.table + slide;
    return 0;
}
static DWORD links, link_table, plain;
static WORD Link(DWORD object) { static WORD n; n++; D(link_table + n * 8 + 4) = object; return n; }
static DWORD Named(DWORD table, const char* name) { DWORD o = New(0x400); D(o) = table; D(o + 0xC) = Str(name); return o; }

static EventPlaces g;
static DWORD people, cars, player, happenings, cases, scenes, talks, weather, screen, now_;
static DWORD people_list, car_list, happening_list;
static EventScreen screens[1];
static DWORD Glob(DWORD v) { DWORD a = New(4); D(a) = v; return a; }
static DWORD State(const char*, DWORD table) { DWORD s = New(16); D(s) = table + slide; return s; }
static DWORD on_foot, dead, climbing, driving;
static DWORD Person(const char* name) {
    DWORD b = New(0x1E00);
    D(b) = 0x112682C + slide;
    D(b + 0xC8) = Named(plain, name);
    D(b + 0x18C) = on_foot;
    F(b + 0x9DC) = F(b + 0x9E0) = 100;
    D(b + 0x1CD4) = 0xFFFF;
    DWORD e = New(0x80), w = New(0x20);
    D(e + 0xC) = w; D(w + 0x10) = Link(b);
    D(b + 0x1DB0) = Link(e) << 16;
    return b;
}
static void Step(int ms = 110) { now_ += ms; WatchEvents(g, now_); }
static void Join(DWORD b) { DWORD n = D(people + 0x60); D(people_list + 4 * n) = b; D(people + 0x60) = n + 1; }

static void TestWriter() {
    CloseEvents();
    Check("a log opens", OpenEvents(folder, L"test-events"));
    for (int i = 0; i < 50; i++) Event("  here", "ACTION Same");
    Event(0, "ACTION Other");
    Check("the same thing 50 times is one line", Count(All(), "ACTION Same") == 1 && Has("ACTION Same  here") && Has("ACTION Other"));
    FlushEvents(GetTickCount() + 6000);
    Check("then it says how often", Has("ACTION Same  (49 more times)"));
    CloseEvents();
    OpenEvents(folder, L"test-events");
    Check("the last game's log is kept", !All().size() && Count(All(1), "ACTION Other") == 1);
    FlushEvents(GetTickCount() + 20000);
    for (int i = 0; i < 1000; i++) Event(0, "ACTION Number %d", i);
    Check("a flood is cut off", Count(All(), "Number") == 400);
    FlushEvents(GetTickCount() + 40000);
    Check("and it says so", Has("600 lines left out"));
    char big[2000];
    memset(big, 'x', sizeof big);
    big[1999] = 0;
    Event(big, "%s", big);
    EventLine(big);
    Check("very long lines are cut", All().size() > 1000 && All().back() == '\n');
    for (int i = 0; i < 6; i++) { CloseEvents(); OpenEvents(folder, L"test-events"); }
    wchar_t p[MAX_PATH];
    swprintf(p, MAX_PATH, L"%lstest-events-5.log", folder);
    Check("five games are kept, not more", GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES);
}

static void TestHooks(const wchar_t* exe) {
    HMODULE m = LoadLibraryExW(exe, 0, DONT_RESOLVE_DLL_REFERENCES);
    Check("the game's file is mapped", m != 0);
    if (!m) return;
    slide = (DWORD)m - 0x400000;
    plain = 0x11F947C + slide;
    const int all = sizeof kEventKinds / sizeof *kEventKinds;
    int slots = 0, same = 0;
    static DWORD real[600];
    static void** at[600];
    for (const EventKind& k : kEventKinds)
        for (int w = k.behaviour ? 0x24 : 8; w <= (k.behaviour ? 0x28 : 8); w += 4) { at[slots] = (void**)(k.table + slide + w); real[slots] = D((DWORD)at[slots]); slots++; }
    int n = HookEvents(slide);
    printf("     %d tables, %d places, %d hooked\n", all, slots, n);
    Check("every place is hooked", n == slots && n == 386);
    for (int i = 0; i < slots; i++) same += *at[i] == (void*)real[i];
    Check("none still points at the old one", !same);
    int again = HookEvents(slide);
    Check("hooking twice does nothing", !again);
    for (int i = 0; i < slots; i++) {
        DWORD old;
        BYTE* f = (BYTE*)real[i];
        VirtualProtect(f, 10, PAGE_EXECUTE_READWRITE, &old);
        f[0] = 0x68; memcpy(f + 1, &real[i], 4);
        f[5] = 0xE9; DWORD d = (DWORD)Probe - (real[i] + 10); memcpy(f + 6, &d, 4);
    }
    FlushInstructionCache(GetCurrentProcess(), 0, 0);
    DWORD self = New(0x400), who = Named(plain, "wrong"), body = New(0x1E00);
    D(body) = 0x112682C + slide; D(body + 0xC8) = who; D(who + 0xC) = Str("ralph_dunn");
    int right = 0, regs = 0, args = 0, flags = 0;
    for (int i = 0; i < slots; i++) {
        D(self) = (DWORD)at[i] & ~3u;
        DWORD in[8] = {0xA1, self, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, body};
        memcpy(g_in, in, sizeof in);
        g_target = (DWORD)*at[i];
        CallSlot();
        right += g_target == real[i];
        regs += !memcmp(g_got, g_in, 28);
        args += g_arg[0] == body && g_arg[1] == 0x2222;
        flags += g_flags & 1;
    }
    printf("     right %d, registers %d, values %d, flags %d\n", right, regs, args, flags);
    Check("each call reaches the right function", right == slots);
    Check("with every register, value and flag as it was", regs == slots && args == slots && flags == slots);
    Check("behaviours are in the log with the person's name", Has("MIND   ralph_dunn begins IdleBehavior") && Has("MIND   ralph_dunn ends IdleBehavior"));

    CloseEvents(); OpenEvents(folder, L"test-events");
    auto Run = [&](const char* name) {
        memset((void*)g_in, 0, sizeof g_in);
        D(self) = Table(name); g_in[1] = self; g_in[7] = body; g_target = D(Table(name) + 8); CallSlot();
    };
    memset((void*)self, 0, 0x400);
    D(self + 0xC) = 0xFFFFFFFF; D(self + 0x10) = 11;
    for (const EventKind& k : kEventKinds) if (strstr(k.name, "CaseAction") && k.fields && kEventFields[k.first].choices == 0) for (int i = 0; i < k.fields; i++)
        if (!strcmp(kEventFields[k.first + i].name, "FailureReason")) { Run(k.name); break; }
    Check("a failed case says why", Has("FailureReason Death"));
    memset((void*)self, 0, 0x400);
    WORD l = Link(body);
    D(self + 0xC) = l; F(self + 0x10) = 35; D(self + 0x14) = 1;
    Run("SetActorHealthAction");
    Check("an action shows its person, number and yes/no", Has("ACTION SetActorHealthAction: Actor ralph_dunn, Health 35, AllowRevival"));
    memset((void*)self, 0xEE, 0x400);
    for (const EventKind& k : kEventKinds) if (!k.behaviour) Run(k.name);
    Check("nonsense in an action does no harm", true);
}

static void TestWorld() {
    CloseEvents(); OpenEvents(folder, L"test-events");
    on_foot = State("", 0x112838C); dead = State("", 0x11276C4); climbing = State("", 0x11279EC); driving = State("", 0x112775C);
    people = New(0x400); cars = New(0x400); player = New(0x40); happenings = New(0x40); cases = New(0x400); scenes = New(0x40); talks = New(0x400); weather = New(0x100);
    people_list = New(0x1000); car_list = New(0x1000); happening_list = New(0x400); screen = New(0x100);
    D(people + 0x38) = people_list;
    D(cars + 0x20C) = D(cars + 0x210) = car_list;
    D(happenings + 0x10) = D(happenings + 0x14) = happening_list;
    D(cases + 0x5C) = 0xFFFFFFFF; D(scenes + 8) = 0xFFFF; D(cases + 0x288) = 86400 + 9 * 3600 + 300;
    D(weather + 0x94) = Named(plain, "Clear");
    screens[0] = {Glob(screen), "UIFailureScreen"};
    g = {Glob(people), Glob(cars), Glob(player), Glob(happenings), Glob(cases), Glob(scenes), Glob(talks), Glob(weather), links, Glob(0), screens, 1};
    now_ = 0xFFFFF000;
    DWORD you = Person("Player"), partner = Person("stefan"), ped = Person("ped_12");
    D(player + 0x10) = you; D(player + 0x14) = partner;
    Join(you); Join(partner);
    Step(); Step();
    Check("the start: weather and time", Has("WORLD  weather: Clear") && Has("WORLD  it is 09:05"));
    Join(ped); F(ped + 0x1D0) = 30; Step();
    Check("somebody appears", Has("PERSON ped_12 appears  at 30.0 0.0 0.0, 30 m from you"));

    DWORD car = New(0x1A00);
    D(car) = 0x12173E0 + slide; D(car + 0xB0) = Named(plain, "Nash_600");
    DWORD ce = New(0x80); D(car + 0x1354) = Link(ce);
    D(car_list) = car; D(cars + 0x210) = car_list + 4;
    F(car + 0x1010) = 3; Step(); F(car + 0x1010) = 1.5f; Step();
    Check("a car appears", Has("CAR    Nash_600 appears"));
    F(you + 0x9E0) = 20; F(car + 0x1010) = 0.4f; Step();
    Check("you are hurt, with the car that is close", Has("health 100 -> 20 of 100, Nash_600 is"));
    F(you + 0x9E0) = -5; D(you + 0x18C) = dead; Step();
    Check("you die", Has("health 20 -> -5 of 100, DIED") && Has("YOU    Player: OnFoot -> Dead"));
    F(you + 0x9E0) = 100; D(you + 0x18C) = on_foot; F(you + 0x1D0) = 82; Step();
    Check("you come back somewhere else", Has(", alive again") && Has("YOU    Player: Dead -> OnFoot") && Has("YOU    Player: jumped 82 m"));
    D(partner + 0x18C) = climbing; Step();
    Check("the partner climbs", Has("PARTNER stefan: OnFoot -> Climbing"));
    D(you + 0x18C) = driving; D(you + 0x1CD4) = Link(car); Step(20);
    Check("you get in a car, seen at once", Has("OnFoot -> Vehicle, car Nash_600"));
    D(ce + 0x6C) = 1 << 19 | 1 << 16; Step();
    Check("a crash and a siren", Has("Nash_600: car collision") && Has("Nash_600: siren on"));
    D(car + 0x10DC) = 1 << 8; Step();
    Check("a car that stands on its wheels is not turned over", !Has("turned over"));
    F(car + 0xF54) = 0.5f; D(car + 0x10DC) = 2 << 8; Step();
    Check("the car is damaged and on its roof", Has("damage 0.00 -> 0.50") && Has("turned over"));
    DWORD boom = New(0x80); D(boom + 0xC) = New(0x20); D(D(boom + 0xC) + 0x10) = 0xFFFF; D(boom + 0x68) = 1 << 22;
    D(happening_list) = boom; D(happenings + 0x14) = happening_list + 4; Step(); Step();
    Check("an explosion, once", Count(All(), "explosion") == 1);
    D(screen + 0xB0) = 1; Step(); D(screen + 0xB0) = 2; Step(); D(screen + 0xB0) = 0; Step();
    Check("a screen comes and goes", Has("SCREEN UIFailureScreen is showing") && Has("SCREEN UIFailureScreen is gone"));
    D(cases + 0x5C) = 0xFFFF0000 | Link(Named(plain, "trafficfreeroam")); Step();
    Check("the case", Has("CASE   main: trafficfreeroam"));
    DWORD talk = Named(plain, "chat_4"), tl = New(16); D(tl) = talk; D(talks + 0x1C8) = tl; D(talks + 0x1CC) = tl + 4; Step(); D(talks + 0x1CC) = tl; Step();
    Check("a conversation", Has("TALK   begins: chat_4") && Has("TALK   a conversation is over"));
    D(people + 0x60) = 2; Step();
    Check("somebody is gone", Has("PERSON ped_12 is gone"));
    Step(8500);
    Check("the game stood still", Has("GAME   stood still for 8.5 seconds"));
    Check("where everybody is, every 5 seconds", Has("HERE   you Vehicle") && Has("partner Climbing"));
    D(player + 0x10) = D(player + 0x14) = D(people + 0x60) = 0; Step();
    Check("a load", Has("there is no player, a load?"));
    D(g.people) = D(g.cars) = D(g.player) = D(g.happenings) = D(g.cases) = D(g.scenes) = D(g.talks) = D(g.weather) = 0; Step(); Step();
    D(g.people) = D(g.cars) = D(g.player) = D(g.happenings) = D(g.cases) = D(g.scenes) = D(g.talks) = D(g.weather) = 0x20001; Step(); Step();
    Check("missing or broken managers do no harm", true);
    DWORD t = GetTickCount(); 
    for (int i = 0; i < 40; i++) { DWORD p = Person("crowd"); if (i) Join(p); }
    D(g.people) = people; D(g.player) = player; D(player + 0x10) = you;
    LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    for (int i = 0; i < 100; i++) Step();
    QueryPerformanceCounter(&b);
    double ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart / 100;
    printf("     one look at 40 people takes %.2f ms, 10 times a second\n", ms);
    Check("a look takes under 3 ms", ms < 3 && t);
}

int wmain(int n, wchar_t** a) {
    GetModuleFileNameW(0, folder, MAX_PATH);
    *(wcsrchr(folder, L'\\') + 1) = 0;
    pool = (BYTE*)VirtualAlloc(0, 4 << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    link_table = New(0x4000);
    DWORD m = New(0x20);
    D(m + 8) = link_table;
    links = New(4);
    D(links) = m;
    EventLinks(links);
    TestWriter();
    if (n > 1) {
        TestHooks(a[1]);
        TestWorld();
    } else printf("     give the path of LANoire.exe for the rest\n");
    CloseEvents();
    printf("%d failed\n", bad);
    return bad;
}
