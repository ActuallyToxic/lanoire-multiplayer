#include "ride.h"
#include "follow.h"
#include "events.h"
#include "support.h"
#include <math.h>
#include <string.h>

static const BYTE kHead[6] = {'L', 'N', 'M', 'P', 1, 6};
static const DWORD kSeats = 0x11D0, kEachSeat = 0x24, kSeatOf = 0x1CD8, kAI = 0x1340, kLies = 0x10DD, kKind = 0x10DC, kUsers = 0x1356, kInCar = 0x1CC4, kOutIn = 0x40, kOutHow = 0x32;
static const DWORD kCases = 0x174, kCaseType = 0x28, kForce = 0xE4, kLive = 0x138, kAsked = 0x13E, kStart = 0x150, kSpawned = 0x190;
static const DWORD kPhysics = 0x134C, kExtra = 0xE5;
static const double kBehind = 0.15, kWaits = 8;
static const float kNear = 350, kFar = 400, kSearch = 200, kParks = 300, kAsks = 250;

static float Away(const float* a, const float* b) { return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2])); }

void PackCar(const CarWord& c, BYTE* out) {
    memset(out, 0, kCarSize);
    memcpy(out, kHead, 6);
    out[6] = c.seat;
    memcpy(out + 8, &c.count, 4);
    memcpy(out + 12, &c.clock, 4);
    memcpy(out + 16, c.m + 12, 12);
    for (int i = 0; i < 6; i++) {
        short v = (short)lrintf(c.m[i < 3 ? 8 + i : 1 + i] * 32000);
        memcpy(out + 28 + 2 * i, &v, 2);
    }
    for (int i = 0; i < kTypeSize - 1 && c.type[i]; i++) out[40 + i] = (BYTE)c.type[i];
    for (int i = 0; i < 4; i++) {
        float v = c.pedals[i];
        out[80 + i] = (BYTE)(signed char)lrintf(v > 1.27f ? 127 : v > -1.27f ? v * 100 : v <= -1.27f ? -127 : 0);
    }
    out[84] = c.hand;
    memcpy(out + 85, &c.number, 2);
    if (!out[77]) out[78] = (BYTE)(c.colour + 1);
}
bool UnpackCar(const BYTE* in, int size, CarWord* c) {
    if (size != kCarSize || memcmp(in, kHead, 6) || in[6] > kParked || in[7] || in[79] || in[84] > 1 || in[87]) return false;
    CarWord r = {};
    r.seat = in[6];
    memcpy(&r.count, in + 8, 4);
    memcpy(&r.clock, in + 12, 4);
    memcpy(r.m + 12, in + 16, 12);
    for (int i = 0; i < 6; i++) {
        short v;
        memcpy(&v, in + 28 + 2 * i, 2);
        r.m[i < 3 ? 8 + i : 1 + i] = v / 32000.0f;
    }
    for (int i = 12; i < 15; i++) if (!(fabsf(r.m[i]) < 20000)) return false;
    float *f = r.m + 8, *u = r.m + 4, ff = f[0] * f[0] + f[1] * f[1] + f[2] * f[2], uu = u[0] * u[0] + u[1] * u[1] + u[2] * u[2], fu = f[0] * u[0] + f[1] * u[1] + f[2] * u[2];
    if (!(ff > 0.98f && ff < 1.02f && uu > 0.98f && uu < 1.02f && fabsf(fu) < 0.02f)) return false;
    r.m[0] = u[1] * f[2] - u[2] * f[1];
    r.m[1] = u[2] * f[0] - u[0] * f[2];
    r.m[2] = u[0] * f[1] - u[1] * f[0];
    r.m[15] = 1;
    for (int i = 0; i < 4; i++) r.pedals[i] = (signed char)in[80 + i] / 100.0f;
    r.hand = in[84];
    memcpy(&r.number, in + 85, 2);
    for (int i = 0; i < kTypeSize - 1 && in[40 + i]; i++) {
        BYTE b = in[40 + i];
        if (b < 32 || b > 126 || b == '%') return false;
        r.type[i] = (char)b;
    }
    r.colour = in[77] ? 0xFF : (BYTE)(in[78] - 1);
    *c = r;
    return true;
}

