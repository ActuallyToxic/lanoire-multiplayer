// Tests the connection and the hello with a made-up Steam between two made-up PCs. Nothing goes on a network.
#include "hello.h"
#include "message.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <deque>
#include <string>
#include <vector>

static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }
static std::string g_log[2];
static int g_who;
static void Log(const char* f, ...) {
    char l[400];
    va_list a;
    va_start(a, f); vsnprintf(l, sizeof l, f, a); va_end(a);
    g_log[g_who] += l; g_log[g_who] += "\n";
}
static bool Says(int w, const char* t) { return g_log[w].find(t) != std::string::npos; }

static const SteamId A = 0x0110000100001234ull, B = 0x0110000100005678ull, C = 0x0110000100009999ull;
static DWORD t_now;
static int t_delay = 40, t_jitter, t_loss, t_error, t_accepts;
static bool t_up = true;
struct Letter { DWORD at; SteamId from; std::string text; };
static std::deque<Letter> box[2];

// The same shape as Steam's object: same order of methods, same way of calling.
struct Net {
    int me;
    virtual bool __thiscall SendP(SteamId to, const void* d, DWORD n, int type, int ch) {
        if (to != (me ? A : B) || n > 1200 || ch != 7) return false;
        if (type == 1 && !t_up) return true;                    // thrown away
        if (t_up && t_loss && rand() % 1000 < t_loss) return true;
        if (t_up) box[!me].push_back({t_now + t_delay + (t_jitter ? rand() % t_jitter : 0), me ? B : A, std::string((const char*)d, n)});
        return true;
    }
    int Find() { for (size_t i = 0; i < box[me].size(); i++) if ((int)(t_now - box[me][i].at) >= 0) return (int)i; return -1; }
    virtual bool __thiscall Any(DWORD* n, int ch) { int i = Find(); if (i < 0 || ch != 7) return false; *n = (DWORD)box[me][i].text.size(); return true; }
    virtual bool __thiscall Read(void* to, DWORD room, DWORD* n, SteamId* from, int) {
        int i = Find(); if (i < 0) return false;
        Letter l = box[me][i]; box[me].erase(box[me].begin() + i);
        *n = l.text.size() < room ? (DWORD)l.text.size() : room;
        memcpy(to, l.text.data(), *n); *from = l.from; return true;
    }
    virtual bool __thiscall Accept(SteamId) { t_accepts++; return true; }
    virtual bool __thiscall CloseP(SteamId) { closed++; return true; }
    virtual bool __thiscall CloseCh(SteamId, int) { return false; }
    virtual bool __thiscall State(SteamId, BYTE* s) { memset(s, 0, 20); s[0] = t_up; s[2] = (BYTE)t_error; s[3] = 1; return true; }
    int closed;
};
struct User {
    virtual int __thiscall H() { return 1; }
    virtual bool __thiscall On() { return true; }
    virtual SteamId* __thiscall Id(SteamId* r) { *r = A; return r; }
};
static Net net[2];
static Hello h[2];
static void Fresh() {
    for (int i = 0; i < 2; i++) { net[i].me = i; net[i].closed = 0; box[i].clear(); g_log[i].clear(); }
    t_delay = 40; t_jitter = t_loss = t_error = 0; t_up = true;
}
static void Begin(int i) { g_who = i; Link l = {&net[i], i ? A : B, 0}; h[i].Start(l, t_now + i * 77777, Log); }
static void Go(int ms) {   // the two clocks are far apart, and the frames do not line up
    for (int e = ms / 16; e-- > 0;) { t_now += 16; for (int i = 0; i < 2; i++) { g_who = i; h[i].Frame(t_now + i * 77777); } }
}
static void End() { for (int i = 0; i < 2; i++) { g_who = i; h[i].Stop(t_now + i * 77777); } }

