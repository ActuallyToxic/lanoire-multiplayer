#include "puppet.h"
#include "place.h"
#include "support.h"
#include "walk.h"
#include <math.h>
#include <string.h>

// These take values in registers, so they need small stubs.
//   set:       eax = 4 numbers on a 16-byte boundary, the person on the stack, the function removes it
//   find_jump: eax = which kinds, ecx = direction, 2 values on the stack, the caller removes them
//   climb:     eax = the end of the ladder, 5 values on the stack, the function removes them
//   change:    esi = the person, 2 values on the stack, the function removes them
extern "C" void __cdecl CallSet(DWORD fn, DWORD who, const float* spot);
extern "C" DWORD __cdecl CallFindJump(DWORD fn, DWORD kinds, const float* way, const float* spot, DWORD filter);
extern "C" void __cdecl CallClimb(DWORD fn, DWORD end, const DWORD* five);
extern "C" void __cdecl CallChange(DWORD fn, DWORD who, DWORD state);
extern "C" void __cdecl CallLimp(DWORD fn, DWORD fall);
extern "C" void __cdecl CallNudge(DWORD fn, DWORD who, const float* spot);
extern "C" void __cdecl CallFace(DWORD fn, DWORD mover, const float* way);
__asm__(".intel_syntax noprefix\n"
        ".globl _CallSet\n_CallSet:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push dword ptr [ebp+12]\n mov eax, [ebp+16]\n mov ecx, [ebp+8]\n call ecx\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallFindJump\n_CallFindJump:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push dword ptr [ebp+24]\n push dword ptr [ebp+20]\n mov ecx, [ebp+16]\n mov eax, [ebp+12]\n mov edx, [ebp+8]\n call edx\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallClimb\n_CallClimb:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "mov edx, [ebp+16]\n mov ecx, 5\n"
        "2: push dword ptr [edx+ecx*4-4]\n dec ecx\n jnz 2b\n"
        "mov eax, [ebp+12]\n mov ecx, [ebp+8]\n call ecx\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallChange\n_CallChange:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push 0\n push dword ptr [ebp+16]\n mov esi, [ebp+12]\n mov eax, [ebp+8]\n call eax\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallLimp\n_CallLimp:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "mov eax, [ebp+12]\n mov ecx, [ebp+8]\n call ecx\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallNudge\n_CallNudge:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push 0\n push 1\n push dword ptr [ebp+12]\n mov eax, [ebp+16]\n mov ecx, [ebp+8]\n call ecx\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallFace\n_CallFace:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push dword ptr [ebp+16]\n mov esi, [ebp+12]\n mov eax, [ebp+8]\n call eax\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".att_syntax prefix\n");

static const DWORD kState = 0x18C, kSpot = 0x1D0, kWantJump = 0x6FC, kFilter = 0xC20, kPath = 0xFE0, kClimb = 0x16D0, kOnFoot = 0x1A60, kFall = 0x1860, kDead = 0x1830, kActing = 0x1B18, kRows = 0x1A0, kHealth = 0x9E0, kMover = 0xE40, kFree = 0xB78, kUses = 0xB80, kGait = 0xB90, kWay = 0xBB0, kActor = 0xC8;