static double Precise() {
    static LARGE_INTEGER each;
    LARGE_INTEGER c;
    if (!each.QuadPart) QueryPerformanceFrequency(&each);
    QueryPerformanceCounter(&c);
    return c.QuadPart * 1000.0 / each.QuadPart;
}
bool FindRide(DWORD slide, RideGame* g) {
    static const BYTE kSeat[16] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x44, 0x53, 0x8B, 0x5D, 0x08, 0x56, 0x8B, 0xF0};
    static const BYTE kSpawn[9] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF, 0x68}, kDespawn[9] = {0x51, 0x53, 0x55, 0x8B, 0x6C, 0x24, 0x10, 0x8B, 0x8D};
    static const BYTE kNoDriver[14] = {0x51, 0x53, 0x8B, 0x5C, 0x24, 0x0C, 0x56, 0x57, 0x8B, 0xF9, 0x85, 0xDB, 0x74, 0x50}, kRemove[15] = {0x51, 0x0F, 0xB6, 0x88, 0xDC, 0x10, 0x00, 0x00, 0x56, 0x57, 0x83, 0xF9, 0x05, 0x77, 0x7B};
    static const BYTE kMayGo[18] = {0x83, 0xEC, 0x08, 0x56, 0x8B, 0xF0, 0xC7, 0x44, 0x24, 0x08, 0x00, 0x00, 0x00, 0x00, 0x83, 0x7E, 0x0C, 0x00};
    static const BYTE kLink[14] = {0x51, 0x0F, 0xB7, 0x07, 0x53, 0xB9, 0xFF, 0xFF, 0x00, 0x00, 0x56, 0x8B, 0x35, 0xD4};
    static const BYTE kStand[16] = {0x0F, 0x57, 0xC0, 0x56, 0x8B, 0xF0, 0x0F, 0x2F, 0x86, 0xE0, 0x09, 0x00, 0x00, 0x73, 0x20, 0x8D};
    static const BYTE kPaint[16] = {0x51, 0x0F, 0xB6, 0x8E, 0xC4, 0x19, 0x00, 0x00, 0x8B, 0x86, 0xB0, 0x00, 0x00, 0x00, 0xC1, 0xE1}, kShade[16] = {0x56, 0x8B, 0xF0, 0x8B, 0x8E, 0xB0, 0x00, 0x00, 0x00, 0x8B, 0x81, 0x40, 0x03, 0x00, 0x00, 0x85};
    *g = {{}, 0x53D110 + slide, 0x53D000 + slide, 0x1526690 + slide, 0x11E400C + slide, 0x95C7C0 + slide, 0x95C970 + slide, 0x1526744 + slide, 0xAF3D30 + slide, 0xB61610 + slide, 0x6727F0 + slide, 0x71B180 + slide, 0xB4C7E0 + slide, 0xB4D3E0 + slide, Precise};
    if (memcmp((void*)g->paint, kPaint, sizeof kPaint) || memcmp((void*)g->shade, kShade, sizeof kShade)) { Log("Cars: the paint is not as expected, so it is left alone"); g->paint = g->shade = 0; }
    return FindDrive(slide, &g->cars) && !memcmp((void*)g->seat, kSeat, sizeof kSeat) && !memcmp((void*)g->stand, kStand, sizeof kStand) &&
           !memcmp((void*)g->spawn, kSpawn, sizeof kSpawn) && !memcmp((void*)g->despawn, kDespawn, sizeof kDespawn) &&
           !memcmp((void*)g->no_driver, kNoDriver, sizeof kNoDriver) && !memcmp((void*)g->remove, kRemove, sizeof kRemove) && !memcmp((void*)g->may_go, kMayGo, sizeof kMayGo) &&
           !memcmp((void*)g->set_link, kLink, sizeof kLink);
}

