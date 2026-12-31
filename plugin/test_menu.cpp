#include "test_party.h"
#include "menu.h"
#include "watch.h"
#include <map>

// A made-up pause menu and a made-up yes or no box. They are run the way the game's own manager does it (0xC6AB50).
alignas(16) static BYTE menu[0x300], dialog[0x300], screens[0x100], labels[6][0x100], input[0x600];
static DWORD links[16], links_object[4], open_list[16];
static DWORD links_at, screens_at, box_at, input_at, type[2][8];
static std::map<DWORD, std::wstring> words;
static int shows, sizes, frames, openings, overlays;
static bool wrong, confirm, back, click_yes, click_no;
static DWORD D_(const void* p) { return (DWORD)p; }
static DWORD& At(BYTE* b, int off) { return *(DWORD*)(b + off); }

struct GameText { const wchar_t* at; WORD size, room; };
static void __attribute__((thiscall)) SetWords(DWORD label, const GameText* t, int flag) {
    if (flag || wcslen(t->at) != t->size || t->room <= t->size) wrong = true;
    words[label] = t->at;
}
extern "C" {
void __cdecl GotShow(DWORD manager, DWORD what) {
    if (manager != D_(screens) || what != D_(dialog)) wrong = true;
    DWORD& end = At(screens, 0x78);
    for (DWORD a = At(screens, 0x74); a < end; a += 4) if (*(DWORD*)a == what) wrong = true;   // never twice in the list
    *(DWORD*)end = what; end += 4;
    At(dialog, 0xB0) = 1;
    shows++;
}
void __cdecl GotSize(DWORD what, DWORD from) { if (what != D_(dialog) || from != D_(menu) + 0x218) wrong = true; sizes++; }
int __cdecl GotPressed(DWORD what, DWORD zero) { if (what != D_(input) + 0x150 || zero) wrong = true; return back; }
void FakeShow(); void FakeSize(); void FakePressed(); void JustReturn();
}
__asm__(".intel_syntax noprefix\n"
        ".globl _FakeShow\n_FakeShow:\n push edi\n push eax\n call _GotShow\n add esp, 8\n ret\n"
        ".globl _FakeSize\n_FakeSize:\n push ecx\n push eax\n call _GotSize\n add esp, 8\n ret\n"
        ".globl _FakePressed\n_FakePressed:\n push ecx\n push dword ptr [esp+8]\n call _GotPressed\n add esp, 8\n ret 4\n"
        ".globl _JustReturn\n_JustReturn:\n ret\n.att_syntax prefix\n");
