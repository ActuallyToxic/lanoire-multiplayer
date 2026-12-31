#include "street.h"
#include <math.h>
#include <string.h>

static const BYTE kHead[5] = {'L', 'N', 'M', 'P', 1};
static const int kTop = 12, kCarSpot = 21, kManSpot = 14, kFace = 10;
static const float kPi = 3.14159265f;

DWORD NameHash(const char* name) {
    DWORD h = 2166136261u;
    for (; *name; name++) h = (h ^ (BYTE)*name) * 16777619u;
    return h ? h : 1;
}
static int Round(float x, float most) { return !(x == x) ? 0 : (int)lrintf(x > most ? most : x < -most ? -most : x); }
static void Put3(BYTE* to, float x) {
    int v = Round(x * 100, 8388607);
    memcpy(to, &v, 3);
}
static float Get3(const BYTE* from) {
    int v = 0;
    memcpy((BYTE*)&v + 1, from, 3);
    return (v >> 8) / 100.0f;
}
static void PutFace(BYTE* to, const Face& f) {
    memcpy(to, &f.type, 4);
    memcpy(to + 4, &f.head, 4);
    to[8] = f.body;
    to[9] = f.extra;
}
static void GetFace(const BYTE* from, Face* f) {
    memcpy(&f->type, from, 4);
    memcpy(&f->head, from + 4, 4);
    f->body = from[8];
    f->extra = from[9];
}

void StreetWord::Begin(BYTE kind, DWORD clock) {
    memcpy(b, kHead, 5);
    b[5] = kind;
    b[6] = b[7] = 0;
    memcpy(b + 8, &clock, 4);
    size = kTop;
}
bool StreetWord::Add(const StreetSpot& s) {
    bool of_car = b[5] == CARS_AT;
    int need = of_car ? kCarSpot : kManSpot;
    if (size + need > kStreetMost || b[6] >= kSpots) return false;
    BYTE* o = b + size;
    memcpy(o, &s.id, 2);
    for (int i = 0; i < 3; i++) Put3(o + 2 + 3 * i, s.at[i]);
    if (of_car) {
        short h = (short)Round(s.heading / kPi * 32767, 32767), x = (short)Round(s.speed[0] * 100, 32767), z = (short)Round(s.speed[2] * 100, 32767);
        memcpy(o + 11, &h, 2);
        o[13] = (BYTE)(signed char)Round(s.up[0] * 127, 127);
        o[14] = (BYTE)(signed char)Round(s.up[2] * 127, 127);
        memcpy(o + 15, &x, 2);
        memcpy(o + 17, &z, 2);
        o[19] = (BYTE)(signed char)Round(s.speed[1] * 10, 127);
        o[20] = s.how;
    } else {
        o[11] = (BYTE)Round(s.heading / kPi * 128, 128);
        o[12] = (BYTE)Round(sqrtf(s.speed[0] * s.speed[0] + s.speed[2] * s.speed[2]) * 20, 255);
        o[13] = s.how;
    }
    size += need;
    b[6]++;
    return true;
}
bool StreetWord::Add(const StreetCar& c) {
    int seats = 0;
    BYTE mask = 0;
    for (int i = 0; i < 4; i++) if (c.seat[i].type) { mask |= 1 << i; seats++; }
    int need = 8 + kFace * seats;
    if (size + need > kStreetMost || b[6] >= kSpots) return false;
    BYTE* o = b + size;
    memcpy(o, &c.id, 2);
    memcpy(o + 2, &c.type, 4);
    o[6] = c.colour;
    o[7] = mask;
    o += 8;
    for (int i = 0; i < 4; i++) if (c.seat[i].type) { PutFace(o, c.seat[i]); o += kFace; }
    size += need;
    b[6]++;
    return true;
}
bool StreetWord::Add(const StreetMan& m) {
    if (size + 2 + kFace > kStreetMost || b[6] >= kSpots) return false;
    memcpy(b + size, &m.id, 2);
    PutFace(b + size + 2, m.face);
    size += 2 + kFace;
    b[6]++;
    return true;
}

int StreetKind(const BYTE* in, int size, DWORD* clock) {
    if (size < kTop || size > kStreetMost || memcmp(in, kHead, 5) || in[5] < CARS_AT || in[5] > PEOPLE_ARE || !in[6] || in[6] > kSpots || in[7]) return 0;
    memcpy(clock, in + 8, 4);
    return in[5];
}
int ReadSpots(const BYTE* in, int size, StreetSpot* out) {
    bool of_car = in[5] == CARS_AT;
    int each = of_car ? kCarSpot : kManSpot, n = in[6];
    if (size != kTop + n * each) return -1;
    in += kTop;
    for (int k = 0; k < n; k++, in += each) {
        StreetSpot s = {};
        memcpy(&s.id, in, 2);
        for (int i = 0; i < 3; i++) {
            s.at[i] = Get3(in + 2 + 3 * i);
            if (!(fabsf(s.at[i]) < 20000)) return -1;
        }
        if (!s.id) return -1;
        if (of_car) {
            short h, x, z;
            memcpy(&h, in + 11, 2);
            memcpy(&x, in + 15, 2);
            memcpy(&z, in + 17, 2);
            s.heading = h / 32767.0f * kPi;
            s.up[0] = (signed char)in[13] / 127.0f;
            s.up[2] = (signed char)in[14] / 127.0f;
            float flat = s.up[0] * s.up[0] + s.up[2] * s.up[2];
            if (flat > 1.05f) return -1;
            s.up[1] = flat < 1 ? sqrtf(1 - flat) : 0;
            s.speed[0] = x / 100.0f;
            s.speed[2] = z / 100.0f;
            s.speed[1] = (signed char)in[19] / 10.0f;
            s.how = in[20];
        } else {
            s.heading = (signed char)in[11] / 128.0f * kPi;
            s.up[1] = 1;
            float v = in[12] / 20.0f;
            s.speed[0] = v * sinf(s.heading);
            s.speed[2] = v * cosf(s.heading);
            s.how = in[13];
        }
        if (s.how & ~(GOES | LIES | SITS)) return -1;
        out[k] = s;
    }
    return n;
}
int ReadCars(const BYTE* in, int size, StreetCar* out) {
    const BYTE *end = in + size, *at = in + kTop;
    int n = in[6];
    for (int k = 0; k < n; k++) {
        if (end - at < 8) return -1;
        StreetCar c = {};
        memcpy(&c.id, at, 2);
        memcpy(&c.type, at + 2, 4);
        c.colour = at[6];
        BYTE mask = at[7];
        at += 8;
        if (!c.id || !c.type || mask > 15) return -1;
        for (int i = 0; i < 4; i++) {
            if (!(mask >> i & 1)) continue;
            if (end - at < kFace) return -1;
            GetFace(at, &c.seat[i]);
            if (!c.seat[i].type) return -1;
            at += kFace;
        }
        out[k] = c;
    }
    return at == end ? n : -1;
}
int ReadPeople(const BYTE* in, int size, StreetMan* out) {
    int n = in[6];
    if (size != kTop + n * (2 + kFace)) return -1;
    in += kTop;
    for (int k = 0; k < n; k++, in += 2 + kFace) {
        StreetMan m = {};
        memcpy(&m.id, in, 2);
        GetFace(in + 2, &m.face);
        if (!m.id || !m.face.type) return -1;
        out[k] = m;
    }
    return n;
}