bool FindMoves(DWORD slide, Moves* m) {
    // 0xA1A710 is not called. That it is there shows that the list of ladders looks the way NearestEnd reads it.
    static const struct { DWORD at; BYTE b[12]; } k[11] = {
        {0x542240, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x14, 0x53, 0x8B, 0x5D}},
        {0xC32180, {0x51, 0xD9, 0x05, 0x38, 0xFF, 0x0D, 0x01, 0x0F, 0x57, 0xC0, 0x8B, 0x54}},
        {0x5CC0A0, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68, 0xE1, 0xC6, 0x06}},
        {0xA1A710, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x81, 0xEC, 0x84, 0x00, 0x00, 0x00}},
        {0x685830, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5D}},
        {0x5A7D40, {0x80, 0x7C, 0x24, 0x14, 0x00, 0x53, 0x8A, 0x5C, 0x24, 0x10, 0x55, 0x8B}},
        {0x540960, {0x83, 0xEC, 0x08, 0x53, 0x8A, 0x9E, 0x70, 0x1D, 0x00, 0x00, 0x55, 0x57}},
        {0x540310, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x64, 0x53, 0x8B, 0x5D}},
        {0x5BCBC0, {0x51, 0x0F, 0x57, 0xC0, 0x05, 0xA0, 0xE7, 0xFF, 0xFF, 0x0F, 0x2F, 0x80}},
        {0x542190, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x14, 0x80, 0x7D, 0x10}},
        {0x6000F0, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x1C, 0x8B, 0x45, 0x08}}};
    memset(m, 0, sizeof *m);
    for (const auto& f : k) {
        BYTE now[12], want[12];
        SIZE_T n = 0;
        memcpy(want, f.b, 12);
        if (f.at == 0xC32180) { DWORD a; memcpy(&a, want + 3, 4); a += slide; memcpy(want + 3, &a, 4); }             // these hold an address the loader changed
        if (f.at == 0x5CC0A0) { DWORD a = 0x106C6E1 + slide; memcpy(want + 9, &a, 3); }
        if (!ReadProcessMemory(GetCurrentProcess(), (void*)(f.at + slide), now, 12, &n) || n != 12 || memcmp(now, want, 12)) return false;
    }
    // The game's own look at a path is scrambled in the file, so its code is written down here: it has to give the number at path + 0xEC.
    BYTE c[24];
    SIZE_T n = 0;
    if (ReadProcessMemory(GetCurrentProcess(), (void*)(0x405D40 + slide), c, 24, &n) && n == 24) {
        char hex[24 * 3 + 1];
        for (int i = 0; i < 24; i++) wsprintfA(hex + 3 * i, "%02x ", c[i]);
        Log("path check: %s", hex);
    }
    *m = {0x542240 + slide, 0xC32180 + slide, 0x5CC0A0 + slide, 0x15265D8 + slide, 0x685830 + slide, 0x5A7D40 + slide, 0x540960 + slide, 0x540310 + slide, 0x5BCBC0 + slide, 0x542190 + slide, 0x6000F0 + slide, 0};
    BYTE s[12] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68}, is[12];
    DWORD a = 0x106C718 + slide;
    memcpy(s + 9, &a, 3);
    if (ReadProcessMemory(GetCurrentProcess(), (void*)(0x4FBAE0 + slide), is, 12, &n) && n == 12 && !memcmp(is, s, 12)) m->steps = 0x4FBAE0 + slide;
    else Log("The game's own steps look different, so the partner walks by orders");
    return true;
}
void SetSpot(const Moves& m, DWORD who, const float* p) {
    alignas(16) float to[4] = {p[0], p[1], p[2], *(float*)(who + kSpot + 12)};
    CallSet(m.set, who, to);
}
void Nudge(const Moves& m, DWORD who, const float* p) {
    alignas(16) float to[4] = {p[0], p[1], p[2], *(float*)(who + kSpot + 12)};
    CallNudge(m.nudge, who, to);
}
void FaceWay(const Moves& m, DWORD who, const float* face) {
    alignas(16) float way[4] = {face[0], 0, face[1], 0};
    CallFace(m.face, who + kMover, way);
}
bool InJump(DWORD who) { return Read(who + kState) == who + kOnFoot && (BYTE)Read(who + kOnFoot + 0x1C) == 1; }