static int __attribute__((thiscall)) GameOpening(DWORD) { openings++; words[D_(labels[5])] = L"Social Club"; return 7; }
static void SocialClub() { overlays++; }
static void* slots[3];
static int __attribute__((thiscall)) GameFrame(DWORD, float, DWORD in) {
    frames++;
    if (!in) return 0;
    if (confirm) ((void (*)())slots[2])();
    return 0;
}
static MenuGame Fake() {
    return {D_(&links_at), D_(&screens_at), D_(&box_at), D_(&input_at), D_(type[1]), 0x777, &slots[0], &slots[1], &slots[2],
            (DWORD)&FakeShow, (DWORD)&FakeSize, (DWORD)&SetWords, (DWORD)&FakePressed, (DWORD)&JustReturn};
}
static int mine_;
static void Pause(int c) {
    who = mine_ = c;
    memset(menu, 0, sizeof menu); memset(dialog, 0, sizeof dialog); memset(screens, 0, sizeof screens);
    links_object[2] = D_(links); links_at = D_(links_object); screens_at = D_(screens); box_at = D_(dialog); input_at = D_(input);
    type[0][4] = D_(type[1]);                             // one kind of label comes from the other
    for (int i = 0; i < 6; i++) { memset(labels[i], 0, 256); links[2 * i + 1] = D_(labels[i]); At(labels[i], 8) = D_(type[i % 2]); At(labels[i], 0xD0) = 1; }
    for (int i = 0; i < 5; i++) At(dialog, 0xE0 + 0x24 * i) = 0xABCD0000 | i;
    At(menu, 0x170) = 0x00010000 | 5;
    At(dialog, 0) = 0x777;
    At(screens, 0x74) = D_(open_list); open_list[0] = D_(menu); At(screens, 0x78) = D_(open_list + 1);
    At(menu, 0xB0) = 2;
    slots[0] = (void*)&GameOpening; slots[1] = (void*)&GameFrame; slots[2] = (void*)&SocialClub;
    confirm = back = click_yes = click_no = false;
    AddMenu(Fake(), &p[c]);
    MenuThread();
    ((int(__attribute__((thiscall))*)(DWORD))slots[0])(D_(menu));
}
static void Update() {                                    // one frame of the manager: the top one first, and it eats the input
    who = mine_;
    DWORD in = D_(input), copy[16];
    int n = (int)(At(screens, 0x78) - At(screens, 0x74)) / 4;
    memcpy(copy, open_list, sizeof copy);
    for (int i = n - 1; i >= 0; i--) {
        BYTE* it = (BYTE*)copy[i];
        DWORD& state = At(it, 0xB0);
        if (state == 1) { state = 2; in = 0; continue; }
        if (state == 3) { state = 0; At(screens, 0x78) -= 4; continue; }
        if (state != 2) { wrong = true; continue; }
        if (it == menu) { if (((int(__attribute__((thiscall))*)(DWORD, float, DWORD))slots[1])(D_(menu), 0.016f, in) & 255) in = 0; continue; }
        if (!in) continue;
        bool only = At(dialog, 0x1F8) == 4;
        if (click_yes || click_no || back) {
            if (!only || click_yes) { At(dialog, 0x20C) = click_yes; state = 3; }
        }
        in = 0;
    }
    confirm = click_yes = click_no = back = false;
}
static bool Boxed() { return At(screens, 0x78) - At(screens, 0x74) == 8; }
static void Pick() { confirm = true; for (int i = 0; i < 4; i++) Update(); }
static void Press(int what) { (what == 1 ? click_yes : what == 2 ? back : click_no) = true; for (int i = 0; i < 6; i++) Update(); }
static std::wstring Text(int i) { return labels[i][0x88] ? words[D_(labels[i])] : L"-"; }
static bool Reads(const wchar_t* text, const wchar_t* yes, const wchar_t* no, const wchar_t* ok = L"-") {
    bool good = Boxed() && Text(0) == L"Multiplayer" && Text(1) == text && Text(2) == yes && Text(3) == no && Text(4) == ok;
    if (!good) printf("     box %d: %ls | %ls | %ls | %ls | %ls\n", Boxed(), Text(0).c_str(), Text(1).c_str(), Text(2).c_str(), Text(3).c_str(), Text(4).c_str());
    return good;
}

