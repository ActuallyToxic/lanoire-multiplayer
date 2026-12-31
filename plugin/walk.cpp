#include "walk.h"
#include "place.h"
#include <math.h>
#include <string.h>

static const DWORD kMover = 0xE40;   // the movement part, inside each person

// These game functions take values in registers, so they need small stubs.
//   go:    esi = mover, 9 values on the stack, the function removes them
//   speed: ecx = speed, al = 0, 2 values on the stack, the function removes them
//   stop:  ecx = mover, al = 1
extern "C" void __cdecl CallGo(DWORD fn, DWORD mover, const DWORD* nine);
extern "C" void __cdecl CallSpeed(DWORD fn, DWORD mover, int speed, float ratio);
extern "C" void __cdecl CallStop(DWORD fn, DWORD mover);
__asm__(".intel_syntax noprefix\n"
        ".globl _CallGo\n_CallGo:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "mov edx, [ebp+16]\n mov ecx, 9\n"
        "1: push dword ptr [edx+ecx*4-4]\n dec ecx\n jnz 1b\n"
        "mov esi, [ebp+12]\n mov eax, [ebp+8]\n call eax\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallSpeed\n_CallSpeed:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push dword ptr [ebp+20]\n push dword ptr [ebp+12]\n"
        "mov ecx, [ebp+16]\n mov edx, [ebp+8]\n xor eax, eax\n call edx\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _CallStop\n_CallStop:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "mov ecx, [ebp+12]\n mov edx, [ebp+8]\n mov eax, 1\n call edx\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".att_syntax prefix\n");

bool LegsOk(DWORD person) { return person && Read(person + kMover) == person; }

void GoTo(const Legs& f, DWORD person, const float* spot, int speed, bool map, float ratio) {
    alignas(16) float to[4] = {spot[0], spot[1], spot[2], 1};
    const float near_ = 0.3f, last = 0.3f;   // stop distance, and the value the game's own calls end with
    // The rest is what the game's own calls pass: walk on the navigation mesh, priority 2.
    DWORD a[9] = {(DWORD)to, 0, 0, 0, 0, 2, map, 0, 0};
    memcpy(&a[4], &near_, 4);
    memcpy(&a[8], &last, 4);
    CallGo(f.go, person + kMover, a);
    CallSpeed(f.speed, person + kMover, speed, ratio);
}
void SetPace(const Legs& f, DWORD person, int speed, float ratio) { CallSpeed(f.speed, person + kMover, speed, ratio); }
void StopWalk(const Legs& f, DWORD person) { CallStop(f.stop, person + kMover); }
bool Going(DWORD person) { return (Read(person + kMover + 0x10) & 0xFF) || Read(person + kMover + 0x1A0); }
int PathState(DWORD person) {
    DWORD path = Read(person + kMover + 0x1A0);
    return path ? (int)Read(path + 0xEC) : NO_PATH;
}
void EndIdle(const Legs& f, DWORD person) {
    typedef void(__attribute__((thiscall)) * Fn)(DWORD, DWORD, DWORD);
    ((Fn)f.end_idle)(0, person, 0);   // it uses neither the behaviour nor its data
}
void Describe(DWORD person, char* out) {
    DWORD mv = person + kMover, idle = person + 0x1620, list = Read(mv + 0x78);
    char on[80] = "";
    for (int i = 0; i < 20; i++) {
        DWORD x = Read(list + 4 * i);
        if (x && Read(x + 4) >> 24 == 1) wsprintfA(on + lstrlenA(on), " %d", i);
    }
    wsprintfA(out, "active %lu, path %s, speed %ld, flags %08lx, moves on%s, idle flags %02lx, idle anim %ld, idle object %08lx",
              Read(mv + 0x10) & 0xFF, Read(mv + 0x1A0) ? "yes" : "no", (long)Read(mv + 0x1BC), Read(mv + 0x1C4), on,
              Read(idle + 0x38) >> 8 & 0xFF, (long)Read(idle + 0x14), Read(idle + 0x10));
}

