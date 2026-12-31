#include "menu.h"
#include "status.h"
#include "support.h"
#include "watch.h"
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static const wchar_t kTitle[] = L"Multiplayer";
static const DWORD kTitleAt = 0xE0, kTextAt = 0x104, kYesAt = 0x128, kNoAt = 0x14C, kOkAt = 0x170;
static const DWORD kTab = 0x170, kBoxSize = 0x218, kBack = 0x150;
enum { ASK = 0, SAY = 4 };

static Page& Add(Page* out, int* n, const wchar_t* yes, int act, SteamId who) {
    Page& p = out[(*n)++];
    p = {};
    p.yes = yes;
    p.act = act;
    p.who = who;
    return p;
}
#define SAYS(page, ...) _snwprintf((page).text, 159, __VA_ARGS__)

int MenuPages(const Party& p, Page* out) {
    int n = 0;
    Stage stage = p.Now();
    wchar_t name[kNameSize] = L"your friend";
    if (p.steam && p.Friend()) NameOfPal(*p.steam, p.Friend(), name);
    if (stage == PLAYING) {
        const Hello& h = p.both.hello;
        DWORD quiet = QuietFor(p, p.time), minutes = (p.time - h.since) / 60000;
        Page& a = Add(out, &n, L"Leave", ACT_END, 0);
        if (quiet >= 5000) SAYS(a, L"No answer from %ls for %lu seconds. It goes on by itself when they are back.", name, quiet / 1000);
        else if (!h.ping) SAYS(a, L"You are playing with %ls.", name);
        else if (minutes) SAYS(a, L"You are playing with %ls for %lu %ls. The connection is %ls, %lu ms.", name, minutes, minutes == 1 ? L"minute" : L"minutes", h.ping > 250 ? L"slow" : L"good", h.ping);
        else SAYS(a, L"You are playing with %ls. The connection is %ls, %lu ms.", name, h.ping > 250 ? L"slow" : L"good", h.ping);
        SAYS(Add(out, &n, L"Swap", ACT_LOOKS, 0), L"Swap the looks of the two officers?");
        return n;
    }
    if (stage == JOINING) {
        SAYS(Add(out, &n, L"Stop", ACT_END, 0), L"Connecting to %ls.", name);
        return n;
    }
    if (!p.steam) {
        SAYS(Add(out, &n, 0, ACT_NONE, 0), L"Steam is not ready.");
        return n;
    }
    if (stage == WAITING) SAYS(Add(out, &n, L"Close", ACT_END, 0), L"Your game is open. Waiting for a friend.");
    Pal pals[kPages - 2];
    int count = FindPals(*p.steam, pals, kPages - 2);
    for (int open = 1; open >= 0; open--)
        for (int i = 0; i < count; i++) {
            const Pal& a = pals[i];
            if (!!a.version != !!open) continue;
            if (!a.version) SAYS(Add(out, &n, L"Invite", ACT_INVITE, a.who), L"%ls is in L.A. Noire. Invite them?", a.name);
            else if (a.version == kJoinVersion) SAYS(Add(out, &n, L"Join", ACT_JOIN, a.who), L"%ls has an open game. Join them?", a.name);
            else SAYS(Add(out, &n, 0, ACT_NONE, 0), L"%ls has another version of The Two Ladders. You both need the same one.", a.name);
        }
    if (!n) SAYS(Add(out, &n, L"Open", ACT_OPEN, 0), L"No Steam friend is in L.A. Noire right now. Open your game, so one can join later?");
    wchar_t news[64], all[160];
    int what = NewsText(p, p.time, 120000, news, 64);
    if (what && what != NEWS_VERSION && wcslen(news) + wcslen(out[0].text) < 150) {
        _snwprintf(all, 159, L"%ls. %ls", news, out[0].text);
        all[159] = 0;
        wcscpy(out[0].text, all);
    }
    return n;
}

typedef int(__attribute__((thiscall)) * OpeningFn)(DWORD);
typedef int(__attribute__((thiscall)) * FrameFn)(DWORD, float, DWORD);
typedef void(__attribute__((thiscall)) * WordsFn)(DWORD, const void*, int);
struct Words { const wchar_t* at; WORD size, room; };