bool Down(DWORD who) { DWORD st = Read(who + kState) - who; return st == kFall || st == kDead; }
bool KnockDown(const Moves& m, DWORD who) {
    typedef BYTE(__cdecl * Fn)(DWORD, DWORD);
    return m.fall && Read(who + kState) == who + kOnFoot && !InJump(who) && ((Fn)m.fall)(who, 0);
}
void StayDown(const Moves& m, DWORD who) {
    if (!m.limp || Read(who + kState) != who + kFall) return;
    float *health = (float*)(who + kHealth), was = *health;
    *health = 0;
    CallLimp(m.limp, who + kFall);
    *health = was;
}
void GetUp(const Moves& m, DWORD who) {
    if (m.change && Down(who)) CallChange(m.change, who, Read(who + kOnFoot + 4));
}
bool Acting(DWORD who) { return Read(who + kState) == who + kActing; }
void StopActing(const Moves& m, DWORD who) {
    if (!m.change || !Acting(who)) return;
    CallChange(m.change, who, 0);
    CallChange(m.change, who, Read(who + kOnFoot + 4));
}
static const int kTable = 16, kLed = 40;
static DWORD g_table[kTable + 1], g_steps, g_real;
static struct Led { DWORD who; int gait, left; float way[2], ratio; } g_led[kLed];
static Led* LedOf(DWORD who) {
    for (Led& l : g_led) if (l.who == who) return &l;
    return 0;
}
static void __attribute__((thiscall)) Steps(DWORD self, DWORD who, const float* dt) {
    Led* l = who ? LedOf(who) : 0;
    if (l && l->left > 0) {
        l->left--;
        *(int*)(who + kGait) = l->gait;
        *(float*)(who + kGait + 8) = 0;
        if (!(Read(who + kGait + 0x30) >> 16 & 2)) {
            float* w = (float*)(who + kWay);
            w[0] = l->way[0]; w[1] = 0; w[2] = l->way[1];
        }
        if (DWORD actor = Read(who + kActor)) *(float*)(actor + 0xF4) = l->ratio;
    }
    typedef void(__attribute__((thiscall)) * Fn)(DWORD, DWORD, const float*);
    ((Fn)g_steps)(self, who, dt);
}
const char* Lead(const Moves& m, DWORD who, int gait, const float* way, float ratio) {
    if (!m.steps) return "the game's own steps were not found";
    if (Read(who + kUses) != who + kFree) return "he is on a planned path";
    Led* l = LedOf(who);
    if (!l && !(l = LedOf(0))) return "too many people are led already";
    DWORD ours = (DWORD)(g_table + 1), t = Read(who + kFree);
    if (t != ours) {
        if (!t || Read(t + 8) != m.steps || (g_real && t != g_real)) return "his way of walking looks different";
        if (!g_real) {
            memcpy(g_table, (void*)(t - 4), sizeof g_table);
            g_steps = m.steps;
            g_real = t;
            g_table[3] = (DWORD)&Steps;
        }
        *(DWORD*)(who + kFree) = ours;
    }
    *l = {who, gait, 60, {way[0], way[1]}, ratio};
    return 0;
}
void Unlead(DWORD who) {
    Led* l = who ? LedOf(who) : 0;
    if (!l) return;
    if (l->left > 0 && Read(who + kFree) == (DWORD)(g_table + 1))
        if (DWORD actor = Read(who + kActor)) *(float*)(actor + 0xF4) = 1;
    *l = {};
}
void Unhook(DWORD who) {
    Unlead(who);
    if (g_real && Read(who + kFree) == (DWORD)(g_table + 1)) *(DWORD*)(who + kFree) = g_real;
}
int GaitNow(DWORD who) { return (int)Read(who + kGait + 4); }
float LooksOff(DWORD who, const float* face) {
    const float* m = (const float*)(who + kRows);
    float a = atan2f(face[0], face[1]) - atan2f(m[8], m[10]);
    return atan2f(sinf(a), cosf(a));
}
float TurnTo(DWORD who, const float* face, DWORD ms) {
    float *m = (float*)(who + kRows), a = LooksOff(who, face);
    float by = fabsf(a) < 0.02f ? a : a * (1 - expf(-(float)ms / 80)), c = cosf(by), s = sinf(by);
    for (int r = 0; r < 12; r += 4) {
        float x = m[r], z = m[r + 2];
        m[r] = x * c + z * s;
        m[r + 2] = z * c - x * s;
    }
    return fabsf(a);
}

// Where the jump the game found lands, seen from where theirs landed. Its points are so many metres from the spot it was asked for.
static bool Lands(DWORD c, const float* from, const Trick& a, float* off) {
    BYTE many = (BYTE)Read(c + 0x120);
    if (!c || many < 1 || many > 6) return false;
    for (int k = 0; k < 3; k++) off[k] = from[k] + ((const float*)(c + 0x30 * (many - 1)))[k] - a.to[k];
    return true;
}
// Is this the jump they made? It has to be usable, and end where theirs ended.
static bool Same(DWORD c, const float* off) {
    return *(BYTE*)(c + 0x121) && !*(BYTE*)(c + 0x122) && Read(c + 0x12C) && off[0] * off[0] + off[2] * off[2] < 1.5f && fabsf(off[1]) < 1;
}
const char* JumpNow(const Moves& m, DWORD who, const Trick& a) {
    alignas(16) float way[4] = {a.way[0], 0, a.way[1], 0}, spot[4];
    DWORD c = 0;
    float off[3], other = -1, higher = 0;              // other: how far from theirs the nearest wrong one lands
    for (int i = 0; i < 4 && !c; i++) {                // as they ran, then straight to where they landed. For both, their speed first and then the other
        if (i == 2) {
            float x = a.to[0] - a.spot[0], z = a.to[2] - a.spot[2], d = sqrtf(x * x + z * z);
            if (d < 0.3f) break;
            way[0] = x / d;
            way[2] = z / d;
        }
        for (int k = 0; k < 3; k++) spot[k] = a.spot[k] + 0.01f * way[k];
        spot[3] = *(float*)(who + kSpot + 12);
        c = CallFindJump(m.find_jump, (a.what != 0) == !(i & 1) ? 0x3C : 0x28, way, spot, who + kFilter);
        if (!Lands(c, spot, a, off)) { c = 0; continue; }
        if (Same(c, off)) break;
        float d = sqrtf(off[0] * off[0] + off[2] * off[2]);
        if (other < 0 || d < other) { other = d; higher = off[1]; }
        c = 0;
    }
    if (!c) {
        if (other < 0) return "the game finds no jump there";
        Log("  the jump the game finds there lands %.2f m flat and %.2f m up from theirs", other, higher);
        return "the game finds another jump there";
    }
    // For people who are not you the game wants a jump that is waiting and a path that is ready. It gets both, only for this one call.
    static BYTE path[0x200];
    *(int*)(path + 0xEC) = 2;
    DWORD *want = (DWORD*)(who + kWantJump), *way_to = (DWORD*)(who + kPath), foot = who + kOnFoot, old_want = *want, old_path = *way_to;
    *want = c;
    *way_to = (DWORD)path;
    *(BYTE*)(foot + 0x1E) |= 0x10;
    typedef BYTE(__attribute__((thiscall)) * Fn)(DWORD, int, int, int, int, int);
    BYTE did = ((Fn)m.jump)(foot, 1, 1, 1, 0, 0);
    *want = old_want;
    *way_to = old_path;
    if (did && InJump(who)) return 0;
    Log("  refused: answer %d, foot %02x, speed %ld %ld, moving by %lx, landing %.2f m flat and %.2f m up from theirs", did, *(BYTE*)(foot + 0x1E), (long)Read(who + 0xB90), (long)Read(who + 0xB94),
        Read(who + 0xB80) - who, sqrtf(off[0] * off[0] + off[2] * off[2]), off[1]);
    return "the game did not start it";
}