static bool Plays(const wchar_t* start, const wchar_t* no) {
    bool good = Boxed() && !Text(1).compare(0, wcslen(start), start) && Text(1).find(L"The connection is good, ") != std::wstring::npos && Text(2) == L"Leave" && Text(3) == no;
    if (!good) printf("     box %d: %ls | %ls | %ls\n", Boxed(), Text(1).c_str(), Text(2).c_str(), Text(3).c_str());
    return good;
}
static void TestMade() {
    New(10); Go(1); Pause(0);
    Check("the tab says Multiplayer, and the game's own opening ran", words[D_(labels[5])] == L"Multiplayer" && openings == 1 && Says(0, "tab says Multiplayer"));
    int f = frames; Update(); Update();
    Check("nothing picked: the game's menu runs as always, no box", frames == f + 2 && !shows);
    Pick();
    Check("picking it opens our box, not Social Club", Reads(L"Bob is in L.A. Noire. Invite them?", L"Invite", L"Back") && !overlays && sizes == 1);
    Check("the box is set up like the game does it", At(dialog, 0x1F8) == 0 && At(dialog, 0x1F0) == 2 && At(dialog, 0x1F4) == 0x01010101 && !At(dialog, 0x1DC) && !At(dialog, 0x1EC) && At(dialog, 0x20C) == 0xFFFFFFFF);
    Press(0);
    Check("Back closes it, nothing happened", !Boxed() && !p[0].Busy() && !invited[0] && rich[0].empty());
    f = frames; Update();
    Check("and the game's menu goes on", frames == f + 1);
    Pick(); Press(1);
    Check("Invite: Steam sends it, and the box says so", invited[0] == B && Reads(L"Invited. They can also pick Join in this menu.", L"-", L"-", L"OK"));
    Press(1); One(0); Go(1);
    Check("the game is open now", !Boxed() && p[0].open && rich[0] == "+secondbadge 3" && Says(0, "Menu: invite a friend") && Says(0, "Invited a friend"));
    Pick();
    Check("picked again: it waits", Reads(L"Your game is open. Waiting for a friend.", L"Close", L"Next") && At(dialog, 0x1F0) == 3);
    Press(0);
    Check("Next: invite again", Reads(L"Bob is in L.A. Noire. Invite them?", L"Invite", L"Back"));
    Press(0);

    Pause(1); Pick();
    Check("the friend's menu offers to join", Reads(L"Ann has an open game. Join them?", L"Join", L"Back"));
    Press(1); Check("Join closes the menu's box", !Boxed());
    Go(8);
    Check("they walk together, no key and no Steam window", Paired() && dressed[1] == 1);
    Pick();
    Check("while playing: with whom", Plays(L"You are playing with Ann. ", L"Next"));
    Press(2);
    Check("Escape leaves at once, not to the next question", !Boxed() && Paired());
    Pick(); Press(0);
    Check("Next: the looks", Reads(L"Swap the looks of the two officers?", L"Swap", L"Back"));
    Press(1); Go(2);
    Check("the looks are swapped back", undressed[1] == 1 && Paired());
    Pick(); Press(1); Go(5);
    Check("Leave ends it, the host stays open", Apart() && p[0].open && !rich[0].empty());
    Pause(0); Pick(); Press(1); Go(1);
    Check("the host closes", !p[0].Busy() && rich[0].empty());

    New(10); playing[2] = true; names[2] = "Q\xC3\xA9 [x]|\xE2\x98\x85 7"; Pause(0); Pick();
    Check("two friends: one after the other", Reads(L"Bob is in L.A. Noire. Invite them?", L"Invite", L"Next"));
    Press(0);
    Check("strange letters in a name are left out", Reads(L"Q\u00E9 x 7 is in L.A. Noire. Invite them?", L"Invite", L"Back"));
    Press(1); Check("the right one is invited", invited[0] == C);
    New(10); playing[1] = false; Pause(0); Pick();
    Check("no friend in the game", Reads(L"No Steam friend is in L.A. Noire right now. Open your game, so one can join later?", L"Open", L"Back"));
    Press(1); Go(1);
    Check("Open opens it", p[0].open && !rich[0].empty() && !invited[0]);
    New(10); rich[1] = "+secondbadge 1"; Pause(0); Pick();
    Check("another version: said, nothing to join", Reads(L"Bob has another version of Second Badge. You both need the same one.", L"-", L"-", L"OK"));
    Press(1); Go(1);
    Check("OK closes it", !Boxed() && !p[0].Busy());
    New(10); rich[1] = "+connect 1.2.3.4"; Pause(0); Pick();
    Check("text that is not ours: only invite", Reads(L"Bob is in L.A. Noire. Invite them?", L"Invite", L"Back"));
    New(10); no_invite = true; Pause(0); Pick(); Press(1);
    Check("Steam refuses the invite: said, and the game is open", Reads(L"Steam did not send it. Your game is open, so they can pick Join in this menu.", L"-", L"-", L"OK") && p[0].open);
    New(10); names[1] = "\xE2\x98\x85\xE2\x98\x85"; Pause(0); Pick();
    Check("a name with no letter we can show", Reads(L"A friend is in L.A. Noire. Invite them?", L"Invite", L"Back"));
    New(10); std::string big(300, 'w'); names[1] = big.c_str(); Pause(0); Pick();
    Check("a very long name is cut", Text(1).size() == 32 + wcslen(L" is in L.A. Noire. Invite them?"));
    New(10); p[0].steam = 0; Pause(0); Pick();
    Check("no Steam yet", Reads(L"Steam is not ready.", L"-", L"-", L"OK"));

    New(10); rich[0] = "+secondbadge 3"; Pause(1); Pick(); Press(1); One(1); One(1); Pick();
    Check("the host does not answer: connecting", Reads(L"Connecting to Ann.", L"Stop", L"Back"));
    Press(1); Go(1);
    Check("Stop ends it", !p[1].Busy());
    New(10); One(0, KEY_OPEN); Go(1); Pause(0); Pick(); Click(1); Go(8); Press(1); Go(2);
    Check("the friend came in while the box said Close: the connection is not cut, the new question comes", Paired() && Plays(L"You are playing with Bob. ", L"Next"));
    Press(2); Go(65); Pick();
    Check("after a minute it says how long", Plays(L"You are playing with Bob for 1 minute. ", L"Next"));
    Press(2); frozen[1] = true; Go(12); Pick();
    Check("no answer: said, with the seconds", Boxed() && !Text(1).compare(0, 24, L"No answer from Bob for 1") && Text(2) == L"Leave");
    Press(2); frozen[1] = false; Go(4); One(1, KEY_OPEN); Go(5); Pick();
    Check("the friend left: the menu says who, and what now", Reads(L"Bob left. Your game is open. Waiting for a friend.", L"Close", L"Next"));
    Press(2); Go(125); Pick();
    Check("old news is not told", Reads(L"Your game is open. Waiting for a friend.", L"Close", L"Next"));
    Press(2);
    New(10); rich[0] = "+secondbadge 3"; Pause(1); Pick(); rich[0].clear(); Press(1);
    Check("the host closed it just before Join: said", Reads(L"Their game is not open any more.", L"-", L"-", L"OK") && !p[1].Busy());
    New(10);
    for (int c = 0; c < 2; c++) { who = c; Link l = {&net[c], c ? A : B, 0}; p[c].Direct(c ? GUEST : HOST, l, Ticks(c)); }
    Go(8); Pause(0); Pick();
    Check("with F3 and F4 the menu works too", Paired() && Plays(L"You are playing with Bob. ", L"Next"));
    Press(1); Go(1);
    Check("and Leave ends it", !p[0].both.role);

    New(10); Pause(0); Pick(); Pause(0); int s = shows; Update();
    Check("the menu was closed with our box open: it starts fresh", !Boxed() && shows == s);
    New(10); Pause(0); At(labels[1], 0xD0) = 0; Pick(); Update();
    Check("a box we do not know: nothing is shown, the menu goes on", !Boxed() && shows == s && Says(0, "could not be used"));
    New(10); Pause(0); At(dialog, 0) = 0x778; Pick();
    Check("something else in the box's place: the same", !Boxed() && shows == s);
    New(10); who = 0; At(labels[5], 0xD0) = 0; words.clear();
    slots[0] = (void*)&GameOpening; slots[1] = (void*)&GameFrame; slots[2] = (void*)&SocialClub; AddMenu(Fake(), &p[0]);
    ((int(__attribute__((thiscall))*)(DWORD))slots[0])(D_(menu));
    Check("a tab we cannot write on keeps its name", words[D_(labels[5])] == L"Social Club" && Says(0, "keeps its name"));
    Check("no name and no Steam ID in the log", !Says(0, "Bob") && !Says(1, "Ann") && !Says(0, "7656") && !Says(1, "7656"));
    Check("nothing was called the wrong way", !wrong);
}

