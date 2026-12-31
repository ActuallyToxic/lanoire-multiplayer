// Test D for L.A. Noire build 2675.1: two PCs, both walk, live.
// The pause menu has a Multiplayer tab, where Social Club was: invite a friend, join one, leave, swap the looks.
// F8 lets a Steam friend join: they right-click your name in Steam and pick Join Game. You are the main officer, they are the partner. F8 again ends it.
// F3 and F4 are the old way, with the Steam ID in a text file: F3 you are the main officer, F4 you are the partner. F3 or F4 again ends it.
// F5 swaps the looks or puts them back. F9 lets the partner go, F9 again goes on.
// F6 next to your friend's car: ride along. F6 again: get out. Alone, F6 is a rehearsal: in a car it writes down how you drive, on foot your partner drives it again and you can ride along.
// It sends your own spot 20 times a second, only to the friend who joined, or the Steam ID in secondbadge-friend.txt. The log never has an ID in it.
#include "alone.h"
#include "attach.h"
#include "drive.h"
#include "events.h"
#include "focus.h"
#include "friend.h"
#include "front.h"
#include "hold.h"
#include "menu.h"
#include "name.h"
#include "party.h"
#include "status.h"
#include "street.h"
#include "support.h"
#include "tag.h"
#include "watch.h"

static void(__cdecl* g_steam)();
static Game g_game;
static Legs g_legs;
static Looks g_looks;
static Party g_party;
static Invites g_invites;
static Front g_window;
static Clock g_clock;
static EventPlaces g_places;
static RideGame g_cars;
static Ride g_ride;
static StreetGame g_town;
static Street g_street;
static Drive g_drive;
static Alone g_alone;
static TagGame g_tags;
static Tag g_tag;
static Badge g_badge;
static Status g_status;
static bool g_can_drive;
static volatile bool g_events;
static volatile LONG g_away;

static bool InFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}
static void Watch(DWORD now, bool front, const bool* hit) {
    static const char* const kNames[6] = {"F3", "F4", "F5", "F9", "F8", "F6"};
    static const char* const kDoing[] = {"on foot", "in a car", "doing something else", "down", "dead"};
    static bool was = true;
    static int friend_ = -1;
    if (front != was) Event(0, front ? "WINDOW the game is in front" : "WINDOW you left the game's window");
    was = front;
    for (int i = 0; i < 6; i++)
        if (hit[i]) Event(0, "KEY    %s", kNames[i]);
    const Mirror& m = g_party.both.follow.mirror;
    int state = g_party.both.role && m.any ? m.state : -1;
    if (state != friend_) Event(0, "FRIEND %s", state < 0 ? "no messages" : kDoing[state <= DEAD ? state : 2]);
    friend_ = state;
    WatchEvents(g_places, now);
}
static void NameTag(DWORD now) {
    static bool was;
    const Together& both = g_party.both;
    if (was && !both.role) g_tag.Result();
    was = both.role;
    DWORD player, partner;
    WhyNot(g_game, &player, &partner);
    if (player && Read(player) != g_game.actor_vtable) player = 0;
    Lines lines;
    g_status.Look(g_party, player, g_badge.Paused(), now, &lines);
    g_badge.Take(lines, now);
    g_tag.Take(both.role ? both.body : 0, both.body ? g_status.Name(g_party, now) : L"", both.body && Read(both.body + 0x18C) == both.body + 0x1CC4, now, g_status.colour.c);
}
static void Frame() {
    static const int kKeys[6] = {VK_F3, VK_F4, VK_F5, VK_F9, VK_F8, VK_F6};
    static bool was[6];
    bool front = InFront(), hit[6];
    for (int i = 0; i < 6; i++) {
        bool down = front && (GetAsyncKeyState(kKeys[i]) & 0x8000) && !(GetAsyncKeyState(VK_MENU) & 0x8000);   // not Alt+F4
        hit[i] = down && !was[i];
        was[i] = down;
    }
    if (!g_party.steam && FriendsKnown() && ListenForFriends(&g_invites)) { g_party.steam = &g_invites; AskForLobby(); }
    MenuThread();
    DWORD now = GetTickCount();
    int keys = (hit[0] || hit[1] ? KEY_END : 0) | (hit[2] ? KEY_LOOKS : 0) | (hit[3] ? KEY_HANDS : 0) | (hit[4] ? KEY_OPEN : 0);
    if (!g_party.both.role && (hit[0] || hit[1])) {
        Link l;
        if (const char* no = LinkToFriend(&l)) { Log("Not started, %s", no); return; }
        g_party.Direct(hit[0] ? HOST : GUEST, l, now);
        MessageBeep(MB_OK);
        keys = 0;
    }
    if (g_events) Watch(now, front, hit);
    if (g_can_drive) {
        static bool ours;
        DWORD player, partner;
        WhyNot(g_game, &player, &partner);
        if (player && Read(player) != g_game.actor_vtable) player = 0;
        if (!player || (partner && Read(partner) != g_game.actor_vtable)) partner = 0;
        bool together = g_party.both.role, key = hit[5] && !together;
        if (hit[5] && together) keys |= KEY_CAR;
        if (g_alone.on) {
            ours = g_alone.Frame(player, partner, key, hit[3] || together);
            if (!together || ours) Hold(ours ? partner : 0);
            keys &= ~KEY_HANDS;
        } else if (key && g_drive.Good() && partner && Read(player + 0x18C) == player + 0x1A60 && Read(partner + 0x18C) == partner + 0x1A60) {
            g_alone.Start(g_cars, g_game, g_drive.route, g_drive.type);
        } else {
            g_drive.Frame(g_cars.cars, player, key, g_cars.clock());
        }
    }
    g_party.Frame(now, keys, front, (DWORD)g_away);
    NameTag(now);
    if (const char* say = KeepFront(g_party.Busy(), front, now)) Log("%s", say);
}
extern "C" __attribute__((force_align_arg_pointer)) void __cdecl SteamHook() {
    g_steam();
    Frame();
}

