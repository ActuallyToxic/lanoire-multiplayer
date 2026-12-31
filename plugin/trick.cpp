#include "trick.h"
#include "place.h"
#include <math.h>
#include <string.h>

// 0 mark, 4 version, 5 kind, 6 jump or climb, 7 number, 8 what, 9 zero, 12 count, 16 clock, 20 spot, 32 to, 44 way, 52 up, 56 animation
static const BYTE kHead[6] = {'L', 'N', 'M', 'P', 1, 7};

void PackTrick(const Trick& a, BYTE* out) {
    memset(out, 0, kTrickSize);
    memcpy(out, kHead, 6);
    out[6] = a.kind;
    out[7] = a.n;
    out[8] = a.what;
    memcpy(out + 12, &a.count, 4);
    memcpy(out + 16, &a.clock, 4);
    memcpy(out + 20, a.spot, 12);
    memcpy(out + 32, a.to, 12);
    memcpy(out + 44, a.way, 8);
    memcpy(out + 52, &a.up, 4);
    memcpy(out + 56, &a.anim, 4);
}
bool UnpackTrick(const BYTE* in, int size, Trick* a) {
    if (size != kTrickSize || memcmp(in, kHead, 6) || (in[6] != JUMP && in[6] != CLIMB) || in[8] > 0x14 || in[9] || in[10] || in[11]) return false;
    Trick r = {in[6], in[7], in[8], 0, 0, {}, {}, {}, 0, 0};
    memcpy(&r.count, in + 12, 4);
    memcpy(&r.clock, in + 16, 4);
    memcpy(r.spot, in + 20, 12);
    memcpy(r.to, in + 32, 12);
    memcpy(r.way, in + 44, 8);
    memcpy(&r.up, in + 52, 4);
    memcpy(&r.anim, in + 56, 4);
    for (float v : r.spot) if (!(fabsf(v) < 20000)) return false;
    for (float v : r.to) if (!(fabsf(v) < 20000)) return false;
    if (!(r.up > -5 && r.up < 200)) return false;
    if (r.kind == JUMP) {
        float n = r.way[0] * r.way[0] + r.way[1] * r.way[1], x = r.to[0] - r.spot[0], y = r.to[1] - r.spot[1], z = r.to[2] - r.spot[2];
        if (!(n > 0.8f && n < 1.2f) || !(x * x + y * y + z * z < 400)) return false;
    }
    *a = r;
    return true;
}

static const DWORD kState = 0x18C, kOnFoot = 0x1A60, kSub = 0x1A7C, kClimb = 0x16D0, kJumping = 0x165C;
static bool Sane(const float* p) { return fabsf(p[0]) < 20000 && fabsf(p[1]) < 20000 && fabsf(p[2]) < 20000; }
static bool Copy(DWORD from, void* to, int size) {
    SIZE_T n = 0;
    return from > 0x10000 && ReadProcessMemory(GetCurrentProcess(), (void*)from, to, size, &n) && n == (SIZE_T)size;
}
bool Telling::Look(DWORD player, DWORD now) {
    const float *p = Pos(player), *m = p - 12;
    DWORD st = Read(player + kState) - player;
    BYTE kind = 0;
    if (st == kOnFoot && (BYTE)Read(player + kSub) == 1) {
        DWORD j = Read(player + kJumping);
        BYTE many = (BYTE)Read(j + 0x120);
        kind = JUMP;
        if (!on || act.kind != JUMP) {
            Trick a = {JUMP, 0, 0, 0, now, {p[0], p[1], p[2]}, {}, {}, 0, 0};
            // Where they were 60 to 120 ms ago gives the direction. The jump looks for its fence along it.
            float x = p[0] - old[1][0], z = p[2] - old[1][2], d = sqrtf(x * x + z * z);
            if (!at[1] || now - at[1] > 400 || d < 0.05f || d > 3) { x = m[8]; z = m[10]; d = sqrtf(x * x + z * z); }
            if (d < 0.01f) { x = 0; z = d = 1; }
            a.way[0] = x / d;
            a.way[1] = z / d;
            a.what = (int)Read(player + 0xB90) >= 1;
            a.anim = Read(Read(j + 0x12C) + 0x50);
            bool ok = j && many >= 1 && many <= 6 && Copy(j + 0x30 * (many - 1), a.to, 12);
            for (int k = 0; k < 3; k++) a.to[k] += p[k];         // the game keeps it as so many metres from where they stand
            if (!ok || !Sane(a.to)) kind = 0;                    // not a jump we understand
            else { a.n = ++n; act = a; }
        }
    } else if (st == kClimb) {
        DWORD c = player + kClimb, end = Read(c + 0x28);
        float spot[3], up;
        if (Copy(end + 0x70, spot, 12) && Sane(spot) && Copy(c + 0x34, &up, 4) && up > -5 && up < 200 && fabsf(spot[0] - p[0]) + fabsf(spot[2] - p[2]) < 8) {
            kind = CLIMB;
            if (!on || act.kind != CLIMB) { act = Trick(); act.kind = CLIMB; act.n = ++n; }
            memcpy(act.spot, spot, 12);
            act.what = Read(c + 0x20) <= 0x14 ? (BYTE)Read(c + 0x20) : 0;
            act.up = up;
            act.clock = now;
        }
    }
    if (!at[0] || now - at[0] >= 60) {
        memcpy(old[1], old[0], 12);
        at[1] = at[0];
        memcpy(old[0], p, 12);
        at[0] = now ? now : 1;
    }
    on = kind != 0;
    return on;
}

void Doing::Clear() { memset(this, 0, sizeof *this); }
void Doing::Take(const Trick& a) {
    if (a.kind == JUMP) {
        if (any && a.n == jump.n && a.clock == jump.clock) return;
        if (any && (int)(a.clock - jump.clock) <= 0) return;      // an old one that came late
        jump = a;
        any = true;
        done = false;
        return;
    }
    if (steps && (int)(a.clock - s[(next + kMax - 1) % kMax].t) <= 0) return;
    climb = a;
    s[next] = {a.clock, a.up, a.what, a.n};
    next = (next + 1) % kMax;
    if (steps < kMax) steps++;
}
bool Doing::Climbing(DWORD t, Step* out) const {
    for (int i = 0; i < steps; i++) {
        const Step& a = s[(next + kMax - 1 - i) % kMax];
        if ((int)(t - a.t) < 0) continue;                         // newer than t
        if (t - a.t > 250) return false;                          // 4 messages without one: they are off it
        *out = a;
        if (i) {
            const Step& b = s[(next + kMax - i) % kMax];          // the one after it: blend
            if (b.n == a.n && b.t - a.t < 1000) out->up += (b.up - a.up) * (float)(t - a.t) / (float)(b.t - a.t);
        }
        return true;
    }
    return false;
}