static __attribute__((noinline)) bool SeatIn(DWORD fn, DWORD person, DWORD car, DWORD seat) {
    DWORD a = person, c = seat, d = car;
    __asm__ volatile("pushl $0\n pushl $1\n pushl %%ecx\n pushl %%edx\n call *%%esi" : "+a"(a), "+c"(c), "+d"(d) : "S"(fn) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
    return a & 0xFF;
}
static __attribute__((noinline)) void StandUp(DWORD fn, DWORD person) {
    DWORD a = person, d = fn;
    __asm__ volatile("call *%%edx" : "+a"(a), "+d"(d) : : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
static __attribute__((noinline)) void NoDriver(DWORD fn, DWORD drivers, DWORD car) {
    DWORD a = 0, c = drivers, d = fn;
    __asm__ volatile("pushl %%esi\n call *%%edx" : "+a"(a), "+c"(c), "+d"(d) : "S"(car) : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
static __attribute__((noinline)) void RemoveCar(DWORD fn, DWORD car) {
    DWORD a = car, d = fn;
    __asm__ volatile("call *%%edx" : "+a"(a), "+d"(d) : : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
static __attribute__((noinline)) bool MayGo(DWORD fn, DWORD driver) {
    if (!driver) return true;
    DWORD a = driver, d = fn;
    __asm__ volatile("call *%%edx" : "+a"(a), "+d"(d) : : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
    return a & 0xFF;
}
static __attribute__((noinline)) void SetLink(DWORD fn, DWORD slot, DWORD object) {
    DWORD a = fn, d = object;
    __asm__ volatile("call *%%eax" : "+a"(a), "+d"(d) : "D"(slot) : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
static __attribute__((noinline)) void PaintIt(DWORD fn, DWORD car) {
    DWORD a = car, d = fn;
    __asm__ volatile("call *%%edx" : "+a"(a), "+d"(d) : "S"(car) : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
bool Paint(DWORD paint, DWORD shade, DWORD car, BYTE colour) {
    DWORD type = Read(car + 0xB0), first = type ? Read(type + 0x74) : 0, end = type ? Read(type + 0x78) : 0;
    if (!paint || colour == 0xFF || *(BYTE*)(car + kColour) == colour || !first || end < first || colour >= (end - first) / 128) return false;
    *(BYTE*)(car + kColour) = colour;
    PaintIt(paint, car);
    if (shade) PaintIt(shade, car);
    return true;
}
static void ReadPedals(DWORD car, CarWord* c) {
    if (!BodyOfCar(car)) return;
    DWORD p = Read(car + kPhysics);
    for (int i = 0; i < 4; i++) c->pedals[i] = *(float*)(p + 0x24 + 4 * i);
    c->hand = *(BYTE*)(p + 0x22) || *(BYTE*)(p + 0x21);
}
static void Press(DWORD car, const CarWord& c) {
    DWORD p = Read(car + kPhysics);
    for (int i = 0; i < 4; i++) *(float*)(p + 0x24 + 4 * i) = c.pedals[i];
    *(BYTE*)(p + 0x22) = c.hand;
    *(BYTE*)(p + 0x21) = 0;
}
void TakeDriver(const RideGame& g, DWORD car) {
    DWORD drivers = Read(g.drivers_ptr);
    if (drivers && Read(car + kAI)) NoDriver(g.no_driver, drivers, car);
}
void HandBrake(DWORD car) {
    if (!BodyOfCar(car)) return;
    DWORD p = Read(car + kPhysics);
    *(float*)(p + 0x28) = *(float*)(p + 0x2C) = 0;
    *(float*)(p + 0x30) = 1;
    *(BYTE*)(p + 0x22) = 1;
}
static DWORD Sitting(DWORD car, int seat) { return EventLinked(Read(car + kSeats + kEachSeat * seat + 0xE)); }
static bool HasSeat(DWORD car, int seat) { return Read(car + kSeats + kEachSeat * seat + 0xC) & 2; }
static bool Empty(DWORD car) {
    for (int i = 0; i < 4; i++) if (Sitting(car, i)) return false;
    return true;
}
static void TypeOf(DWORD car, char* out) {
    char name[60];
    What(car, name, sizeof name);
    memset(out, 0, kTypeSize);
    for (int i = 0; i < kTypeSize - 1 && name[i]; i++) out[i] = name[i] == '%' ? '_' : name[i];
}
static float Fast(DWORD car) {
    DWORD body = BodyOfCar(car);
    if (!body) return 0;
    const float* v = CarSpeed(body);
    return sqrtf(v[0] * v[0] + v[2] * v[2]);
}

void Ride::Start(const Game& p) {
    const RideGame* keep = game;
    const Numbered* count_by = numbers;
    memset(this, 0, sizeof *this);
    game = keep;
    numbers = count_by;
    people = p;
    sign = 1;
    left_heard = -1e9;
}

bool Ride::Take(const BYTE* data, int size) {
    CarWord c;
    if (!UnpackCar(data, size, &c)) return false;
    double now = game->clock() / 1000;
    if (c.seat == kParked) {
        if (now - left_heard > 5) there_at = now;
        left = c;
        left_heard = now;
        return true;
    }
    if (!c.seat) left_heard = -1e9;
    if (any && (int)(c.count - last.count) <= 0 && now - heard < 5) { late++; return true; }
    if (!any || (int)(c.clock - last.clock) < 0 || c.clock - last.clock > 20000 || c.seat != last.seat) {
        road.Clear();
        base = c.clock;
        shift = 1e9;
    } else {
        lost += c.count - last.count - 1;
    }
    if (any && strcmp(c.type, last.type)) {
        road.Clear();
        changed = true;
    }
    float t = (c.clock - base) * 0.0001f;
    if (road.n >= 200) {
        memmove(road.s, road.s + 100, (road.n - 100) * sizeof road.s[0]);
        road.n -= 100;
    }
    road.Add(t, c.m);
    shift = now - t < shift ? now - t : shift + 0.00005;
    last = c;
    any = true;
    heard = now;
    got++;
    return true;
}

void Ride::Say(const Link& l, DWORD player) {
    double now = game->clock();
    DWORD in = CarOf(player);
    if (!in && mine && now - park_sent >= (Fast(mine) > 0.2f ? 250 : 2000)) {
        park_sent = now;
        char type[kTypeSize];
        TypeOf(mine, type);
        if (strcmp(type, mine_type)) { mine = 0; return; }
        if (!Empty(mine)) return;
        CarWord c = {0, (DWORD)(unsigned long long)(now * 10), kParked, {}, {}, {}, true, 0};
        memcpy(c.m, CarMatrix(mine), 64);
        memcpy(c.type, type, sizeof type);
        c.colour = *(BYTE*)(mine + kColour);
        BYTE b[kCarSize];
        PackCar(c, b);
        Send(l, b, kCarSize, false);
        return;
    }
    if (!in || GettingOut(player) || now - sent < 50) return;
    int s = (int)Read(player + kSeatOf);
    if (s < 0 || s > 3 || (s && in != car)) return;
    sent = now;
    CarWord c = {++count, (DWORD)(unsigned long long)(now * 10), (BYTE)s, {}, {}, {}, false, (WORD)(numbers ? numbers->of(numbers->me, in) : 0)};
    ReadPedals(in, &c);
    memcpy(c.m, CarMatrix(in), 64);
    TypeOf(in, c.type);
    c.colour = *(BYTE*)(in + kColour);
    BYTE b[kCarSize];
    PackCar(c, b);
    Send(l, b, kCarSize, false);
}

bool Ride::Story(DWORD v) {
    DWORD t = Read(game->traffic_ptr), a = t ? Read(t + kCases) : 0, end = t ? Read(t + kCases + 4) : 0;
    if (!a || end < a || end - a > 4096) return false;
    for (; a < end; a += 4) {
        DWORD c = Read(a);
        if (c && Read(c) == game->case_car && EventLinked(Read(c + kLive)) == v) return true;
    }
    return false;
}
bool Ride::Usable(DWORD v) {
    return InWorld(game->cars, v) && BodyOfCar(v) && Empty(v) && (Read(v + kLies - 1) >> 8 & 0xFF) <= 1 && (!Read(v + kAI) || (Fast(v) < 0.5f && Story(v)));
}
DWORD Ride::Pick(const float* me, DWORD in, const float* at, const char* want, bool same, float* score) {
    DWORD m = Read(game->cars.cars_ptr), a = m ? Read(m + 0x20C) : 0, end = m ? Read(m + 0x210) : 0, best = 0;
    *score = 1e9f;
    near_ = {};
    for (int i = 0; a && a < end && i < 1000; a += 4, i++) {
        DWORD v = Read(a);
        if (!v || v == in || !IsCar(v)) continue;
        float d = Away(CarMatrix(v) + 12, at);
        if (d > kSearch && (v != car || same)) continue;
        near_.all++;
        if (!Empty(v)) { near_.people++; continue; }
        if (Read(v + kAI) && (Fast(v) >= 0.5f || !Story(v))) { near_.game++; continue; }
        if (!BodyOfCar(v)) { near_.body++; continue; }
        if ((Read(v + kLies - 1) >> 8 & 0xFF) > 1) { near_.side++; continue; }
        char type[kTypeSize];
        TypeOf(v, type);
        bool other = strcmp(type, want);
        if (same && (other || v == mine)) continue;
        if (numbers && v != car && d > 4 && numbers->of(numbers->me, v)) { near_.game++; continue; }
        if (v != car && d > 5 && (v == mine || (other && Away(CarMatrix(v) + 12, me) < 15))) { near_.yours++; continue; }
        float s = (v == car ? -1 : d) + (other ? kSearch : 0);
        if (s < *score) { *score = s; best = v; }
    }
    return best;
}

DWORD Ride::Twin(DWORD in, const float* at) {
    DWORD m = Read(game->cars.cars_ptr), a = m ? Read(m + 0x20C) : 0, end = m ? Read(m + 0x210) : 0, best = 0;
    float near_by = 4;
    if (!numbers || !numbers->clear) return 0;
    for (int i = 0; a && a < end && i < 1000; a += 4, i++) {
        DWORD v = Read(a);
        if (!v || v == in || !IsCar(v) || !numbers->of(numbers->me, v)) continue;
        const float* p = CarMatrix(v) + 12;
        float d = Away(p, at);
        char type[kTypeSize];
        TypeOf(v, type);
        if (d >= near_by || fabsf(p[1] - at[1]) > 3 || strcmp(type, last.type)) continue;
        near_by = d;
        best = v;
    }
    if (best && !Usable(best)) numbers->clear(numbers->me, best);
    return best && Usable(best) ? best : 0;
}
DWORD Ride::TypeNamed(const char* name) {
    DWORD m = Read(game->cars.cars_ptr), a = m ? Read(m + 0x18) : 0, end = m ? Read(m + 0x1C) : 0;
    if (!a || end < a || end - a > 4096) return 0;
    for (; a < end; a += 4) {
        DWORD t = Read(a);
        char kind[60], is[60];
        ClassOf(t, kind, sizeof kind);
        if (strcmp(kind, "VehicleType")) continue;
        What(t, is, sizeof is);
        if (!strcmp(is, name)) return t;
    }
    return 0;
}
bool Ride::Ask(DWORD c, DWORD type, const char* name, double now) {
    typedef void(__stdcall * Fn)(DWORD, DWORD);
    memcpy(fetched_was, (void*)(c + kStart), 64);
    fetched_was[64] = *(BYTE*)(c + kSpawned);
    memcpy((void*)(c + kStart), last.m, 64);
    *(BYTE*)(c + kSpawned) = 1;
    fetched = c;
    fetch_at = now;
    fetch_said = fetch_seen = false;
    fetch_typed = type != 0;
    DWORD was = EventLinked(Read(c + kCaseType));
    BYTE extra = *(BYTE*)(c + kExtra);
    if (type && type != was) {
        SetLink(game->set_link, c + kCaseType, type);
        *(BYTE*)(c + kExtra) = 0;
    }
    ((Fn)game->spawn)(c, Read(c + kForce) & 0xFF);
    if (type && type != was) {
        SetLink(game->set_link, c + kCaseType, was);
        *(BYTE*)(c + kExtra) = extra;
    }
    Log("  so the game is asked for one: %s%s%s", name, type ? " as a " : "", type ? last.type : "");
    return true;
}
bool Ride::Better(DWORD now_in, double now) {
    char type[kTypeSize] = "";
    if (now_in) TypeOf(now_in, type);
    if (!strcmp(type, last.type) || !strcmp(no_type, last.type)) return false;
    if (strcmp(want_type, last.type)) { memcpy(want_type, last.type, sizeof want_type); want_at = now; }
    if (now - want_at < kWaits) return true;
    Log("  the game did not give a %s within %.0f seconds%s", last.type, kWaits, now_in ? ", so another one has to do" : "");
    memcpy(no_type, last.type, sizeof no_type);
    if (fetched && !EventLinked(Read(fetched + kLive))) { Return(); fetch_at = now - 25; }
    return false;
}
void Ride::Fetch(double now, const char* want_car) {
    static const char* const kNames[] = {"Detective_Buick", "Kelsos_Chevrolet", "Galloways_Pontiac", "Earles_Cadillac", "Biggs_Hudson"};
    if (fetched) {
        DWORD v = EventLinked(Read(fetched + kLive));
        if (want_car && v && Empty(v) && v != mine) {
            char type[kTypeSize];
            TypeOf(v, type);
            if (strcmp(type, want_car)) { Return(); fetch_at = now - 28.5; fetch_seen = false; return; }
        }
        if (fetch_seen && (!v || (Empty(v) && !Usable(v)))) {
            Log(v ? "  the car that was asked for cannot be used any more" : "  the car that was asked for is gone");
            Return();
            fetch_at = now - 25;
            fetch_seen = false;
            return;
        }
        if (now - fetch_at > 20 && !EventLinked(Read(fetched + kLive)) && !fetch_said) {
            fetch_said = true;
            Log("  the car that was asked for did not come within 20 seconds");
        }
        return;
    }
    if (fetch_at && now - fetch_at < 30) return;
    fetch_at = now;
    DWORD type = want_car ? TypeNamed(want_car) : 0;
    if (want_car && !type) {
        Log("  your game does not know a %s", want_car);
        memcpy(no_type, last.type, sizeof no_type);
        fetch_at = now - 30;
        return;
    }
    DWORD t = Read(game->traffic_ptr), first = t ? Read(t + kCases) : 0, end = t ? Read(t + kCases + 4) : 0;
    if (!first || end < first || end - first > 4096) return;
    for (const char* want : kNames)
        for (DWORD a = first; a < end; a += 4) {
            DWORD c = Read(a);
            char name[60] = "";
            if (!c || Read(c) != game->case_car) continue;
            What(c, name, sizeof name);
            if (strcmp(name, want) || Read(c + kSpawned) & 0xFF || Read(c + kAsked) & 0xFF || EventLinked(Read(c + kLive)) || !EventLinked(Read(c + kCaseType))) continue;
            Ask(c, type, name, now);
            return;
        }
    Log("  and the game has none to give in this case");
    if (want_car) memcpy(no_type, last.type, sizeof no_type);
}
void Ride::Return() {
    typedef void(__stdcall * Fn)(DWORD, DWORD);
    DWORD c = fetched, t = Read(game->traffic_ptr), a = t ? Read(t + kCases) : 0, end = t ? Read(t + kCases + 4) : 0;
    fetched = 0;
    if (!c || end - a > 4096) return;
    for (; a < end; a += 4)
        if (Read(a) == c && Read(c) == game->case_car) {
            memcpy((void*)(c + kStart), fetched_was, 64);
            *(BYTE*)(c + kSpawned) = fetched_was[64];
            ((Fn)game->despawn)(c, 1);
            Log("The car that was asked for is given back");
            return;
        }
}

const char* Ride::Ready(DWORD player, DWORD in, int my_seat) {
    const float* at = last.m + 12;
    if (last.seat) {
        DWORD c = in && !my_seat ? in : mine;
        if (!c || !InWorld(game->cars, c)) return "your friend sits in a car that you do not have";
        if (!HasSeat(c, last.seat) || Sitting(c, last.seat)) return "the seat next to you is not free";
        car = c;
        return 0;
    }
    if (far_away && Away(Pos(player), at) > kNear) return "your friend drives too far away from you";
    far_away = false;
    float score;
    double now = game->clock() / 1000;
    DWORD c = numbers && last.number ? numbers->give(numbers->me, last.number) : 0;
    if (c && (c == in || !Usable(c))) c = 0;
    if (!c) c = Twin(in, at);
    if (!c) c = Pick(Pos(player), in, at, last.type, false, &score);
    if (!c && (told_at == 0 || now - told_at > 10))
        Log("No empty car near your friend. Within %.0f m: %d cars, %d with people in them, %d driven by the game, %d without a body, %d lying on their side, %d yours or next to you", kSearch, near_.all, near_.people,
            near_.game, near_.body, near_.side, near_.yours);
    if (Away(Pos(player), at) < kAsks && Better(c, now)) {
        Fetch(now, last.type);
        if (strcmp(no_type, last.type)) return "a car like theirs is not there yet";
    }
    if (!c) {
        if (Away(Pos(player), at) < kAsks) Fetch(now, 0);
        return "a car for them is not there yet";
    }
    float d = Away(CarMatrix(c) + 12, at);
    bool put = d > 2 || fabsf(Turned(Heading(CarMatrix(c)) - Heading(last.m))) > 0.5f;
    if (put && !in && Away(Pos(player), at) < 4) return "step aside, your friend's car has to stand where you are";
    car = c;
    return 0;
}

void Ride::Out(DWORD person, const float* spot) {
    alignas(16) float to[16] = {};
    float h = car && InWorld(game->cars, car) ? Heading(CarMatrix(car)) : 0;
    to[0] = to[10] = cosf(h);
    to[2] = -sinf(h);
    to[8] = sinf(h);
    to[5] = to[15] = 1;
    memcpy(to + 12, spot, 12);
    StandUp(game->stand, person);
    Place(people, person, to);
}
void Ride::Beside(DWORD of, float side, float up, float* spot) {
    const float* m = CarMatrix(of);
    spot[0] = m[12] + 1.9f * side * m[0];
    spot[1] = m[13] + up;
    spot[2] = m[14] + 1.9f * side * m[2];
}
void Ride::Free(DWORD partner, const float* spot, const char* why) {
    Log("The partner gets out of the car: %s", why);
    if (partner && partner == who && Read(partner + 0x18C) == partner + 0x1CC4) {
        float at[3];
        DWORD in = CarOf(partner);
        if (in && InWorld(game->cars, in)) Beside(in, 1, height ? height : 0.2f, at);
        else memcpy(at, Pos(partner), 12);
        Out(partner, spot ? spot : at);
        if (!seat && in == car) Leave();
    }
    who = 0;
    told = 0;
}
bool Ride::GetOut(DWORD partner) {
    if (!partner || partner != who || CarOf(partner) != car || !BodyOfCar(car) || Fast(car) > 1.5f) return false;
    *(BYTE*)(partner + kInCar + kOutHow) |= 4;
    *(float*)(partner + kInCar + kOutIn) = 0;
    leave_at = game->clock() / 1000;
    Log("The partner gets out of the car by himself");
    return true;
}
bool Ride::Leaving(DWORD partner, double now) {
    if (!leave_at) return false;
    if (partner != who || !car || !InWorld(game->cars, car)) { leave_at = 0; return false; }
    bool out = GettingOut(partner), in = !out && CarOf(partner) == car;
    if (Read(partner + 0x18C) == partner + 0x1A60) {
        walked_out++;
        Log("  he is out after %.1f s", now - leave_at);
        who = 0;
        told = 0;
        leave_at = 0;
        return false;
    }
    if (now - leave_at > (in ? 4 : 8)) {
        leave_at = 0;
        Free(partner, 0, "he did not get out by himself");
        return false;
    }
    if (!seat && BodyOfCar(car) && Away(CarMatrix(car) + 12, rest + 12) < 8) {
        bool moved;
        HandBrake(car);
        Steer(game->cars, car, BodyOfCar(car), Stay(rest), sign, &moved);
    }
    return true;
}
bool Ride::Clear(const float* at, DWORD but) {
    DWORD g = Read(game->cars.cars_ptr), a = g ? Read(g + 0x20C) : 0, end = g ? Read(g + 0x210) : 0;
    for (; a && a < end; a += 4) {
        DWORD v = Read(a);
        if (v && v != but && IsCar(v) && Away(CarMatrix(v) + 12, at) < 3.5f) return false;
    }
    return true;
}
bool Ride::Sweep(DWORD player, const float* at, float most, DWORD but) {
    DWORD g = Read(game->cars.cars_ptr), a = g ? Read(g + 0x20C) : 0, end = g ? Read(g + 0x210) : 0, found = 0;
    for (; a && a < end; a += 4) {
        DWORD v = Read(a);
        if (!v || v == but || v == mine || !IsCar(v) || (player && CarOf(player) == v)) continue;
        float d = Away(CarMatrix(v) + 12, at);
        if (d >= most || (Read(v + kKind) & 0xFF) != 2 || (Read(v + kUsers - 2) >> 16 & 0xFF) || Read(v + 0x1344) || Read(v + 0x1348) || !MayGo(game->may_go, Read(v + kAI))) continue;
        most = d;
        found = v;
    }
    if (!found) return false;
    if (cleared++ < 10) Log("  a street car stands in the way of your friend's car, %.1f m from it, so it is taken off the street", most);
    RemoveCar(game->remove, found);
    return true;
}
void Ride::Unblock(DWORD player, float off, double now) {
    if (off < 1.5f || now - seat_at < 2) { block_at = now; return; }
    if (now - block_at < 0.4 || now - unblock_at < 0.5) return;
    if (Sweep(player, CarMatrix(car) + 12, 7, car)) { unblock_at = block_at = now; return; }
    if (now - block_at < 0.8 || Away(Pos(player), last.m + 12) < 4 || !Clear(last.m + 12, car)) return;
    unblock_at = put_at = now;
    if (passed++ < 10) Log("  something holds your friend's car up, %.1f m behind, so it is put past it", off);
    PlaceCar(game->cars, car, last.m);
}
void Ride::Drop(DWORD player, DWORD partner, const char* why) {
    if (!game) return;
    leave_at = 0;
    if (who) Free(partner, 0, why);
    DWORD in = player ? CarOf(player) : 0;
    if (in && in == car && Read(player + kSeatOf)) {
        float at[3];
        Beside(in, came, height, at);
        Out(player, at);
        Log("You get out too");
    }
    if (fetched && CarOf(player) != EventLinked(Read(fetched + kLive))) Return();
}

void Ride::Key(DWORD player, DWORD in, int my_seat) {
    if (in && my_seat) {
        if (Fast(in) > 3) { Log("F6: wait until the car stands still"); return; }
        float at[3];
        Beside(in, came ? came : 1, height, at);
        Out(player, at);
        Log("F6: you get out");
        return;
    }
    if (in) { Log("F6: you are at the wheel. Your friend can press F6 next to your car to get in"); return; }
    if (!player || !who || seat || !car) { Log("F6: your friend is not driving a car near you"); return; }
    const float *p = Pos(player), *m = CarMatrix(car);
    float d = Away(p, m + 12);
    if (d > 8) { Log("F6: your friend's car is %.0f m away, go closer than 8", d); return; }
    if (Read(player + 0x18C) != player + 0x1A60) { Log("F6: only while you are on foot"); return; }
    int free = 0;
    for (int i = 1; i < 4 && !free; i++) if (HasSeat(car, i) && !Sitting(car, i)) free = i;
    if (!free) { Log("F6: there is no free seat"); return; }
    came = (p[0] - m[12]) * m[0] + (p[2] - m[14]) * m[2] < 0 ? -1.0f : 1.0f;
    height = p[1] - m[13];
    bool ok = SeatIn(game->seat, player, car, free);
    Log(ok ? "F6: you ride along with your friend, seat %d. F6 again gets you out" : "F6: the game did not give you seat %d", free);
}

void Ride::Follow(DWORD player, bool inside, double now, float dt) {
    double silent = now - heard;
    DWORD body = BodyOfCar(car);
    if (silent > 2) {
        if (body && silent < 2.5) Leave();
        return;
    }
    if (!body) {
        asleep++;
        if (now - body_at > 1 && now - put_at > 1) {
            put_at = now;
            placed++;
            PlaceCar(game->cars, car, last.m);
        }
        return;
    }
    body_at = now;
    if (Read(car + kAI)) {
        if (!drivers++) Log("  the game put its own driver in their car, so that one is taken out again");
        NoDriver(game->no_driver, Read(game->drivers_ptr), car);
    }
    if (!OnRails(car)) Rails(game->cars, car, true);
    railed = car;
    if (!strcmp(car_type, last.type) && Paint(game->paint, game->shade, car, last.colour)) {
        painted++;
        Log("  their car gets the paint of theirs, number %d", last.colour);
    }
    theirs.Step(CarMatrix(car), body, dt);
    double turn = own.Turn() ? own.Turn() : theirs.Turn();
    if (fabs(turn) > 0.5 && (turn < 0) != (sign < 0)) {
        sign = -sign;
        Log("  the cars count their turns the other way round (%.2f), so do we now", turn);
    }
    float t = (float)(now - shift - kBehind), end = road.Length();
    Want w = road.At(t < end ? t : end);
    float over = t - end;
    if (over > 0) {
        float o = over < 0.3f ? over : 0.3f;
        for (int i = 0; i < 3; i++) w.at[i] += w.speed[i] * o;
        w.heading = Turned(w.heading + w.turn * o);
        if (over > 0.3f) { memset(w.speed, 0, sizeof w.speed); w.turn = 0; }
    }
    const float* m = CarMatrix(car);
    float fast = sqrtf(w.speed[0] * w.speed[0] + w.speed[2] * w.speed[2]), off = Away(m + 12, w.at);
    bool moved, stands = fast < 0.3f;
    if (stands) {
        if (have_seen) {
            stood += dt;
            slid += Away(m + 12, seen);
            hopped += fabsf(m[13] - seen[1]);
        }
        memcpy(seen, m + 12, 12);
    }
    have_seen = stands;
    floating += Floats(body);
    if (stands) HandBrake(car); else Press(car, last);
    Steer(game->cars, car, body, w, sign, &moved);
    if (!moved && now - put_at > 1) {
        put_at = now;
        placed++;
        Log("  their car: %.1f m off, so putting it where it should be", off);
        PlaceCar(game->cars, car, last.m);
    }
    Unblock(player, off, now);
    steered += dt;
    if (inside) along += dt;
    if (now - seat_at > 3) {
        frames++;
        sum += off;
        wide += off > 2;
        if (off > worst) worst = off;
        if (fabsf(m[13] - w.at[1]) > high) high = fabsf(m[13] - w.at[1]);
    }
    if (now - said >= 5) {
        said = now;
        Log("  their car: %.2f m off, %.2f m too high, %.0f km/h, really %.0f, %.0f m from you, kind of motion %lu%s", off, m[13] - w.at[1], fast * 3.6f, 3.6f * Fast(car), Away(Pos(player), m + 12), Read(body + 0xD8) & 0xFF, inside ? ", you ride along" : "");
    }
}

void Ride::Leave() {
    if (!car || !InWorld(game->cars, car)) return;
    HandBrake(car);
    Halt(game->cars, car);
}
void Ride::Settle(double now, float dt) {
    if (!settle) return;
    if (!car || !Usable(car)) { settle = 0; return; }
    if (now >= settle) { settle = 0; Leave(); return; }
    Want w = Stay(rest);
    bool moved;
    DWORD body = BodyOfCar(car);
    if (!OnRails(car)) Rails(game->cars, car, true);
    railed = car;
    theirs.Step(CarMatrix(car), body, dt);
    Steer(game->cars, car, body, w, sign, &moved);
    const float* m = CarMatrix(car);
    if (!moved || (Away(m + 12, w.at) < 0.05f && fabsf(Turned(w.heading - Heading(m))) < 0.02f && fabsf(m[13] - w.at[1]) < (Floats(body) ? 0.05f : 9))) { settle = 0; Leave(); }
}
void Ride::Park(DWORD player, DWORD in, double now) {
    if (!player || now - left_heard > 5 || now < park_wait || now - park_at < 0.5) return;
    park_at = now;
    const float *at = left.m + 12, *me = Pos(player);
    if (Away(me, at) > kParks) return;
    char type[kTypeSize] = "";
    if (car) TypeOf(car, type);
    if (!car || car == in || car == mine || strcmp(type, car_type) || !Usable(car)) {
        if (now - there_at < 5) return;
        float score;
        DWORD c = Pick(me, in, at, left.type, true, &score);
        if (!c) {
            if (!park_said) Log("Your friend's parked %s is not on your street", left.type);
            park_said = true;
            return;
        }
        car = c;
        memcpy(car_type, left.type, sizeof car_type);
    }
    if (Paint(game->paint, game->shade, car, left.colour)) painted++;
    const float* m = CarMatrix(car);
    float d = Away(m + 12, at);
    bool near_me = Away(me, m + 12) < 6 || Away(me, at) < 4;
    there_at = now;
    if (d < 0.15f && fabsf(Turned(Heading(m) - Heading(left.m))) < 0.05f) return;
    if (d < 8) {
        if (near_me && d > 1 && now - out_at > 6) return;
        memcpy(rest, left.m, sizeof rest);
        settle = now + 1;
        return;
    }
    if (near_me || Fast(car) > 1) return;
    if (!Clear(at, car)) {
        Sweep(player, at, 3.5f, car);
        return;
    }
    parked++;
    Log("Your friend's parked %s stood %.1f m off, so it is put where they left it", left.type, d);
    PlaceCar(game->cars, car, left.m);
}

bool Ride::Frame(DWORD player, DWORD partner, bool can, bool free, const float* on_foot, bool key, bool left_car) {
    if (!game) return false;
    double now = game->clock() / 1000;
    float dt = (float)(now - before);
    before = now;
    if (dt > 0.2f) dt = 0.2f;
    DWORD in = player ? CarOf(player) : 0;
    int my_seat = in ? (int)Read(player + kSeatOf) : 0;
    if (in && !my_seat) {
        if (mine != in) TypeOf(in, mine_type);
        mine = in;
        own.Step(CarMatrix(in), BodyOfCar(in), dt);
    }
    if (mine && mine != in && (!InWorld(game->cars, mine) || Away(CarMatrix(mine) + 12, mine_at) > 3)) mine = 0;
    if (mine) memcpy(mine_at, CarMatrix(mine) + 12, 12);
    if (in && in == car) park_wait = now + 10;
    if (who && who != partner) {
        Log("The partner is not in the car any more: they changed or are gone");
        who = 0;
    }
    if (fetched && !fetch_seen && EventLinked(Read(fetched + kLive))) fetch_seen = true;
    if (car && !InWorld(game->cars, car)) {
        if (who) Free(partner, on_foot, "the car is gone");
        car = 0;
        theirs = {};
    }
    if (railed && !Moves(railed)) {
        if (InWorld(game->cars, railed)) Rails(game->cars, railed, false);
        railed = 0;
    }
    if (key) Key(player, in, my_seat);
    if (Leaving(partner, now)) return true;
    if (who && CarOf(who) != car && now - seat_at > 1) {
        Log("The game took the partner out of the car");
        who = 0;
        tried = now;
    }
    if (who && in == car && !my_seat && !seat) {
        Free(partner, 0, "you took the wheel");
        tried = now;
    }
    if (who && (on_foot || left_car) && now - heard > 0.3) {
        if (!seat) {
            memcpy(rest, last.m, sizeof rest);
            settle = now + 2;
            out_at = now;
        } else {
            memcpy(rest, CarMatrix(car), sizeof rest);
        }
        if (player && Away(Pos(player), Pos(partner)) < 100 && GetOut(partner)) return true;
        if (on_foot) Free(partner, on_foot, "your friend is on foot");
    }
    if (!who) {
        Settle(now, dt);
        if (can) Park(player, in, now);
    }
    if (who && now - heard > 60) Free(partner, 0, "nothing from your friend for a minute");
    if (who && !seat && player && Away(Pos(player), last.m + 12) > kFar) {
        far_away = true;
        Free(partner, 0, "your friend drove too far away");
    }
    if (changed || (who && last.seat != seat)) {
        if (who && partner) { Free(partner, 0, "your friend changes to another one"); tried = 0; }
        if (changed) car = 0;
        changed = false;
    }
    if (who) {
        if (seat) rode += dt;
        else Follow(player, in == car, now, dt);
        return true;
    }
    if (!any || now - heard > 1 || on_foot || !can || !player || !partner || now - tried < 2 || seated >= 200) return false;
    if (const char* no = Ready(player, in, my_seat)) {
        if (no != told || (!far_away && now - told_at > 10)) {
            Log("Your friend is in a car, but %s", no);
            told_at = now;
        }
        told = no;
        tried = now - 1.5;
        return false;
    }
    if (!free) return true;
    tried = now;
    seated++;
    seat = last.seat;
    char type[kTypeSize];
    TypeOf(car, type);
    if (!seat) {
        const float* m = CarMatrix(car);
        float d = Away(m + 12, last.m + 12);
        Log("Your friend drives a %s. Here it is the %s, %.1f m from there", last.type, type, d);
        if (d > 2 || fabsf(Turned(Heading(m) - Heading(last.m))) > 0.5f) {
            for (int i = 0; i < 3 && !Clear(last.m + 12, car) && Sweep(player, last.m + 12, 3.5f, car); i++) {}
            PlaceCar(game->cars, car, last.m);
        }
    } else {
        Log("Your friend rides along in your %s, seat %d", type, seat);
    }
    if (!SeatIn(game->seat, partner, car, seat)) {
        Log("  the game did not give the partner that seat");
        return false;
    }
    who = partner;
    told = 0;
    settle = leave_at = 0;
    want_type[0] = 0;
    have_seen = false;
    block_at = now;
    if (!seat) {
        memcpy(car_type, type, sizeof car_type);
        if (car == mine) mine = 0;
    }
    seat_at = said = body_at = put_at = now;
    theirs = {};
    return true;
}

void Ride::Numbers() {
    if (walked_out && game) Log("  the partner got out of a car by himself %d times", walked_out);
    if ((cleared || passed) && game) Log("  street cars taken out of the way of your friend's car: %d. Put past something: %d times", cleared, passed);
    if (parked && game) Log("  parked cars of your friend put back in their place: %d times", parked);
    if (!game || !got) return;
    Log("  cars: friend drove %.0f s, you rode along %.0f s of it, friend rode with you %.0f s. Messages %lu, lost %lu, late %lu", steered, along, rode, got, lost, late);
    if (frames) Log("  their car: average %.2f m off, worst %.2f, over 2 m in %.1f%% of the frames, put back %d times, no body in %lu frames", sum / frames, worst, 100.0 * wide / frames, placed, asleep);
    if (stood > 1) Log("  while your friend's car stood still, ours slid %.2f m and moved %.2f m up and down in %.0f s", slid, hopped, stood);
    if (frames) Log("  at most %.2f m too high or too low, without gravity in %.0f%% of the frames", high, 100.0 * floating / frames);
    Log("  the bodies' speed against the real one: yours %.3f, theirs %.3f. Turns: %.3f and %.3f", own.Speed(), theirs.Speed(), own.Turn(), theirs.Turn());
}
void Ride::Result() {
    if (!game || !got) return;
    if (steered < 300) Log("RESULT CARS: NOT FINISHED, your friend has to drive for 5 minutes near you, it was %.0f s", steered);
    else if (!frames || wide * 100.0 > frames) Log("RESULT CARS: NOT PASSED, over 2 m off in %.1f%% of the frames", frames ? 100.0 * wide / frames : 100.0);
    else Log("RESULT CARS: PASS on this PC");
}