void Start() {
    Log("---- two PC test loaded, process %lu", GetCurrentProcessId());
    if (!RightBuild()) { Log("Not build 2675.1. Doing nothing."); return; }
    bool can_leave = FindFront((DWORD)GetModuleHandleW(0) - 0x400000, &g_window);
    if (can_leave) StayWindowed(g_window);
    void** slot = FindImport(GetModuleHandleW(0), "steam_api.dll", "SteamAPI_RunCallbacks");
    if (!slot || !SteamFound() || !FindGame(&g_game, &g_legs, &g_looks)) { Log("The game or its Steam file was not as expected. Doing nothing."); return; }
    if (!FindMoves((DWORD)GetModuleHandleW(0) - 0x400000, &g_legs.moves)) Log("The functions for an exact spot, jumps and ladders were not found, so the partner only walks");
    g_party.Begin(g_game, g_legs, g_looks);
    if (FindClock((DWORD)GetModuleHandleW(0) - 0x400000, &g_clock)) g_party.both.clock = &g_clock;
    else Log("The time of day was not found, so it is not shared");
    g_can_drive = FindRide((DWORD)GetModuleHandleW(0) - 0x400000, &g_cars);
    if (g_can_drive) { g_ride.game = &g_cars; g_party.both.ride = &g_ride; }
    else Log("The car functions were not found, so cars are not shared and F6 does nothing");
    static const Numbered kNumbers = {&g_street, [](void* s, DWORD car) { return ((Street*)s)->NumberOf(car); }, [](void* s, WORD number) { return ((Street*)s)->Give(number); }, [](void* s, DWORD car) { ((Street*)s)->Clear(car); }};
    wchar_t off[MAX_PATH];
    lstrcpynW(off, LogFolder(), MAX_PATH - 40);
    lstrcatW(off, L"secondbadge-no-street.txt");
    if (GetFileAttributesW(off) != INVALID_FILE_ATTRIBUTES) Log("secondbadge-no-street.txt is there, so traffic and people are not shared");
    else if (g_can_drive && FindStreet((DWORD)GetModuleHandleW(0) - 0x400000, &g_cars, g_legs, &g_town) && TakeCalm((DWORD)GetModuleHandleW(0) - 0x400000)) {
        g_street.game = &g_town;
        g_party.both.street = &g_street;
        g_ride.numbers = &kNumbers;
    } else Log("The street functions were not found, so traffic and people are not shared");
    bool can_write = FindTag((DWORD)GetModuleHandleW(0) - 0x400000, &g_tags);
    if (!can_write) Log("The text functions were not found, so there are no name tags and no status box");
    lstrcpynW(off, LogFolder(), MAX_PATH - 40);
    lstrcatW(off, L"secondbadge-no-names.txt");
    if (GetFileAttributesW(off) != INVALID_FILE_ATTRIBUTES) Log("secondbadge-no-names.txt is there, so there are no name tags");
    else if (can_write) g_tag.Begin(&g_tags);
    lstrcpynW(off, LogFolder(), MAX_PATH - 40);
    lstrcatW(off, L"secondbadge-no-box.txt");
    if (GetFileAttributesW(off) != INVALID_FILE_ATTRIBUTES) Log("secondbadge-no-box.txt is there, so there is no status box");
    else if (can_write) g_badge.Begin(&g_tags);
    g_steam = (void(__cdecl*)()) * slot;
    if (!TakeHold() || !SwapOne(slot, (void*)SteamHook)) { Log("Could not swap the entry. Doing nothing."); return; }
    if (can_leave) GuardFront(g_window, SteamHook);
    else Log("The game stops when you leave its window, so stay in it");
    MenuGame menu;
    if (!FindMenu((DWORD)GetModuleHandleW(0) - 0x400000, &menu) || !AddMenu(menu, &g_party)) Log("The pause menu was not as expected, so there is no Multiplayer tab. F8 still works");
    g_places = GamePlaces((DWORD)GetModuleHandleW(0) - 0x400000);
    EventLinks(g_places.links);
    if (OpenEvents(LogFolder(), L"" MOD "-events")) {
        LogToo = EventLine;
        g_events = true;
        Log("Everything that happens goes into %s-events.log, %d of 386 listeners are in place", MOD, HookEvents((DWORD)GetModuleHandleW(0) - 0x400000));
    } else Log("The event log could not be opened");
    Log("Ready. Multiplayer is in the pause menu, where Social Club was. F8: let a Steam friend join, F8 again ends it. F5 looks, F9 lets the partner go. F6: get in your friend's car or out of it. Alone: rehearsal, F6 in a car writes down your drive, F6 on foot plays it. The old way: F3 host, F4 guest, with the text file.");
    // This thread only looks which window is in front, so the log can say if a stop was an alt-tab.
    for (DWORD last = GetTickCount();;) {
        Sleep(100);
        DWORD now = GetTickCount();
        if (!InFront()) InterlockedExchangeAdd(&g_away, (LONG)(now - last));
        last = now;
    }
}
