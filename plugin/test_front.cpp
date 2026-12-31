#include "front.h"
#include "place.h"
#include <stdio.h>
#include <string.h>

static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }

static DWORD slide;
static BYTE game[0x40];
static int black, clipped, freed, moved, caught, let_go, served, stopped, drawn;
static DWORD& G(DWORD at) { return *(DWORD*)(at + slide); }
static void Patch(DWORD at, const void* with, SIZE_T n) {
    DWORD old;
    VirtualProtect((void*)(at + slide), n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void*)(at + slide), with, n);
}
static BOOL WINAPI FBlit(HDC, int, int, int, int, HDC, int, int, DWORD how) { if (how == BLACKNESS) black++; else drawn++; return TRUE; }
static BOOL WINAPI FClip(const RECT* r) { if (r) clipped++; else freed++; return TRUE; }
static BOOL WINAPI FPlace(int, int) { moved++; return TRUE; }
static HWND WINAPI FCapture(HWND) { caught++; return 0; }
static BOOL WINAPI FRelease() { let_go++; return TRUE; }
static HCURSOR WINAPI FCursor(HCURSOR) { return 0; }
static void WINAPI FQuit(int) { stopped++; }
static void Steam() { served++; }
static void Zero() { black = clipped = freed = moved = caught = let_go = served = stopped = drawn = 0; }
static bool Runs() { return game[0x20] != 0; }
static void Pump(DWORD ms) {
    for (DWORD t = GetTickCount(); GetTickCount() - t < ms;) {
        MSG m;
        while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&m);
        Sleep(5);
    }
}
static DWORD now_ = 0xFFFFFF00;
static const char* Keep(bool connected, bool front, DWORD later = 16) {
    const char* say = KeepFront(connected, front, now_ += later);
    Pump(1);
    return say;
}
static HWND Window() {
    WNDCLASSEXA c = {};
    c.cbSize = sizeof c;
    c.lpfnWndProc = (WNDPROC)(0x9F1860 + slide);
    c.hInstance = GetModuleHandleA(0);
    c.lpszClassName = "SecondBadgeTest";
    RegisterClassExA(&c);
    return CreateWindowExA(0, c.lpszClassName, "test", WS_POPUP, 10, 10, 320, 200, 0, 0, c.hInstance, 0);
}
extern "C" { DWORD tf_at; BYTE tf_out; int AskFullscreen(); extern BYTE fr_was_full; }
__asm__(".intel_syntax noprefix\n.globl _AskFullscreen\n_AskFullscreen:\n"
        "push ebx\n mov ebx, esp\n lea eax, [_tf_out]\n push eax\n mov eax, 0x1234\n mov ecx, 0x5678\n call dword ptr [_tf_at]\n"
        "movzx eax, al\n cmp ebx, esp\n je 1f\n mov eax, 99\n1: mov esp, ebx\n pop ebx\n ret\n.att_syntax prefix\n");

