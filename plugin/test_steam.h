// A made-up Steam between two made-up PCs, for the tests. Nothing goes on a network.
#pragma once
#include "link.h"
#include <stdlib.h>
#include <string.h>
#include <deque>
#include <string>

static const SteamId A = 0x0110000100001234ull, B = 0x0110000100005678ull, C = 0x0110000100009999ull;
static DWORD t_now;
static int t_delay = 40, t_jitter, t_loss, t_error, t_accepts;
static bool t_up = true;
static bool t_strict, t_let[2];     // strict: nothing arrives before you let the other in, or write to them yourself
static int t_knocks[2], t_sends[2];
struct Letter { DWORD at; SteamId from; std::string text; };
static std::deque<Letter> box[2];

// The same shape as Steam's object: same order of methods, same way of calling.
struct Net {
    int me;
    virtual bool __thiscall SendP(SteamId to, const void* d, DWORD n, int type, int ch) {
        if (to != (me ? A : B) || n > 1200 || ch != 7) return false;
        t_sends[me]++;
        t_let[me] = true;
        if (t_strict && !t_let[!me]) t_knocks[!me]++;
        if (type == 1 && !t_up) return true;                    // thrown away
        if (t_up && t_loss && rand() % 1000 < t_loss) return true;
        if (t_up) box[!me].push_back({t_now + t_delay + (t_jitter ? rand() % t_jitter : 0), me ? B : A, std::string((const char*)d, n)});
        return true;
    }
    int Find() { if (t_strict && !t_let[me]) return -1; for (size_t i = 0; i < box[me].size(); i++) if ((int)(t_now - box[me][i].at) >= 0) return (int)i; return -1; }
    virtual bool __thiscall Any(DWORD* n, int ch) { int i = Find(); if (i < 0 || ch != 7) return false; *n = (DWORD)box[me][i].text.size(); return true; }
    virtual bool __thiscall Read(void* to, DWORD room, DWORD* n, SteamId* from, int) {
        int i = Find(); if (i < 0) return false;
        Letter l = box[me][i]; box[me].erase(box[me].begin() + i);
        *n = l.text.size() < room ? (DWORD)l.text.size() : room;
        memcpy(to, l.text.data(), *n); *from = l.from; return true;
    }
    virtual bool __thiscall Accept(SteamId w) { t_accepts++; if (w == (me ? A : B)) t_let[me] = true; return true; }
    virtual bool __thiscall CloseP(SteamId) { closed++; if (t_strict) { t_let[me] = false; box[me].clear(); } return true; }
    virtual bool __thiscall CloseCh(SteamId, int) { return false; }
    virtual bool __thiscall State(SteamId, BYTE* s) { memset(s, 0, 20); s[0] = t_up && (!t_strict || (t_let[0] && t_let[1])); s[2] = (BYTE)t_error; s[3] = 1; return true; }
    int closed;
};
static Net net[2];