// The end of a ladder or pipe that is nearest to this spot. 0: the list is empty. The game's own search (0xA1A710) is for somebody who walks up to
// one: of a ladder, not of a pipe, it leaves out the lower end unless the spot is below it. For their exact spot it gave another ladder.
static DWORD NearestEnd(DWORD list, const float* spot, float* away) {
    DWORD best = 0, from = Read(list), to = Read(list + 4);
    for (DWORD i = from; i < to && i - from < 4 * 20000; i += 4) {
        DWORD ladder = Read(i);
        if (!ladder) continue;
        for (DWORD end = ladder + 0x80; end <= ladder + 0x110; end += 0x90) {
            const float* e = (const float*)(end + 0x70);
            float x = e[0] - spot[0], y = e[1] - spot[1], z = e[2] - spot[2], d = sqrtf(x * x + y * y + z * z);
            if (Read(end + 0x80) && (!best || d < *away)) { best = end; *away = d; }
        }
    }
    return best;
}
const char* ClimbOn(const Moves& m, DWORD who, const Trick& a, const Doing::Step& s) {
    DWORD list = Read(m.climbables);
    if (!list) return "there is no list of ladders";
    float away = 0;
    DWORD end = NearestEnd(list, a.spot, &away);
    if (!end) return "there is no ladder";
    if (!(away < 1)) return "there is no ladder at that spot";
    DWORD actor = Read(who + 0xC8);
    if (!actor) return "he has no body";
    typedef void(__stdcall * Clean)(DWORD, DWORD);
    ((Clean)m.clean)(actor + 0x30, who);
    DWORD five[5] = {who + kClimb, 0, s.what == UP || s.what == OFF_TOP || s.what == STILL, s.what == SLIDE, 0};
    memcpy(&five[1], &s.up, 4);
    CallClimb(m.climb, end, five);
    if (Read(who + kState) != who + kClimb) return "the game did not put him on it";
    ClimbGo(who, s, 0);
    return 0;
}
static bool Moving(DWORD what) { return what >= STILL && what <= SLIDE; }
void ClimbGo(DWORD who, const Doing::Step& s, DWORD ms) {
    BYTE* c = (BYTE*)(who + kClimb);
    c[0x8A] |= 4;                                      // the game leaves "what next" to us
    DWORD does = *(DWORD*)(c + 0x20), *next = (DWORD*)(c + 0x24);
    if (!Moving(does)) return;                         // getting off: that is the game's own animation
    if (Moving(s.what)) *next = s.what;
    else if (s.what == OFF_TOP) *next = UP;            // he goes on to the end and gets off there himself
    else if (s.what == OFF_BOTTOM) *next = DOWN;
    if (!Moving(s.what)) return;
    float* up = (float*)(c + 0x34);
    float d = s.up - *up;
    *up += fabsf(d) > 1.5f ? d : d * (ms >= 150 ? 1 : ms / 150.0f);
}
void ClimbFree(DWORD who) { *(BYTE*)(who + kClimb + 0x8A) &= ~4; }
void ClimbOff(const Moves& m, DWORD who) {
    ClimbFree(who);
    CallChange(m.change, who, Read(who + kOnFoot + 4));
}