float Flat(const float* a, const float* b) {
    float x = a[0] - b[0], z = a[2] - b[2];
    return sqrtf(x * x + z * z);
}
bool Track::Add(DWORD t, const float* pos) {
    if (n >= kMaxSamples) return false;
    ms[n] = t;
    memcpy(p[n++], pos, 12);
    return true;
}
void Track::At(DWORD t, float* out) const {
    if (!n) { out[0] = out[1] = out[2] = 0; return; }
    int i = 0;
    while (i < n - 1 && ms[i + 1] <= t) i++;
    float k = i < n - 1 && t > ms[i] ? float(t - ms[i]) / float(ms[i + 1] - ms[i]) : 0;
    for (int c = 0; c < 3; c++) out[c] = k > 0 ? p[i][c] + k * (p[i + 1][c] - p[i][c]) : p[i][c];
}
float Track::SpeedAt(DWORD t) const {
    DWORD end = Length();
    if (end < 500) return 0;
    DWORD a = t > 250 ? t - 250 : 0;
    if (a > end - 500) a = end - 500;
    float x[3], y[3];
    At(a, x);
    At(a + 500, y);
    return Flat(x, y) * 2;
}
float Track::Distance() const {
    float d = 0;
    for (int i = 1; i < n; i++) d += Flat(p[i - 1], p[i]);
    return d;
}
int SpeedName(float s) { return s < 0.4f ? STAND : s < 2.2f ? WALK : s < 3.8f ? JOG : s < 5.5f ? RUN : SPRINT; }

void Stuck::Reset(const float* pos, DWORD now) { memcpy(p, pos, 12); since = now; }
DWORD Stuck::For(const float* pos, DWORD now) {
    if (Flat(p, pos) > 0.25f) Reset(pos, now);
    return now - since;
}
bool Hop::Step(const float* pos, DWORD now) {
    DWORD d = now - last;
    if (any && d < 200) return false;
    bool gap = !any || d > 1000;
    float v = gap ? 0 : (pos[1] - p[1]) * 1000 / d, go = gap ? 0 : Flat(pos, p) * 1000 / d, was = p[1];
    memcpy(p, pos, 12);
    DWORD before = last;
    last = now;
    any = true;
    float up_before = rose, low_before = low;
    DWORD first_before = first;
    rose = v;
    low = was;
    first = before;
    if (gap || go > 12) { on = false; rose = 0; return false; }      // put somewhere else, not a jump
    if (!on) {
        if (fabsf(v) <= 1.5f || fabsf(v) <= go * 0.9f) return false;   // steeper than stairs
        on = true;
        up = v > 0;
        base = was;
        top = pos[1];
        since = before;
        if (up_before * v > 0 && fabsf(up_before) > 1) { base = low_before; since = first_before; }   // it began a look earlier, while still running fast
        steady = 0;
        return false;
    }
    if (pos[1] > top) top = pos[1];
    steady = fabsf(v) < 0.5f && (go > 1 || !up) ? steady + 1 : 0;   // on top of a fence they move along for 0.3 s before the way down
    bool back = fabsf(pos[1] - base) < 0.7f && now - since >= 400;
    bool level = steady >= (up ? 3 : 2);                   // walking on at another height
    landed = fabsf(v) < 1 && (back || level || now - since > 2500);   // that long at one height is no fence: they stand on something
    if (!landed && now - since <= 2500) return false;
    on = false;
    return true;
}
void Trail::Add(const float* pos) {
    if (n && Flat(p[(next + 63) % 64], pos) < 1) return;
    memcpy(p[next], pos, 12);
    next = (next + 1) % 64;
    if (n < 64) n++;
}
const float* Trail::Near(const float* pos, float want) const {
    const float* best = 0;
    float miss = 0;
    for (int i = 0; i < n; i++) {
        float d = Flat(p[i], pos), m = fabsf(d - want);
        if (d < 3 || d > 15 || (best && m >= miss)) continue;
        best = p[i];
        miss = m;
    }
    return best;
}