static DWORD slide;
static DWORD& G(DWORD va) { return *(DWORD*)(va + slide); }
static void Patch(DWORD va, const void* with, int n) {
    DWORD old;
    VirtualProtect((void*)(va + slide), n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)(va + slide), with, n);
}
static bool pressed_now;
static int __attribute__((thiscall)) KeyDown(void*, int) { return pressed_now; }
static int real_openings;
static int __attribute__((thiscall)) RealOpening(DWORD) { real_openings++; return 0; }

static void TestReal(const wchar_t* exe) {               // the game's own code from the file, with our hook in it. The game is not started
    HMODULE m = LoadLibraryExW(exe, 0, DONT_RESOLVE_DLL_REFERENCES);
    Check("the game's file is mapped", m != 0);
    if (!m) return;
    slide = (DWORD)m - 0x400000;
    MenuGame g;
    Check("everything is where we expect it", FindMenu(slide, &g));
    New(10);
    Pause(0);
    static BYTE app[0x100], small[8][0x1100];
    static wchar_t room[6][100];
    static DWORD keys[1], key[8], key_table[4], text[6][0x20];
    app[0] = 1;
    G(0x1526548) = D_(app); G(0x15269D4) = D_(small[0]); G(0x13F13D4) = D_(input); G(0x13F0F84) = D_(small[1]); G(0x15268C4) = D_(small[2]);
    G(0x152657C) = D_(small[3]); G(0x152650C) = D_(small[4]); G(0x13F0FD4) = D_(small[5]); G(0x13F118C) = D_(small[6]);
    G(0x15264D4) = D_(links_object); G(0x1526684) = D_(screens); G(0x15268D0) = D_(dialog);
    At(screens, 0x7C) = D_(open_list + 16);
    key_table[2] = (DWORD)&KeyDown; key[0] = D_(key_table); key[4] = 1; keys[0] = D_(key);
    At(input, 0x100) = D_(keys); At(input, 0x104) = D_(keys + 1);
    static const BYTE kRet[] = {0xC3}, kFour[] = {0xB8, 4, 0, 0, 0, 0xC2, 4, 0};
    Patch(0xB9D3C0, kRet, 1); Patch(0xB9D460, kRet, 1);    // the sounds
    Patch(0xBCFD40, kFour, sizeof kFour);                  // up and down
    void* move = (void*)&memmove;
    Patch(0x10BD304, &move, 4);
    for (int i = 0; i < 6; i++) { At(labels[i], 0xD0) = D_(text[i]); text[i][0x17] = D_(room[i]); text[i][0x18] = 100 << 16; At(labels[i], 8) = 0x141797C + slide; }
    At(dialog, 0) = 0x12316CC + slide;
    At(dialog, 0x194) = 5;
    void* open_it = (void*)&RealOpening;
    Patch(0x12316CC + 0x30, &open_it, 4);
    Patch(0x12319FC + 0x30, &open_it, 4);
    MenuGame mine = g;
    Check("something else in the menu's table: we leave it alone", !FindMenu(slide, &g));
    Check("the hook goes in", AddMenu(mine, &p[0]) && G(0xBFA2E8) != 0xBF9F76 + slide);
    MenuThread();
    ((int(__attribute__((thiscall))*)(DWORD))G(0x12319FC + 0x30))(D_(menu));
    Check("the game's own function writes the tab's name", !wcscmp(room[5], L"Multiplayer") && (text[5][0x18] & 0xFFFF) == 11);
    typedef int(__attribute__((thiscall)) * Frame_)(DWORD, float, DWORD);
    Frame_ frame = (Frame_)G(0x12319FC + 0x3C);
    At(menu, 0x200) = 4;
    int r = 1;
    for (int i = 0; i < 100; i++) r &= frame(D_(menu), 0.016f, D_(input)) & 255;
    r &= !(frame(D_(menu), 0.016f, 0) & 255);
    Check("the game's own menu code runs through our hook, and its answers come back", r && !Boxed() && At(menu, 0x20C) == 0);
    pressed_now = true; frame(D_(menu), 0.016f, D_(input)); pressed_now = false;
    Check("its confirm key on the tab opens our box, through the game's own function", Boxed() && real_openings >= 1 && open_list[1] == D_(dialog) && At(dialog, 0xB0) == 1);
    Check("with our words in the game's own text", !wcscmp(room[1], L"Bob is in L.A. Noire. Invite them?") && !wcscmp(room[2], L"Invite") && !wcscmp(room[3], L"Back"));
    Check("the menu itself did not go anywhere", At(menu, 0x20C) == 0 && At(menu, 0x200) == 4);
    At(dialog, 0xB0) = 3; At(dialog, 0x20C) = 1; frame(D_(menu), 0.016f, 0);
    At(screens, 0x78) -= 4; frame(D_(menu), 0.016f, D_(input));
    Check("Invite works from there", invited[0] == B && Boxed());
    At(menu, 0x200) = 5; At(screens, 0x78) -= 4; frame(D_(menu), 0.016f, D_(input));
    pressed_now = true; frame(D_(menu), 0.016f, D_(input)); pressed_now = false;
    Check("the other tabs do what they always did", At(menu, 0x20C) == 1 && !Boxed());
}

int wmain(int n, wchar_t** a) {
    srand(7);
    t_now = 0xFFFF0000;
    t_strict = true;
    step = PartyStep;
    FriendsTable();
    TestMade();
    if (n > 1) TestReal(a[1]);
    else printf("     give the path of LANoire.exe for the rest\n");
    printf("%d failed\n", bad);
    return bad;
}