int main() {
    srand(3);
    User u; User* volatile up = &u;
    Check("own ID is read the way the game's compiler returns it", MyId(up) == A && MyId(0) == 0);
    Check("an ID is found in a text file", IdIn("Put it here: 17 digits, starts with 7656.\r\n\r\n76561202255233008\r\n") == 76561202255233008ull);
    Check("things that are not an ID are refused", !IdIn("") && !IdIn("7656") && !IdIn("765612022552330081") && !IdIn("12345678901234567") && !IdIn("abc"));
    BYTE b[1200]; Hi x = {1, 2, 3, 4, 5}, y;
    PackHi(x, b);
    bool ok = UnpackHi(b, kHiSize, &y) && !memcmp(&x, &y, sizeof x) && !UnpackHi(b, 27, &y) && !UnpackHi(b, 29, &y);
    for (int i = 0; i < 8; i++) { b[i] ^= 1; ok &= !UnpackHi(b, kHiSize, &y); b[i] ^= 1; }
    Body body; ok &= !Unpack(b, kHiSize, &body);
    Check("hello message: in as out, anything else is refused", ok);

    t_now = 0xFFFE0000;   // the clock wraps to 0 on the way
    Fresh(); Begin(0); Go(5000);
    Check("alone: keeps trying, nothing breaks", h[0].on && !h[0].heard);
    Begin(1); Go(303000);
    printf("     lost %.2f%% and %.2f%%, there and back %.0f ms\n", h[0].Lost(), h[1].Lost(), h[0].trip_sum / h[0].trips);
    Check("good line: all arrive, the time there and back is right", h[0].Lost() == 0 && h[1].Lost() == 0 && fabs(h[0].trip_sum / h[0].trips - 88) < 16);
    End();
    Check("5 minutes: both say PASS, and close the connection", Says(0, "RESULT: PASS") && Says(1, "RESULT: PASS") && net[0].closed == 1 && net[1].closed == 1);
    Check("no ID ends up in the log", !Says(0, "7656") && !Says(1, "7656"));

    Fresh(); t_loss = 10; t_jitter = 120; Begin(0); Begin(1); Go(310000);
    printf("     lost %.2f%% and %.2f%%, uneven and out of order\n", h[0].Lost(), h[1].Lost());
    ok = fabs(h[0].Lost() - 1) < 0.6 && fabs(h[1].Lost() - 1) < 0.6; End();
    Check("1% lost and out of order: counted right, still a pass", ok && Says(0, "RESULT: PASS"));
    Fresh(); t_loss = 50; Begin(0); Begin(1); Go(310000); End();
    Check("5% lost: not passed", Says(0, "RESULT: NOT PASSED") && Says(1, "RESULT: NOT PASSED"));
    Fresh(); Begin(0); Begin(1); Go(60000); End();
    Check("one minute: not finished", Says(0, "RESULT: NOT FINISHED"));
    Fresh(); t_up = false; t_error = 1; Begin(0); Begin(1); Go(30000);
    ok = !h[0].heard && Says(0, "not running the game") && h[0].count < 40; t_up = true; t_error = 0; Go(10000);
    Check("not connected: few messages, the reason is said, then it starts by itself", ok && h[0].heard && h[0].Lost() < 2 && Says(0, "through Valve's servers"));
    h[1].on = false; Go(8000); Begin(1); Go(10000);
    Check("a restart of the friend is noticed and counted fresh", h[0].restarts == 1 && h[0].Lost() == 0 && Says(0, "started again"));
    End();

    Fresh(); Begin(0);
    PackHi(x, b);
    for (int i = 0; i < 500; i++) box[0].push_back({t_now, C, std::string((char*)b, kHiSize)});
    Go(1000);
    Check("strangers are thrown away and never accepted", !h[0].heard && h[0].link.strangers == 500 && !t_accepts);
    for (int i = 0; i < 300; i++) { std::string r(rand() % 1200 + 1, 0); for (char& c : r) c = (char)rand(); box[0].push_back({t_now, B, r}); }
    box[0].push_back({t_now, B, std::string(5000, 'x')});
    Go(1000);
    Check("rubbish from the friend, also far too long: thrown away", !h[0].heard && h[0].bad >= 300);
    Link none = {0, B, 0}, wrong = {&net[0], 5, 0};
    Check("no Steam or a wrong ID: nothing is sent", !Send(none, b, 28, true) && !Send(wrong, b, 28, true) && !Send(h[0].link, b, 1201, true) && !Receive(&none, b, 1200));
    volatile DWORD guard = 0x12345678; bool same = true;
    for (int i = 0; i < 100000; i++) { same &= StateOf(h[0].link).open; Receive(&h[0].link, b, 1200); }
    Check("100000 calls: the stack stays level", same && guard == 0x12345678);
    printf("%d failed\n", bad);
    return bad;
}