static MenuGame g;
static Party* g_party;
static OpeningFn g_opening;
static FrameFn g_frame;
static DWORD g_thread;
static Page g_pages[kPages];
static int g_count, g_at;
static Stage g_stage;
static bool g_ours, g_closing, g_back, g_named;
extern "C" {
volatile BYTE g_picked;
DWORD g_after_pick;
void PickStub();
}
__asm__(".intel_syntax noprefix\n.globl _PickStub\n_PickStub:\n"
        "mov byte ptr [_g_picked], 1\n"
        "jmp dword ptr [_g_after_pick]\n"
        ".att_syntax prefix\n");

static DWORD Label(DWORD at) {
    WORD n = (WORD)Read(at);
    DWORD all = Read(Read(g.links_ptr) + 8), it = n == 0xFFFF || !all ? 0 : Read(all + n * 8 + 4);
    if (!it || !Read(it + 0xD0)) return 0;
    int i = 0;
    for (DWORD t = Read(it + 8); t && i < 16; t = Read(t + 0x10), i++)
        if (t == g.label_type) return it;
    return 0;
}
static void Write(DWORD label, const wchar_t* text) {
    Words w = {text, (WORD)wcslen(text), (WORD)(wcslen(text) + 1)};
    ((WordsFn)g.words)(label, &w, 0);
}
static void Seen(DWORD label, bool yes) { *(BYTE*)(label + 0x88) = yes; }
static bool Listed(DWORD screens, DWORD box) {
    DWORD at = Read(screens + 0x74), end = Read(screens + 0x78);
    for (int i = 0; at < end && i < 64; at += 4, i++)
        if (Read(at) == box) return true;
    return false;
}
static bool Pressed(DWORD input, DWORD what) {
    int yes = 0;
    __asm__ volatile("pushl %[what]\n\txorl %%ecx, %%ecx\n\tcall *%[fn]" : "=a"(yes) : [what] "r"(input + what), [fn] "r"(g.pressed)
                     : "ecx", "edx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
    return (BYTE)yes;
}
static void Call(DWORD fn, DWORD eax, DWORD ecx, DWORD edi) {
    __asm__ volatile("call *%%edx" : "+a"(eax), "+c"(ecx), "+D"(edi), "+d"(fn) : : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6",
                     "xmm7", "st", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)");
}

static bool Show(DWORD menu) {
    const Page& p = g_pages[g_at];
    DWORD box = Read(g.box_ptr), screens = Read(g.screens_ptr);
    if (!box || !screens || Read(box) != g.box_table || Listed(screens, box)) return false;
    static const DWORD kAll[5] = {kTitleAt, kTextAt, kYesAt, kNoAt, kOkAt};
    DWORD l[5];
    for (int i = 0; i < 5; i++)
        if (!(l[i] = Label(box + kAll[i]))) return false;
    int kind = p.yes ? ASK : SAY;
    const wchar_t* text[5] = {kTitle, p.text, p.yes, g_at + 1 < g_count ? L"Next" : L"Back", L"OK"};
    for (int i = 0; i < 5; i++) {
        bool on = i < 2 || (kind == ASK) == (i < 4);
        if (on) Write(l[i], text[i]);
        Seen(l[i], on);
    }
    for (DWORD at = 0x1DC; at <= 0x1EC; at += 4) *(DWORD*)(box + at) = 0;
    *(DWORD*)(box + 0x1F0) = kind == SAY ? 4 : p.act == ACT_END ? 3 : 2;
    memset((void*)(box + 0x1F4), 1, 4);
    *(DWORD*)(box + 0x1F8) = kind;
    *(DWORD*)(box + 0x20C) = 0xFFFFFFFF;
    Call(g.size, box, menu + kBoxSize, 0);
    Call(g.show, screens, 0, box);
    g_closing = g_back = false;
    return true;
}
static bool Next(DWORD menu, int at) {
    g_at = at;
    g_ours = at < g_count && Show(menu);
    return g_ours;
}
static void Answer(DWORD menu) {
    static const char* const kNames[] = {"nothing", "open the game", "invite a friend", "join a friend", "leave or close", "swap the looks"};
    const Page p = g_pages[g_at];
    Stage stage = g_party->Now();
    int answer = (int)Read(Read(g.box_ptr) + 0x20C);
    if (g_back || answer < 0) { g_ours = false; return; }
    if (!p.yes || answer != 1) { Next(menu, g_at + 1); return; }
    if (p.act != ACT_NONE && stage != g_stage) {
        g_stage = stage;
        g_count = MenuPages(*g_party, g_pages);
        Next(menu, 0);
        return;
    }
    Log("Menu: %s", kNames[p.act]);
    bool done = g_party->Ask(p.act, p.who);
    g_ours = false;
    const wchar_t* say = p.act == ACT_JOIN && !done ? L"Their game is not open any more."
                       : p.act != ACT_INVITE ? 0
                       : done ? L"Invited. They can also pick Join in this menu."
                              : L"Steam did not send it. Your game is open, so they can pick Join in this menu.";
    if (!say) return;
    g_count = 0;
    SAYS(Add(g_pages, &g_count, 0, ACT_NONE, 0), L"%ls", say);
    Next(menu, 0);
}

static int __attribute__((thiscall, force_align_arg_pointer)) Opening(DWORD menu) {
    int r = g_opening(menu);
    g_ours = false;
    g_picked = 0;
    DWORD tab = Label(menu + kTab);
    if (tab) Write(tab, kTitle);
    if (!g_named) Log(tab ? "Pause menu: the Social Club tab says Multiplayer" : "Pause menu: the Social Club tab keeps its name, but it opens Multiplayer");
    g_named = true;
    return r;
}
static int __attribute__((thiscall, force_align_arg_pointer)) Frame(DWORD menu, float dt, DWORD input) {
    if (!g_ours) {
        g_picked = 0;
        int r = g_frame(menu, dt, input);
        if (!g_picked) return r;
        g_picked = 0;
        if (GetCurrentThreadId() != g_thread) { Log("Menu: not on the thread we know, so it stays closed"); return r; }
        g_stage = g_party->Now();
        g_count = MenuPages(*g_party, g_pages);
        if (!Next(menu, 0)) Log("Menu: the game's yes or no box could not be used");
        return r;
    }
    DWORD box = Read(g.box_ptr);
    if (Read(box + 0xB0) == 3 && !g_closing) {
        g_closing = true;
        g_back = Pressed(Read(g.input_ptr), kBack);
    }
    if (!input) return g_frame(menu, dt, 0);
    if (!Listed(Read(g.screens_ptr), box)) Answer(menu);
    return 1;
}

void MenuThread() { g_thread = GetCurrentThreadId(); }
bool FindMenu(DWORD slide, MenuGame* m) {
    *m = {0x15264D4 + slide, 0x1526684 + slide, 0x15268D0 + slide, 0x13F13D4 + slide, 0x141797C + slide, 0x12316CC + slide,
          (void**)(0x1231A2C + slide), (void**)(0x1231A38 + slide), (void**)(0xBFA2E8 + slide),
          0xC6C9B0 + slide, 0xC04730 + slide, 0xC6FBE0 + slide, 0xE19FC0 + slide, 0xBF9F8C + slide};
    static const struct { DWORD at; BYTE is[8]; } kStarts[] = {
        {0xC6C9B0, {0x83, 0xEC, 0x08, 0x56, 0x8B, 0xF0, 0x8B, 0x46}}, {0xC04730, {0x0F, 0xB7, 0x80, 0x94, 0x01, 0x00, 0x00, 0xBA}},
        {0xC6FBE0, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x6A, 0xFF}}, {0xE19FC5, {0x53, 0x0F, 0xB6, 0x5C, 0x08, 0x20, 0x55, 0x8B}},
        {0xBF9F8C, {0x83, 0x6C, 0x24, 0x10, 0x01, 0x0F, 0x85, 0x1D}}, {0xBF9F76, {0x80, 0x7C, 0x24, 0x0F, 0x00, 0x75, 0x0F, 0xA1}}};
    for (const auto& s : kStarts)
        if (memcmp((void*)(s.at + slide), s.is, 8)) return false;
    return (DWORD)*m->opening == 0xBF9800 + slide && (DWORD)*m->frame == 0xBF9B40 + slide && (DWORD)*m->pick == 0xBF9F76 + slide;
}
bool AddMenu(const MenuGame& m, Party* p) {
    g = m;
    g_party = p;
    g_after_pick = m.after_pick;
    g_opening = (OpeningFn)*m.opening;
    g_frame = (FrameFn)*m.frame;
    g_ours = g_named = false;
    return SwapOne(m.opening, (void*)Opening) && SwapOne(m.frame, (void*)Frame) && SwapOne(m.pick, (void*)PickStub);
}
