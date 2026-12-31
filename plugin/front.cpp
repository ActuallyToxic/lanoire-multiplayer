#include "front.h"
#include "place.h"
#include "watch.h"
#include <string.h>

static const DWORD kFullscreen = 0x10, kHandle = 0x14, kOver = 0x1C, kRuns = 0x20;
static const UINT kSettle = WM_APP + 0x5B;
static const UINT_PTR kTimer = 0x5B1D;
static const BYTE kGiven = 2;

static Front g;
static HWND g_window;
static WNDPROC g_old;
static void (*g_steam)();
static bool g_front = true, g_connected, g_always, g_guarded, g_serving;
static const char* g_say;
static BOOL(WINAPI* g_blit)(HDC, int, int, int, int, HDC, int, int, DWORD);
static BOOL(WINAPI* g_clip)(const RECT*);
static BOOL(WINAPI* g_place)(int, int);
static HWND(WINAPI* g_capture)(HWND);
extern "C" { DWORD fr_answer; BYTE fr_was_full; void FrWindowed(); }

__asm__(".intel_syntax noprefix\n"
        ".globl _FrWindowed\n_FrWindowed:\n"
        "push dword ptr [esp+4]\n call dword ptr [_fr_answer]\n"
        "mov ecx, [esp+4]\n cmp byte ptr [ecx], 0\n je 1f\n"
        "mov byte ptr [ecx], 0\n mov byte ptr [_fr_was_full], 1\n"
        "1: ret 4\n"
        ".att_syntax prefix\n");

static BYTE* Game() { return (BYTE*)Read(g.focus.window_ptr); }

static BOOL WINAPI Blit(HDC to, int x, int y, int w, int h, HDC from, int a, int b, DWORD how) {
    if (how == BLACKNESS && (DWORD)__builtin_return_address(0) == g.black) return TRUE;
    return g_blit(to, x, y, w, h, from, a, b, how);
}
static BOOL WINAPI Clip(const RECT* r) { return r && !g_front ? TRUE : g_clip(r); }
static BOOL WINAPI PutMouse(int x, int y) { return g_front ? g_place(x, y) : TRUE; }
static HWND WINAPI Capture(HWND w) { return g_front ? g_capture(w) : 0; }

static void Settle() {
    BYTE* w = Game();
    if (!w || w[kOver] || w[kFullscreen]) return;
    bool run = g_front || g_connected || g_always;
    if ((w[kRuns] != 0) != run) {
        volatile BYTE* option = (volatile BYTE*)g.focus.option;
        *option &= (BYTE)~kGiven;
        ((void(__stdcall*)(DWORD, DWORD))g.told)((DWORD)w, run);
        *option |= kGiven;
        g_say = run ? "The game goes on" : "The game waits while you are out of its window. Steam invites still work";
    }
    if (run) KillTimer(g_window, kTimer);
    else SetTimer(g_window, kTimer, 30, 0);
}

static __attribute__((force_align_arg_pointer)) LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ACTIVATEAPP) {
        g_front = w != 0;
        LRESULT r = CallWindowProcA(g_old, h, m, w, l);
        Settle();
        return r;
    }
    if (m == kSettle) {
        Settle();
        return 0;
    }
    if (m == WM_TIMER && w == kTimer) {
        BYTE* game = Game();
        if (game && !game[kRuns] && !game[kOver] && !g_serving) {
            g_serving = true;
            g_steam();
            g_serving = false;
        }
        return 0;
    }
    if (m == WM_SYSCOMMAND && (w & 0xFFF0) == SC_KEYMENU) return 0;
    return CallWindowProcA(g_old, h, m, w, l);
}

