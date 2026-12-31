#include "place.h"
#include <math.h>
#include <string.h>

static const DWORD kPlayer = 0x10, kPartner = 0x14;                 // in the manager
static const DWORD kState = 0x18C, kOnFoot = 0x1A60;                // current state, and the on-foot one
static const DWORD kMatrix = 0x1A0;

DWORD Read(DWORD a) {
    DWORD v = 0;
    SIZE_T n = 0;
    return a > 0x10000 && ReadProcessMemory(GetCurrentProcess(), (void*)a, &v, 4, &n) && n == 4 ? v : 0;
}
const float* Pos(DWORD p) { return (const float*)(p + kMatrix + 48); }

float Apart(DWORD a, DWORD b) {
    const float *x = Pos(a), *y = Pos(b);
    return sqrtf((x[0] - y[0]) * (x[0] - y[0]) + (x[1] - y[1]) * (x[1] - y[1]) + (x[2] - y[2]) * (x[2] - y[2]));
}

static bool GoodMatrix(DWORD p) {
    const float* m = (const float*)(p + kMatrix);
    for (int r = 0; r < 3; r++) {
        float n = m[4 * r] * m[4 * r] + m[4 * r + 1] * m[4 * r + 1] + m[4 * r + 2] * m[4 * r + 2];
        if (!(fabsf(n - 1) < 0.02f)) return false;
    }
    for (int i = 12; i < 15; i++)
        if (!(fabsf(m[i]) < 100000)) return false;
    return true;
}

const char* WhyNot(const Game& g, DWORD* player, DWORD* partner, float most) {
    DWORD m = Read(g.manager_ptr);
    *player = m ? Read(m + kPlayer) : 0;
    *partner = m ? Read(m + kPartner) : 0;
    if (!*player || Read(*player) != g.actor_vtable) return "no player";
    if (!*partner || Read(*partner) != g.actor_vtable) return "no partner";
    if (*player == *partner) return "player and partner are the same person";
    if (Read(*player + kState) != *player + kOnFoot) return "you are not on foot";
    if (Read(*partner + kState) != *partner + kOnFoot) return "the partner is not on foot";
    if (!GoodMatrix(*player) || !GoodMatrix(*partner)) return "a position does not look right";
    if (Apart(*player, *partner) > most) return "the partner is more than 50 metres away";
    return 0;
}

void Target(DWORD player, DWORD partner, float side, float ahead, float* out) {
    memcpy(out, (void*)(partner + kMatrix), 64);
    const float* m = (const float*)(player + kMatrix);   // third row: where they face
    float fx = m[8], fz = m[10], n = sqrtf(fx * fx + fz * fz);
    if (n < 0.1f) { fx = 0; fz = 1; } else { fx /= n; fz /= n; }
    out[12] = Pos(player)[0] + ahead * fx + side * fz;
    out[13] = Pos(player)[1];
    out[14] = Pos(player)[2] + ahead * fz - side * fx;
}

void Place(const Game& g, DWORD person, const float* where) {
    typedef void(__attribute__((thiscall)) * Fn)(DWORD, const float*, int, int, int, int, int, int, int);
    ((Fn)g.place)(person, where, 0, 0, 1, 1, 0, 0, 0);
}