int wmain(int n, wchar_t** a) {
    HMODULE m = n > 1 ? LoadLibraryExW(a[1], 0, DONT_RESOLVE_DLL_REFERENCES) : 0;
    Check("the game's file is mapped", m != 0);
    if (!m) return 1;
    slide = (DWORD)m - 0x400000;
    Front f;
    bool found = FindFront(slide, &f);
    Check("everything is where we expect it", found && f.blit && f.clip && f.place && f.capture && f.asks);
    if (!found) return 1;
    HMODULE u = GetModuleHandleA("user32.dll");
    struct { DWORD at; void* to; } k[] = {{0x10BD014, (void*)FBlit}, {0x10BD3E8, (void*)FClip}, {0x10BD3D4, (void*)FPlace}, {0x10BD420, (void*)FCapture},
        {0x10BD3B0, (void*)FRelease}, {0x10BD40C, (void*)FCursor}, {0x10BD41C, (void*)FQuit}, {0x10BD400, (void*)GetProcAddress(u, "DefWindowProcA")},
        {0x10BD3D0, (void*)GetProcAddress(u, "GetDC")}, {0x10BD3B4, (void*)GetProcAddress(u, "GetSystemMetrics")},
        {0x10BD414, (void*)GetProcAddress(u, "GetWindowRect")}, {0x10BD408, (void*)GetProcAddress(u, "ClientToScreen")}};
    for (auto& i : k) Patch(i.at, &i.to, 4);

    static const BYTE kYes[] = {0x8B, 0x54, 0x24, 0x04, 0xC6, 0x02, 0x01, 0xB0, 0x01, 0xC2, 0x04, 0x00}, kNo[] = {0x8B, 0x54, 0x24, 0x04, 0xC6, 0x02, 0x00, 0xB0, 0x01, 0xC2, 0x04, 0x00};
    Patch(0xA78D70, kNo, sizeof kNo);
    DWORD rel = 0;
    Check("the question about fullscreen goes through us", StayWindowed(f));
    memcpy(&rel, (void*)(f.asks + 1), 4);
    tf_at = f.asks + 5 + rel;
    tf_out = 7;
    Check("Fullscreen:NO stays no", AskFullscreen() == 1 && !tf_out && !fr_was_full);
    Patch(0xA78D70, kYes, sizeof kYes);
    tf_out = 7;
    Check("Fullscreen:YES becomes a window", AskFullscreen() == 1 && !tf_out && fr_was_full);
    fr_was_full = 0;
    Front again;
    Check("changed code is not changed twice", FindFront(slide, &again) && !again.asks && !StayWindowed(again));

    *(DWORD*)(game + 0) = 320;
    game[0x1F] = game[0x20] = 1;
    G(0x15269A4) = G(0x13F102C) = (DWORD)game;
    Check("not when the window is there already", !StayWindowed(f));
    HWND h = Window();
    *(HWND*)(game + 0x14) = h;
    Zero();
    SendMessageA(h, WM_ACTIVATEAPP, 0, 0);
    Check("the game's own code, without us: it paints itself black and stops", black == 1 && !Runs());
    SendMessageA(h, WM_ACTIVATEAPP, 1, 0);
    Check("and black again when you come back", black == 2 && Runs() && clipped == 1);

    Check("before it is on: nothing", !Keep(false, true));
    GuardFront(f, Steam);
    const char* say = Keep(false, true);
    Check("on: it says so", say && strstr(say, "Alt-tab is safe") && Runs());

    Zero();
    SendMessageA(h, WM_ACTIVATEAPP, 0, 0);
    Check("alone, you leave: the picture stays, the game waits, the mouse is free", !black && !Runs() && freed == 1 && let_go == 1 && !clipped && !moved);
    Pump(250);
    Check("and Steam is answered all the time", served >= 3);
    say = Keep(false, false);
    Check("the log says it", say && strstr(say, "waits"));
    Zero();
    SendMessageA(h, WM_ACTIVATEAPP, 1, 0);
    Pump(120);
    Check("you come back: it goes on, the mouse is caught again, Steam is left to the game", !black && Runs() && clipped == 1 && caught == 1 && !served);
    Keep(false, true);

    Zero();
    SendMessageA(h, WM_ACTIVATEAPP, 0, 0);
    Keep(false, false);
    bool waited = !Runs();
    say = Keep(true, false);
    Check("a friend joins while you are out: the game wakes up by itself", waited && Runs() && say && strstr(say, "keeps running"));
    served = 0;
    SendMessageA(h, WM_SIZE, 0, 0x00C80140);
    Pump(100);
    Check("the game wants the mouse while you are out: no", !clipped && !moved && !caught && !served && !black);
    SendMessageA(h, WM_ACTIVATEAPP, 1, 0);
    Keep(true, true);
    Check("back with a friend: mouse caught, never stopped", clipped == 1 && Runs() && !black);

    Zero();
    bool ran = true;
    for (int i = 0; i < 200; i++) {
        SendMessageA(h, WM_ACTIVATEAPP, i & 1, 0);
        ran &= Runs();
        Keep(true, i & 1);
        ran &= Runs();
    }
    Check("100 times out and in with a friend: it never stops, never goes black", ran && !black && clipped == 100 && freed == 100);
    SendMessageA(h, WM_ACTIVATEAPP, 0, 0);
    Keep(true, false);
    Keep(false, false);
    Check("the friend goes while you are out: the game waits", !Runs());
    SendMessageA(h, WM_ACTIVATEAPP, 1, 0);
    Keep(false, true);
    Check("and goes on when you are back", Runs());

    Zero();
    Keep(false, false);
    Keep(false, false, 300);
    Check("another window is in front, but nobody told the game: not at once", Runs() && !freed);
    Keep(false, false, 300);
    Check("after half a second it is told", !Runs() && freed == 1);
    Keep(false, true);
    Keep(false, true, 600);
    Check("the same on the way back", Runs() && clipped == 1);

    Check("Alt alone does not open the window's menu, which would stop the game", !SendMessageA(h, WM_SYSCOMMAND, SC_KEYMENU, 0));
    game[0x10] = 1;
    Zero();
    SendMessageA(h, WM_ACTIVATEAPP, 0, 0);
    Check("real fullscreen: the game does what it always did", !Runs());
    SendMessageA(h, WM_ACTIVATEAPP, 1, 0);
    game[0x10] = 0;
    Check("and comes back", Runs());
    Zero();
    game[0x1C] = 1;
    SendMessageA(h, WM_ACTIVATEAPP, 0, 0);
    Pump(80);
    Check("the game is closing: hands off", Runs() && !served && !black);
    game[0x1C] = 0;
    SendMessageA(h, WM_ACTIVATEAPP, 1, 0);

    BYTE was = *(BYTE*)(0x9F1B20 + slide), other = 0x90;
    Patch(0x9F1B20, &other, 1);
    Check("other code: refused", !FindFront(slide, &again));
    Patch(0x9F1B20, &was, 1);
    other = 0x90;
    Patch(0x9F1F50, &other, 1);
    Check("one place is different: the rest still works", FindFront(slide, &again) && !again.capture && again.clip);
    DestroyWindow(h);
    printf("%d failed\n", bad);
    return bad;
}