static bool Calls(DWORD at, DWORD slot) {
    const BYTE* c = (const BYTE*)at;
    return c[0] == 0xFF && c[1] == 0x15 && !memcmp(c + 2, &slot, 4);
}
bool FindFront(DWORD slide, Front* f) {
    static const BYTE kTold[7] = {0x51, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x10};
    static const BYTE kAsks[5] = {0xE8, 0xD7, 0xEC, 0x08, 0x00};
    memset(f, 0, sizeof *f);
    if (!FindFocus(slide, &f->focus) || memcmp((void*)(0x9F1B20 + slide), kTold, sizeof kTold)) return false;
    f->told = 0x9F1B20 + slide;
    f->black = 0x9F1B52 + slide;
    if (!memcmp((void*)(0x9EA094 + slide), kAsks, sizeof kAsks)) f->asks = 0x9EA094 + slide;
    f->answer = 0xA78D70 + slide;
    if (Calls(0x9F1B4C + slide, 0x10BD014 + slide)) f->blit = (void**)(0x10BD014 + slide);
    if (Calls(0x9F1F5B + slide, 0x10BD3E8 + slide)) f->clip = (void**)(0x10BD3E8 + slide);
    if (Calls(0x9F1D48 + slide, 0x10BD3D4 + slide)) f->place = (void**)(0x10BD3D4 + slide);
    if (Calls(0x9F1F50 + slide, 0x10BD420 + slide)) f->capture = (void**)(0x10BD420 + slide);
    return true;
}

bool StayWindowed(const Front& f) {
    if (!f.asks || Read(f.focus.window_ptr)) return false;
    DWORD old, rel = (DWORD)FrWindowed - (f.asks + 5);
    fr_answer = f.answer;
    if (!VirtualProtect((void*)(f.asks + 1), 4, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy((void*)(f.asks + 1), &rel, 4);
    VirtualProtect((void*)(f.asks + 1), 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void*)f.asks, 5);
    return true;
}

template <class T> static void Take(void** slot, T* old, T mine) {
    if (!slot) return;
    *old = (T)*slot;
    SwapOne(slot, (void*)mine);
}
void GuardFront(const Front& f, void (*steam)()) {
    g = f;
    g_steam = steam;
    volatile BYTE* option = (volatile BYTE*)f.focus.option;
    g_always = *option & kGiven;
    *option |= kGiven;
    Take(f.blit, &g_blit, Blit);
    Take(f.clip, &g_clip, Clip);
    Take(f.place, &g_place, PutMouse);
    Take(f.capture, &g_capture, Capture);
    g_guarded = true;
}

static void Fill(HWND h) {
    MONITORINFO m = {sizeof m, {}, {}, 0};
    if (!GetMonitorInfoA(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &m)) return;
    SetWindowLongA(h, GWL_STYLE, GetWindowLongA(h, GWL_STYLE) & ~WS_OVERLAPPEDWINDOW);
    SetWindowPos(h, 0, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

const char* KeepFront(bool connected, bool front, DWORD now) {
    static bool was_away;
    static DWORD since;
    if (!g_guarded) return 0;
    BYTE* w = Game();
    HWND h = w ? *(HWND*)(w + kHandle) : 0;
    if (h && h != g_window && GetWindowThreadProcessId(h, 0) == GetCurrentThreadId()) {
        WNDPROC old = (WNDPROC)SetWindowLongA(h, GWL_WNDPROC, (LONG)Proc);
        if (old) {
            g_old = old;
            g_window = h;
            g_front = front;
            since = 0;
            if (fr_was_full) Fill(h);
            PostMessageA(h, kSettle, 0, 0);
            g_say = w[kFullscreen] ? "Fullscreen is on, so the game still stops when you leave it. Set Fullscreen:NO in settings.ini"
                    : fr_was_full  ? "Fullscreen is on in settings.ini. The game runs in a window without a border instead, so you can leave it at any time"
                    : g.blit && g.clip && g.place && g.capture ? "Alt-tab is safe: no black picture, no trapped mouse, Steam is always answered"
                                                               : "Alt-tab is only partly safe: something else changed the game's window code";
        }
    }
    if (!g_window) return 0;
    if (!front || was_away) LetGoOfKeys(g.focus, !front);
    was_away = !front;
    if (connected != g_connected) {
        g_connected = connected;
        PostMessageA(g_window, kSettle, 0, 0);
        if (connected && !w[kFullscreen]) g_say = "The game keeps running when you leave its window";
    }
    if (front == g_front) since = 0;
    else if (!since) since = now | 1;
    else if (now - since >= 500) {
        since = 0;
        PostMessageA(g_window, WM_ACTIVATEAPP, front, 0);
    }
    const char* say = g_say;
    g_say = 0;
    return say;
}
