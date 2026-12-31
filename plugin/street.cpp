#include "street.h"
#include "calm.h"
#include "events.h"
#include "support.h"
#include <math.h>
#include <string.h>

static const DWORD kSeats = 0x11D0, kEachSeat = 0x24, kSitter = 0xE, kKind = 0x10DC, kUsers = 0x1356, kAI = 0x1340, kTypeOfCar = 0xB0;
static const DWORD kActor = 0xC8, kGeneric = 0x1BC, kKept = 0x1C4, kState = 0x18C, kOnFoot = 0x1A60, kSeated = 0x1B60, kFall = 0x1860, kDead = 0x1830, kInCar = 0x1CC4;
static const float kSend = 250, kShow = 250, kStreetPeople = 130, kEnter = 120, kLeave = 170, kRiders = 70;
static const double kForget = 6;
static const float kDoor = 5;

static float Away(const float* a, const float* b) { return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2])); }
static float Clamp(float x, float low, float high) { return x < low ? low : x > high ? high : x; }

extern "C" DWORD __cdecl CallAny(DWORD fn, const DWORD* regs, int n, const DWORD* args);
__asm__(".intel_syntax noprefix\n"
        ".globl _CallAny\n_CallAny:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "mov ecx, [ebp+16]\n mov edx, [ebp+20]\n"
        "1: test ecx, ecx\n jz 2f\n push dword ptr [edx+ecx*4-4]\n dec ecx\n jmp 1b\n"
        "2: mov ebx, [ebp+12]\n mov eax, [ebx]\n mov ecx, [ebx+4]\n mov edx, [ebx+8]\n mov esi, [ebx+12]\n mov edi, [ebx+16]\n"
        "call dword ptr [ebp+8]\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".att_syntax prefix\n");
struct Regs { DWORD a, c, d, s, i; };
template <typename... T> static DWORD Do(DWORD fn, Regs r, T... v) {
    DWORD args[] = {0, (DWORD)v...};
    return CallAny(fn, &r.a, (int)sizeof...(v), args + 1);
}
static DWORD Bits(float x) { DWORD v; memcpy(&v, &x, 4); return v; }
static BYTE& B(DWORD at) { return *(BYTE*)at; }

bool FindStreet(DWORD slide, const RideGame* ride, const Legs& legs, StreetGame* g) {
    static const struct { DWORD at; BYTE n, b[16]; } k[] = {
        {0xA589B0, 13, {0x55, 0x8B, 0x6C, 0x24, 0x08, 0x56, 0x57, 0x38, 0x85, 0xB4, 0x00, 0x00, 0x00}},
        {0xA58A40, 7, {0x55, 0x8B, 0x6C, 0x24, 0x08, 0x56, 0x57}},
        {0xA4F010, 16, {0x51, 0x8B, 0x4F, 0x38, 0x2B, 0x4F, 0x34, 0xB8, 0x67, 0x66, 0x66, 0x66, 0xF7, 0xE9, 0xC1, 0xFA}},
        {0xA5B9F0, 3, {0x56, 0x85, 0xD2}},
        {0xB5B3E0, 16, {0x53, 0x55, 0x8B, 0x6C, 0x24, 0x0C, 0x56, 0x8B, 0xF0, 0x8B, 0x86, 0xEC, 0x01, 0x00, 0x00, 0x57}},
        {0xB47020, 5, {0x80, 0x7C, 0x24, 0x04, 0x00}},
        {0xB4C7E0, 16, {0x51, 0x0F, 0xB6, 0x8E, 0xC4, 0x19, 0x00, 0x00, 0x8B, 0x86, 0xB0, 0x00, 0x00, 0x00, 0xC1, 0xE1}},
        {0xB46730, 16, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x44, 0x53, 0x8B, 0x5D, 0x08, 0xF6, 0x83, 0xC6}},
        {0xB46560, 16, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x80, 0xA6, 0x58, 0x11, 0x00, 0x00, 0xFB, 0x83, 0xEC, 0x1C}},
        {0xB44130, 16, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x8B, 0x86, 0x4C, 0x13, 0x00, 0x00, 0x83, 0xEC, 0x1C, 0x57}},
        {0xB4D3B0, 6, {0x8B, 0x86, 0xD0, 0x0F, 0x00, 0x00}},
        {0xA6F640, 16, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x54, 0x53, 0x8B, 0x5D, 0x08, 0x56, 0x57, 0x8B}},
        {0xA5E4D0, 16, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5D, 0x08, 0x56, 0x57, 0x8B}},
        {0x5853B0, 16, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x83, 0xEC, 0x0C, 0x53, 0x8B, 0x5D, 0x08, 0x80, 0xBB, 0xC4}},
        {0x5862B0, 16, {0x51, 0x53, 0x8B, 0x5C, 0x24, 0x0C, 0x56, 0x8B, 0xB3, 0xC8, 0x00, 0x00, 0x00, 0x83, 0xBE, 0xBC}},
        {0x57F0F0, 16, {0x51, 0x53, 0x8B, 0x5C, 0x24, 0x0C, 0x55, 0x56, 0x8B, 0x74, 0x24, 0x18, 0x8B, 0x96, 0xBC, 0x01}},
        {0x57EC40, 13, {0x0F, 0xB7, 0x01, 0xBA, 0xFF, 0xFF, 0x00, 0x00, 0x56, 0x57, 0x66, 0x3B, 0xC2}},
        {0xB447B0, 16, {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x81, 0xEC, 0x84, 0x00, 0x00, 0x00, 0x53, 0x56, 0x57, 0x89}},
        {0x52AD10, 5, {0x56, 0x8B, 0xF0, 0x84, 0xD2}},
        {0xB44680, 16, {0x51, 0x8B, 0x54, 0x24, 0x08, 0x56, 0x8D, 0x04, 0xC0, 0x57, 0x8D, 0xBC, 0x81, 0xD0, 0x11, 0x00}}};
    memset(g, 0, sizeof *g);
    g->ride = ride;
    g->legs = legs;
    DWORD* p = &g->cars_off;
    for (const auto& f : k) {
        if (memcmp((void*)(f.at + slide), f.b, f.n)) { Log("Street: the function at %06lx is not as expected", f.at); return false; }
        *p++ = f.at + slide;
    }
    g->traffic_ptr = 0x1526690 + slide;
    g->people_ptr = 0x15265F0 + slide;
    g->buses_ptr = 0x15265C0 + slide;
    g->queue_ptr = 0x15267C4 + slide;
    g->heads_ptr = 0x15266C8 + slide;
    g->links_ptr = 0x15264D4 + slide;
    g->actor = 0x112682C + slide;
    g->generic = 0x1126B0C + slide;
    g->near_ptr = 0x1526918 + slide;
    return legs.moves.set != 0;
}
bool TakeCalm(DWORD slide) {
    static const DWORD k[][2] = {
        {0x11556C4, 0x6869A0}, {0x115579C, 0x687B20}, {0x1155884, 0x688900}, {0x115597C, 0x6892B0}, {0x11555FC, 0x68A500}, {0x1155A54, 0x692920}, {0x1155B0C, 0x693CC0},
        {0x1155C34, 0x696930}, {0x1155D04, 0x697E50}, {0x1155DBC, 0x6994C0}, {0x115605C, 0x69A360}, {0x115630C, 0x69FF10}, {0x1157D8C, 0x6A3200}, {0x1156404, 0x6A3A70},
        {0x1154E54, 0x6A5360}, {0x11564E4, 0x6A4480}, {0x1157ABC, 0x6DF5F0}, {0x115660C, 0x6A7E90}, {0x1156714, 0x6A7E90}, {0x11568B4, 0x6A93B0}, {0x1156C84, 0x6AB710},
        {0x115698C, 0x6B04E0}, {0x1156BE4, 0x6C1270}, {0x1156D74, 0x6D40A0}, {0x1156E2C, 0x6CB530}, {0x1156F44, 0x6CBF10}, {0x1156FE4, 0x6CDD00}, {0x1157194, 0x6D0830},
        {0x115724C, 0x6D40A0}, {0x1157404, 0x6D2BA0}, {0x1157524, 0x6D4590}, {0x1157C1C, 0x6F2430}, {0x11575DC, 0x6D5AE0}, {0x1157694, 0x6D6640}, {0x115774C, 0x6D74C0},
        {0x1157804, 0x6D9570}, {0x11578DC, 0x6DA660}, {0x1157CD4, 0x6F2FB0}, {0x1157994, 0x6DAE10}};
    const int n = sizeof k / sizeof *k;
    DWORD at[n], is[n];
    for (int i = 0; i < n; i++) { at[i] = k[i][0] + slide; is[i] = k[i][1] + slide; }
    return InstallCalm(at, is, n);
}

void Street::Once(int what, const char* text) {
    if (!told[what]) Log("Street: %s", text);
    told[what] = true;
}
void Street::List::Read(DWORD from, DWORD to) {
    n = 0;
    SIZE_T got = 0;
    DWORD size = to - from;
    if (!from || to <= from || size > sizeof a || size % 4) return;
    if (ReadProcessMemory(GetCurrentProcess(), (void*)from, a, size, &got) && got == size) n = size / 4;
}
bool Street::List::Has(DWORD x) const {
    for (int i = 0; i < n; i++) if (a[i] == x) return true;
    return false;
}

void Street::Start() {
    const StreetGame* keep = game;
    memset(this, 0, sizeof *this);
    game = keep;
    next = 1;
}

DWORD Street::Hash(DWORD object) {
    if (!object) return 0;
    auto& h = hashes[(object >> 4) & 255];
    double now = game->ride->clock() / 1000;
    if (h.it != object || now - h.at > 20) {
        h.at = now;
        char name[120];
        What(object, name, sizeof name);
        h.it = object;
        h.hash = NameHash(name);
    }
    return h.hash;
}
void Street::FaceOf(const void* look, Face* f) {
    WORD link;
    DWORD head;
    memcpy(&link, look, 2);
    memcpy(&head, (const BYTE*)look + 4, 4);
    DWORD type = link == 0xFFFF ? 0 : EventLinked(link);
    *f = {Hash(type), type ? Hash(head) : 0, ((const BYTE*)look)[8], ((const BYTE*)look)[9]};
    if (!type) *f = {};
}

Street::Known* Street::Knows(Known* k, int most, DWORD it, DWORD type, const float* at, double now) {
    Known* old = 0;
    for (int i = 0; i < most; i++) {
        if (k[i].it == it) {
            if (now - k[i].seen < 0.7 && k[i].type == type && Away(k[i].at, at) < 40) return &k[i];
            old = &k[i];
            break;
        }
        if (now - k[i].seen > 1 && (!old || k[i].seen < old->seen)) old = &k[i];
    }
    if (!old) return 0;
    *old = {};
    old->it = it;
    old->type = type;
    old->id = next++;
    if (!next) next = 1;
    memcpy(old->at, at, 12);
    memcpy(old->told, at, 12);
    old->seen = now;
    old->named = old->spoke = -1e9;
    return old;
}
void Street::Post(const Link& l, StreetWord& w) {
    if (!w.Count()) return;
    Send(l, w.b, w.size, false);
    sent++;
    bytes += w.size;
    w.Begin(w.b[5], *(DWORD*)(w.b + 8));
}
static void SpeedOf(const float* at, const float* was, double dt, float* v) {
    for (int i = 0; i < 3; i++) v[i] = dt > 0.01 ? (float)((at[i] - was[i]) / dt) : 0;
}

void Street::SayCars(const Link& l, DWORD player, const float* them, const Ride* ride, double now) {
    DWORD vm = Read(game->ride->cars.cars_ptr);
    all.Read(vm ? Read(vm + 0x20C) : 0, vm ? Read(vm + 0x210) : 0);
    StreetWord at, are;
    DWORD clock = (DWORD)(unsigned long long)(now * 1000);
    at.Begin(CARS_AT, clock);
    are.Begin(CARS_ARE, clock);
    DWORD in = CarOf(player);
    cars_now = 0;
    for (int i = 0; i < all.n; i++) {
        DWORD v = all.a[i];
        if (!v || !IsCar(v) || (B(v + kKind) != 2 && B(v + kKind) != 3) || v == in || (ride && ride->who && v == ride->car)) continue;
        const float* m = CarMatrix(v);
        if (!(Away(m + 12, them) < kSend)) continue;
        DWORD type = *(DWORD*)(v + kTypeOfCar);
        Known* k = Knows(cars_, 160, v, type, m + 12, now);
        if (!k) continue;
        cars_now++;
        DWORD body = BodyOfCar(v);
        float speed[3], turn = Heading(m);
        if (body) memcpy(speed, CarSpeed(body), 12);
        else SpeedOf(m + 12, k->at, now - k->seen, speed);
        for (float& x : speed) if (!(fabsf(x) < 80)) x = 0;
        k->seen = now;
        memcpy(k->at, m + 12, 12);
        if (now - k->named > 2.5) {
            k->named = now;
            StreetCar c = {k->id, Hash(type), B(v + kColour), {}};
            for (int s = 0; s < 4; s++) {
                DWORD seat = v + kSeats + kEachSeat * s;
                if (!(B(seat + 0xC) & 2)) continue;
                DWORD who = EventLinked(*(WORD*)(seat + kSitter));
                DWORD actor = who && Read(who) == game->actor ? Read(who + kActor) : who;
                if (actor && Read(actor + kGeneric)) {
                    struct { WORD link, x; DWORD head; BYTE b[4]; } look = {0xFFFF, 0, 0, {0, 0xFF, 0, 0}};
                    Do(game->look, {}, &look, actor);
                    FaceOf(&look, &c.seat[s]);
                    Do(game->look_off, {0, (DWORD)&look, 0, 0, 0});
                } else {
                    FaceOf((void*)seat, &c.seat[s]);
                }
            }
            if (!are.Add(c)) { Post(l, are); are.Add(c); }
        }
        float fast = sqrtf(speed[0] * speed[0] + speed[2] * speed[2]);
        bool goes = fast > 0.2f || Away(m + 12, k->told) > 0.1f || fabsf(Turned(turn - k->turn)) > 0.03f;
        if (!goes && !k->went && now - k->spoke < 2) continue;
        k->went = goes;
        k->spoke = now;
        memcpy(k->told, m + 12, 12);
        k->turn = turn;
        StreetSpot s = {k->id, {m[12], m[13], m[14]}, turn, {m[4], m[5], m[6]}, {speed[0], speed[1], speed[2]}, (BYTE)(goes ? GOES : 0)};
        if (!at.Add(s)) { Post(l, at); at.Add(s); }
    }
    Post(l, are);
    Post(l, at);
}
void Street::SayPeople(const Link& l, const float* them, double now) {
    DWORD pm = Read(game->people_ptr);
    folk.Read(pm ? Read(pm + 0x14) : 0, pm ? Read(pm + 0x18) : 0);
    StreetWord at, are;
    DWORD clock = (DWORD)(unsigned long long)(now * 1000);
    at.Begin(PEOPLE_AT, clock);
    are.Begin(PEOPLE_ARE, clock);
    people_now = 0;
    for (int i = 0; i < folk.n; i++) {
        DWORD p = folk.a[i];
        if (!p || Read(p) != game->actor) continue;
        DWORD state = Read(p + kState) - p, actor = Read(p + kActor);
        const float* spot = Pos(p);
        if (state == kInCar || !actor || !(Away(spot, them) < kStreetPeople)) continue;
        DWORD type = Read(actor + kGeneric);
        if (!type) continue;
        Known* k = Knows(people_, 160, p, type, spot, now);
        if (!k) continue;
        people_now++;
        float speed[3], turn = Heading((const float*)(p + 0x1A0));
        SpeedOf(spot, k->at, now - k->seen, speed);
        for (int c = 0; c < 3; c++) k->v[c] = speed[c] = fabsf(speed[c]) < 12 ? speed[c] : 0;
        k->seen = now;
        memcpy(k->at, spot, 12);
        if (now - k->named > 2.5) {
            k->named = now;
            struct { WORD link, x; DWORD head; BYTE b[4]; } look = {0xFFFF, 0, 0, {0, 0xFF, 0, 0}};
            Do(game->look, {}, &look, actor);
            StreetMan m = {k->id, {}};
            FaceOf(&look, &m.face);
            Do(game->look_off, {0, (DWORD)&look, 0, 0, 0});
            if (m.face.type && !are.Add(m)) { Post(l, are); are.Add(m); }
        }
        float fast = sqrtf(speed[0] * speed[0] + speed[2] * speed[2]);
        BYTE how = (state == kFall || state == kDead ? LIES : 0) | (state == kSeated ? SITS : 0);
        bool goes = fast > 0.25f || Away(spot, k->told) > 0.1f || fabsf(Turned(turn - k->turn)) > 0.1f;
        if (!goes && !k->went && now - k->spoke < 2) continue;
        k->went = goes;
        k->spoke = now;
        memcpy(k->told, spot, 12);
        k->turn = turn;
        if (fast > 0.25f && !how) { how = GOES; turn = atan2f(speed[0], speed[2]); }
        else speed[0] = speed[2] = 0;
        StreetSpot s = {k->id, {spot[0], spot[1], spot[2]}, turn, {0, 1, 0}, {speed[0], 0, speed[2]}, how};
        if (!at.Add(s)) { Post(l, at); at.Add(s); }
    }
    Post(l, are);
    Post(l, at);
}
void Street::Say(const Link& l, DWORD player, const float* them, const Ride* ride) {
    double now = game->ride->clock() / 1000;
    if (!player || !them || !(Away(Pos(player), them) < kLeave + 60)) return;
    if (now - said_cars >= 0.1) {
        said_cars = now;
        SayCars(l, player, them, ride, now);
    } else if (now - said_people >= 0.2) {
        said_people = now;
        SayPeople(l, them, now);
    }
}
void Street::EmptyOut(DWORD v) {
    Do(game->empty, {0, 0, v, 0, 0}, 1);
    for (int i = 0; i < 4; i++) {
        DWORD who = EventLinked(*(WORD*)(v + kSeats + kEachSeat * i + kSitter)), actor = who && Read(who) == game->actor ? Read(who + kActor) : who;
        if (actor && CarOf(Read(actor + 0x1B4)) != v) Do(game->leave, {(DWORD)i, v, 0, 0, 0}, actor, 1);
    }
}
DWORD Street::Give(WORD id) {
    if (!id) return 0;
    for (Known& k : cars_) {
        if (k.id != id || !k.it || !InWorld(game->ride->cars, k.it) || *(DWORD*)(k.it + kTypeOfCar) != k.type) continue;
        TakeDriver(*game->ride, k.it);
        EmptyOut(k.it);
        gave++;
        Log("Your friend took a car off your street: its driver is out of it");
        return k.it;
    }
    return 0;
}

void Street::Clear(DWORD v) {
    TakeDriver(*game->ride, v);
    EmptyOut(v);
    gave++;
    Log("Your friend took a car off their street: here it is the very same one, and the people in it are out");
}

bool Street::Take(const BYTE* data, int size) {
    DWORD clock;
    int kind = StreetKind(data, size, &clock);
    if (!kind) return false;
    union { StreetSpot spots[kSpots]; StreetCar cars[kSpots]; StreetMan people[kSpots]; };
    int n = kind == CARS_ARE ? ReadCars(data, size, cars) : kind == PEOPLE_ARE ? ReadPeople(data, size, people) : ReadSpots(data, size, spots);
    if (n < 0) return false;
    double now = game->ride->clock() / 1000;
    if (!any || now - heard > 5) {
        base = clock;
        shift = 1e9;
        for (Car& c : car) c.t = -1e9;
        for (Man& m : man) m.t = -1e9;
    }
    any = true;
    heard = now;
    got++;
    double t = (int)(clock - base) / 1000.0;
    shift = now - t < shift ? now - t : shift + 0.00002;
    auto Slot = [&](auto* list, int most, WORD id) {
        auto* free_ = (decltype(list))0;
        for (int i = 0; i < most; i++) {
            if (list[i].used && list[i].id == id) return &list[i];
            if (!list[i].used && !free_) free_ = &list[i];
        }
        if (free_) {
            memset(free_, 0, sizeof *free_);
            free_->used = true;
            free_->id = id;
            free_->t = -1e9;
            free_->since = now;
        }
        return free_;
    };
    for (int i = 0; i < n; i++) {
        if (kind == CARS_ARE) {
            Car* c = Slot(car, kCars, cars[i].id);
            if (!c) continue;
            if (memcmp(c->is.seat, cars[i].seat, sizeof c->is.seat)) c->sat = false;
            c->is = cars[i];
            c->named = true;
            c->heard = now;
        } else if (kind == CARS_AT) {
            Car* c = Slot(car, kCars, spots[i].id);
            if (!c) continue;
            c->heard = now;
            if (t <= c->t) continue;
            double dt = t - c->t;
            c->turn = dt > 0.02 && dt < 0.5 ? Clamp(Turned(spots[i].heading - c->s.heading) / (float)dt, -2, 2) : 0;
            c->s = spots[i];
            c->t = t;
        } else if (kind == PEOPLE_ARE) {
            Man* m = Slot(man, kPeople, people[i].id);
            if (!m) continue;
            m->is = people[i];
            m->named = true;
            m->heard = now;
        } else {
            Man* m = Slot(man, kPeople, spots[i].id);
            if (!m) continue;
            m->heard = now;
            if (t <= m->t) continue;
            m->s = spots[i];
            m->t = t;
        }
    }
    return true;
}

void Street::Names(double now) {
    looked = now;
    memset(named, 0, sizeof named);
    auto Add = [&](int kind, DWORD it) {
        if (!it || named[kind] >= 1024) return;
        char name[120];
        What(it, name, sizeof name);
        names[kind][named[kind]++] = {NameHash(name), it};
    };
    DWORD vm = Read(game->ride->cars.cars_ptr), hm = Read(game->heads_ptr), wm = Read(game->links_ptr);
    static List l;
    if (vm) l.Read(Read(vm + 0x18), Read(vm + 0x1C)); else l.n = 0;
    for (int i = 0; i < l.n; i++) Add(0, l.a[i]);
    if (hm) l.Read(Read(hm + 0x1C), Read(hm + 0x20)); else l.n = 0;
    for (int i = 0; i < l.n; i++) Add(2, l.a[i]);
    DWORD from = wm ? Read(wm + 8) : 0, to = wm ? Read(wm + 0xC) : 0;
    if (from && to > from && to - from <= 65536 * 8) {
        const struct Entry { int count; DWORD it; }* e = (const Entry*)from;
        for (DWORD i = 0; i < (to - from) / 8; i++)
            if (e[i].count > 0 && Read(e[i].it) == game->generic) Add(1, e[i].it);
    }
    Log("Street: %d kinds of car, %d kinds of people and %d heads by name", named[0], named[1], named[2]);
}
DWORD Street::Find(DWORD hash, int kind, double now) {
    if (!hash) return 0;
    for (int again = 0; again < 2; again++) {
        for (int i = 0; i < named[kind]; i++) {
            if (names[kind][i].hash != hash) continue;
            char name[120];
            What(names[kind][i].it, name, sizeof name);
            if (NameHash(name) == hash) return names[kind][i].it;
            looked = 0;
            break;
        }
        if (looked && now - looked < 60) return 0;
        Names(now);
    }
    return 0;
}
bool Street::SetLook(void* look, const Face& f, double now) {
    DWORD type = Find(f.type, 1, now), head = Find(f.head, 2, now);
    if (!type || !head) { no_look++; return false; }
    Do(game->ride->set_link, {0, 0, type, 0, (DWORD)look});
    BYTE* b = (BYTE*)look;
    memcpy(b + 4, &head, 4);
    b[8] = f.body;
    b[9] = f.extra;
    return true;
}

bool Street::Busy(DWORD v, DWORD player, const Ride* ride) const { return v && ((player && CarOf(player) == v) || (ride && ride->Holds(v))); }
bool Street::Ours(const Car& c) const { return c.it && all.Has(c.it) && B(c.it + kKind) == 1 && B(c.it + kUsers) && *(DWORD*)(c.it + kTypeOfCar) && ((Street*)this)->Hash(*(DWORD*)(c.it + kTypeOfCar)) == c.is.type; }
bool Street::Ours(const Man& m) const {
    DWORD actor = m.it && folk.Has(m.it) ? *(DWORD*)(m.it + kActor) : 0;
    return actor && B(actor + kKept) && IsCalm(m.it);
}
WORD Street::NumberOf(DWORD v) const {
    for (const Car& c : car) if (v && c.used && c.it == v) return c.id;
    return 0;
}

void Street::Quiet() {
    DWORD tm = Read(game->traffic_ptr), bm = Read(game->buses_ptr), pm = Read(game->people_ptr);
    if (tm && B(tm + 0xB4)) { was[0] = true; Do(game->cars_off, {}, tm); B(tm + 0xB4) = 0; }
    if (tm && B(tm + 0xB5)) { was[1] = true; B(tm + 0xB5) = 0; Do(game->parked_off, {}, tm); }
    if (bm && B(bm + 0x54)) { was[2] = true; B(bm + 0x54) = 0; Do(game->buses_off, {0, 0, 0, 0, bm}, 0); }
    if (pm && B(pm + 0xC4)) { was[3] = true; B(pm + 0xC4) = 0; }
}
void Street::Loud() {
    DWORD tm = Read(game->traffic_ptr), bm = Read(game->buses_ptr), pm = Read(game->people_ptr);
    if (tm && was[0]) { Do(game->cars_off, {1, 0, 0, 0, 0}, tm); B(tm + 0xB4) = 1; }
    if (tm && was[1]) B(tm + 0xB5) = 1;
    if (bm && was[2]) B(bm + 0x54) = 1;
    if (pm && was[3]) B(pm + 0xC4) = 1;
    memset(was, 0, sizeof was);
}

static void Stand(const StreetSpot& s, float* m) {
    const float* u = s.up;
    float f[3] = {sinf(s.heading), 0, cosf(s.heading)};
    f[1] = u[1] > 0.1f ? -(f[0] * u[0] + f[2] * u[2]) / u[1] : 0;
    float n = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (float& x : f) x /= n;
    memset(m, 0, 64);
    m[0] = u[1] * f[2] - u[2] * f[1];
    m[1] = u[2] * f[0] - u[0] * f[2];
    m[2] = u[0] * f[1] - u[1] * f[0];
    memcpy(m + 4, u, 12);
    memcpy(m + 8, f, 12);
    memcpy(m + 12, s.at, 12);
    m[15] = 1;
}
DWORD Street::Same(const Car& c) {
    for (int i = 0; i < all.n; i++) {
        DWORD v = all.a[i];
        if (!v || !IsCar(v) || !(Away(CarMatrix(v) + 12, c.s.at) < 3) || fabsf(CarMatrix(v)[13] - c.s.at[1]) > 3 || !(B(v + 0x19C6) & 0x20)) continue;
        if (NumberOf(v) || Hash(*(DWORD*)(v + kTypeOfCar)) != c.is.type) return 1;
        return v;
    }
    return 0;
}
bool Street::MakeCar(Car& c, double now) {
    c.tried = now;
    DWORD type = Find(c.is.type, 0, now), vm = Read(game->ride->cars.cars_ptr), tm = Read(game->traffic_ptr);
    if (!type || !vm || !tm) { no_type++; c.tried = now + 10; return false; }
    DWORD v = Same(c);
    if (v == 1) return false;
    if (v) {
        if (Read(v + kAI)) TakeDriver(*game->ride, v);
        Do(game->busy, {v, 0, 0, 0, 0}, 1);
        c.lent = B(v + kKind) == 1;
        B(v + kKind) = 1;
        c.it = v;
        c.rests = c.loose = false;
        c.sat = c.lent;
        adopted++;
        return true;
    }
    DWORD model = Read(type + 0x24);
    if (!model || Read(model + 4) != 3) {
        DWORD queue = Read(game->queue_ptr);
        if (queue && (last_ask != type || now - asked_at > 4) && now - asked_at > 0.5) {
            alignas(16) DWORD nowhere[4] = {0x7F800000, 0x7F800000, 0x7F800000, 0x7F800000};
            last_ask = type;
            asked_at = now;
            asked++;
            Do(game->load, {0, type, 0, 0, 0}, queue, 0xC, nowhere, Bits(-1));
        }
        c.tried = now + 0.5;
        return false;
    }
    Once(0, "making the first car");
    if (Read(vm + 0x1EC) == Read(vm + 0x1F0)) Do(game->room, {0, 0, 0, 0, 0}, tm);
    v = Read(vm + 0x1EC) == Read(vm + 0x1F0) ? 0 : Do(game->make, {vm, 0, 0, 0, 0}, type);
    if (!v) {
        full++;
        c.tried = now + 2;
        if (!told_full) Log("Street: no room for more cars");
        told_full = true;
        return false;
    }
    alignas(16) float m[16];
    alignas(4) BYTE two[4] = {2, 0, 0, 0};
    Stand(c.s, m);
    B(v + kKind) = 1;
    Do(game->busy, {v, 0, 0, 0, 0}, 1);
    Paint(game->paint, game->ride->shade, v, c.is.colour);
    Do(game->place, {0, (DWORD)m, 0, 0, 0}, v, 0);
    Do(game->wake, {(DWORD)two, 0, 0, v, 0});
    Rails(game->ride->cars, v, true);
    Do(game->doors, {0, 0, 0, v, 0}, 1);
    Do(game->fresh, {0, 0, 0, v, 0});
    c.it = v;
    c.rests = c.sat = c.lent = c.loose = false;
    made_cars++;
    Once(1, "the first car stands");
    return true;
}
void Street::Seat(Car& c, double now) {
    c.sat = true;
    DWORD pm = Read(game->people_ptr), v = c.it;
    bool some = false, out = false;
    for (int i = 0; i < 4; i++) if (!c.is.seat[i].type && EventLinked(*(WORD*)(v + kSeats + kEachSeat * i + kSitter))) out = true;
    if (out) Unseat(v);
    for (int i = 0; i < 4; i++) {
        DWORD seat = v + kSeats + kEachSeat * i;
        DWORD who = EventLinked(*(WORD*)(seat + kSitter));
        if (!(B(seat + 0xC) & 2) || who) continue;
        if (!c.is.seat[i].type) { Do(game->look_off, {0, seat, 0, 0, 0}); continue; }
        if (SetLook((void*)seat, c.is.seat[i], now)) some = true;
        else Do(game->look_off, {0, seat, 0, 0, 0});
    }
    if (!some || !pm) return;
    Once(2, "putting the first people in a car");
    B(pm + 0xC4) = 1;
    Do(game->seats, {}, v, 0);
    B(pm + 0xC4) = 0;
    for (int i = 0; i < 4; i++) {
        DWORD who = EventLinked(*(WORD*)(v + kSeats + kEachSeat * i + kSitter)), actor = who && Read(who) != game->actor ? who : who ? Read(who + kActor) : 0;
        DWORD p = actor ? Read(actor + 0x1B4) : 0;
        if (!p || Read(p) != game->actor || IsCalm(p)) continue;
        Do(game->keep, {actor, 0, 1, 0, 0});
        Calm(p, true);
        made_people++;
        Once(3, "the first driver sits");
    }
}
void Street::Unseat(DWORD v) {
    for (int i = 0; i < 4; i++) {
        DWORD who = EventLinked(*(WORD*)(v + kSeats + kEachSeat * i + kSitter)), actor = who && Read(who) == game->actor ? Read(who + kActor) : who;
        DWORD p = actor ? Read(actor + 0x1B4) : 0;
        if (p) Calm(p, false);
    }
    EmptyOut(v);
}
void Street::GiveCar(Car& c) {
    DWORD v = c.it;
    c.it = 0;
    if (!v) return;
    if (c.lent) { Rails(game->ride->cars, v, false); Do(game->busy, {v, 0, 0, 0, 0}, 0); return; }
    Unseat(v);
    Do(game->busy, {v, 0, 0, 0, 0}, 0);
    Do(game->ride->remove, {v, 0, 0, 0, 0});
    given_cars++;
}
static bool Empty(DWORD v, const StreetCar& is) {
    for (int i = 0; i < 4; i++) if (is.seat[i].type || EventLinked(*(WORD*)(v + kSeats + kEachSeat * i + kSitter))) return false;
    return true;
}
void Street::Tell(const Car& c, const char* what) {
    DWORD v = c.it, body = BodyOfCar(v);
    Log("Street: %s. Car %d, Immobile %s, driveable %s, marks %02lx %02lx %02lx %02lx %02lx, motion %d, kind %d, users %d, of a story %d, %s at the wheel, %.1f m from you, %.2f m off", what, c.id, OnRails(v) ? "on" : "off",
        B(v + 0x135B) & 2 ? "yes" : "no", Read(v + 0x135B) & 0xFF, Read(v + 0x135E) & 0xFF, Read(v + 0x1158) & 0xFF, Read(v + 0x1126) & 0xFF, Read(v + 0x19C6) & 0xFF, body ? (int)(Read(body + 0xD8) & 0xFF) : -1,
        B(v + kKind), B(v + kUsers), Read(v + 0x1344) || Read(v + 0x1348), EventLinked(*(WORD*)(v + kSeats + kSitter)) ? "somebody" : "nobody", player_ ? Away(CarMatrix(v) + 12, Pos(player_)) : -1.0f, Away(CarMatrix(v) + 12, c.s.at));
}
bool Street::Loosen(Car& c, DWORD player, bool goes, float away, double now) {
    DWORD v = c.it, st = Read(player + 0x18C);
    const float* m = CarMatrix(v);
    bool foot = st == player + 0x1A60, gets_in = c.loose && st == player + 0x1CC4 && !CarOf(player), was_ = c.loose;
    bool astray = !goes && !gets_in && (Away(m + 12, c.s.at) > 1 || fabsf(Turned(c.s.heading - Heading(m))) > 0.4f);
    c.loose = gets_in ? away < 10 : !goes && !astray && now >= c.wait && (c.loose ? away < 9 : foot && away < 6);
    if (was_ && astray) {
        c.wait = now + 2;
        if (++pushed <= 12) Tell(c, "a car next to you was pushed away, so it goes back to its spot");
    }
    Rails(game->ride->cars, v, !c.loose);
    if (c.loose == was_) return gets_in && c.loose;
    c.rests = false;
    if (c.loose && ++loosened <= 40) Tell(c, "you are next to a car, so it can be driven");
    return gets_in && c.loose;
}
DWORD Street::Picks() const {
    DWORD slot = game->near_ptr ? Read(game->near_ptr) : 0;
    return slot ? Read(slot + 0x10) : 0;
}
// The loose car whose door the player stands at. It is only watched here, Loosen decides what is loose.
void Street::AtDoor(DWORD player, double now) {
    DWORD in = CarOf(player), st = Read(player + kState), pick = Picks();
    const Car *best = 0, *is = 0;
    float least = kDoor;
    for (const Car& c : car) {
        if (!c.used || !c.it || !Ours(c)) continue;
        if (c.it == pick) is = &c;
        float d = Away(CarMatrix(c.it) + 12, Pos(player));
        if (in || !c.loose || d >= least) continue;
        least = d;
        best = &c;
    }
    DWORD was_ = door;
    door = best ? best->it : 0;
    door_in = door && st == player + kInCar;
    if (door != was_ || st != player + kOnFoot) { door_at = now; door_told = false; }
    if (door && !door_told && now - door_at > 6) {
        door_told = true;
        if (++still <= 20) Tell(*best, pick == door ? "still outside, and the game picks it" : "still outside, and the game does not pick it");
    }
    if (!is || in) { picked = 0; return; }
    if (pick == picked && is->loose == picked_loose) return;
    picked = pick;
    picked_loose = is->loose;
    if (++picks <= 60) Log("Street: the game itself picks car %d as the one near you, Immobile %s", is->id, OnRails(pick) ? "on" : "off");
}
void Street::MoveCar(Car& c, DWORD player, double now, float dt) {
    DWORD v = c.it, body = BodyOfCar(v);
    float age = Clamp((float)(now - shift - c.t), 0, 0.4f), away = Away(CarMatrix(v) + 12, Pos(player));
    bool goes = c.s.how & GOES;
    StreetSpot s = c.s;
    if (goes) {
        float turn = c.turn * age, a = turn / 2, x = s.speed[0] * cosf(a) + s.speed[2] * sinf(a), z = s.speed[2] * cosf(a) - s.speed[0] * sinf(a);
        s.at[0] += x * age;
        s.at[1] += s.speed[1] * age;
        s.at[2] += z * age;
        s.heading = Turned(s.heading + turn);
    }
    if (Loosen(c, player, goes, away, now)) return;
    const float* m = CarMatrix(v);
    float off = Away(m + 12, s.at), wrong = fabsf(Turned(s.heading - Heading(m)));
    if (goes) {
        car_off += off * dt;
        car_time += dt;
        if (off > car_worst && now - c.put > 3) car_worst = off;
    }
    alignas(16) float to[16];
    if (!body) {
        if ((off > 0.1f || wrong > 0.03f) && now - c.put > (away > 80 ? 0.1 : 0)) {
            c.put = now;
            Stand(s, to);
            PlaceCar(game->ride->cars, v, to);
        }
        return;
    }
    if (!goes && off < 0.25f && wrong < 0.06f) {
        if (!c.rests) { HandBrake(v); Halt(game->ride->cars, v); }
        c.rests = true;
        return;
    }
    c.rests = false;
    Want w = {{s.at[0], s.at[1], s.at[2]}, {}, s.heading, goes ? c.turn : 0, {s.up[0], s.up[1], s.up[2]}};
    if (goes) memcpy(w.speed, s.speed, 12);
    bool moved;
    Steer(game->ride->cars, v, body, w, sign_, &moved);
    if (!moved) {
        c.put = now;
        placed_cars++;
        Stand(s, to);
        PlaceCar(game->ride->cars, v, to);
    }
}

bool Street::MakeMan(Man& m, double now) {
    m.tried = now;
    DWORD pm = Read(game->people_ptr);
    if (!pm) return false;
    alignas(16) float to[16];
    alignas(4) BYTE look[12] = {0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0, 0};
    Once(4, "making the first person");
    Stand(m.s, to);
    bool known = SetLook(look, m.is.face, now);
    DWORD type = Find(m.is.face.type, 1, now);
    B(pm + 0xC4) = 1;
    DWORD p = Do(game->person, {type, 0, 0, 0, 0}, pm, to, known ? (DWORD)look : 0, 1, 0, 0, 0);
    B(pm + 0xC4) = 0;
    if (known) Do(game->look_off, {0, (DWORD)look, 0, 0, 0});
    DWORD actor = p ? Read(p + kActor) : 0;
    if (!actor) { full++; m.tried = now + 2; return false; }
    Do(game->keep, {actor, 0, 1, 0, 0});
    Calm(p, true);
    m.it = p;
    m.walks = m.lies = false;
    m.fell = m.told = 0;
    m.put = now;
    made_people++;
    Once(5, "the first person stands");
    return true;
}
void Street::GiveMan(Man& m) {
    DWORD p = m.it, pm = Read(game->people_ptr), actor = p ? Read(p + kActor) : 0;
    m.it = 0;
    if (!p) return;
    Calm(p, false);
    if (!actor || !pm) return;
    Do(game->keep, {actor, 0, 0, 0, 0});
    Do(game->remove, {pm, 0, 0, 0, 0}, p);
    given_people++;
}
void Street::MoveMan(Man& m, double now, float dt) {
    DWORD p = m.it;
    const Legs& legs = game->legs;
    float fast = sqrtf(m.s.speed[0] * m.s.speed[0] + m.s.speed[2] * m.s.speed[2]), age = Clamp((float)(now - shift - m.t), 0, 0.5f);
    bool goes = m.s.how & GOES;
    float want[3] = {m.s.at[0], m.s.at[1], m.s.at[2]}, face[2] = {sinf(m.s.heading), cosf(m.s.heading)};
    if (goes) for (int i = 0; i < 3; i += 2) want[i] += m.s.speed[i] * age;
    const float* at = Pos(p);
    float off = Away(at, want), high = fabsf(at[1] - want[1]);
    man_off += off * dt;
    man_time += dt;
    if (off > man_worst && now - m.put > 3) man_worst = off;
    if (m.s.how & LIES) {
        if (Down(p)) { if (m.lies) StayDown(legs.moves, p); }
        else if (now - m.fell > 1) {
            m.fell = now;
            if (m.walks) StopWalk(legs, p);
            m.walks = false;
            m.lies = KnockDown(legs.moves, p);
            falls++;
        }
        return;
    }
    if (Down(p)) {
        if (*(float*)(p + 0x9E0) <= 0) return;
        if (!m.fell) m.fell = now;
        if (now - m.fell > 1.5) {
            GetUp(legs.moves, p);
            m.lies = false;
            m.fell = 0;
            m.put = now;
            if (!Down(p)) SetSpot(legs.moves, p, want);
        }
        return;
    }
    m.fell = 0;
    if (Read(p + kState) != p + kOnFoot || !LegsOk(p)) return;
    if ((off > 4 || high > 2.5f) && now - m.put > 0.5) {
        m.put = now;
        placed_people++;
        SetSpot(legs.moves, p, want);
        off = 0;
    }
    float slow = 0;
    if (goes) {
        float to[3] = {want[0] + m.s.speed[0] * 1.5f, want[1], want[2] + m.s.speed[2] * 1.5f};
        if (!m.walks || (now - m.told > 0.4 && Away(to, m.to) > 0.5f)) {
            m.told = now;
            m.walks = true;
            memcpy(m.to, to, 12);
            int gait = SpeedName(fast);
            GoTo(legs, p, to, gait == STAND ? WALK : gait, false);
        }
        slow = off > 0.6f ? (0.5f + 0.4f * fast) * dt : 0;
    } else {
        if (m.walks) StopWalk(legs, p);
        m.walks = false;
        slow = off > 0.3f ? 1.0f * dt : 0;
        TurnTo(p, face, (DWORD)(dt * 1000));
    }
    if (slow > 0) {
        float k = slow > off ? 1 : slow / off, to[3] = {at[0] + (want[0] - at[0]) * k, at[1], at[2] + (want[2] - at[2]) * k};
        SetSpot(legs.moves, p, to);
    }
}

void Street::Drop(const char* why) {
    if (!on) return;
    on = false;
    DWORD vm = Read(game->ride->cars.cars_ptr), pm = Read(game->people_ptr);
    all.Read(vm ? Read(vm + 0x1FC) : 0, vm ? Read(vm + 0x200) : 0);
    folk.Read(pm ? Read(pm + 0x14) : 0, pm ? Read(pm + 0x18) : 0);
    for (Man& m : man) if (m.used && Ours(m)) GiveMan(m);
    for (Car& c : car) {
        if (!c.used || !Ours(c)) continue;
        bool stays = c.it == door && (door_in || Empty(c.it, c.is));
        if (stays || Busy(c.it, player_, ride_)) { if (!c.lent) B(c.it + kKind) = 2; Do(game->busy, {c.it, 0, 0, 0, 0}, 0); }
        else GiveCar(c);
    }
    memset(car, 0, sizeof car);
    memset(man, 0, sizeof man);
    door = picked = 0;
    CalmNobody();
    Loud();
    Log("Your own street is back: %s", why);
}
void Street::Show(DWORD player, const float* them, const Ride* ride, bool can) {
    double now = game->ride->clock() / 1000;
    float dt = Clamp((float)(now - before), 0, 0.2f);
    before = now;
    player_ = player;
    ride_ = ride;
    sign_ = ride && ride->sign ? ride->sign : 1;
    bool fresh = any && now - heard < 5;
    float far_ = player && them ? Away(Pos(player), them) : on ? 0 : 1e9f;
    if (on && (!fresh || far_ > kLeave)) { Drop(fresh ? "your friend is far away" : "nothing comes about theirs"); return; }
    DWORD vm = Read(game->ride->cars.cars_ptr), pm = Read(game->people_ptr);
    if (!vm || !pm) return;
    if (!on) {
        if (!fresh || !player || !can || far_ > kEnter) return;
        on = true;
        Log("You see your friend's street now: their traffic and people, not your own. Before: %d cars in use, %d people", (int)(Read(vm + 0x200) - Read(vm + 0x1FC)) / 4, (int)(Read(pm + 0x18) - Read(pm + 0x14)) / 4);
    }
    DWORD keep[2] = {ride ? ride->car : 0, ride ? ride->mine : 0};
    if (keep[1] == keep[0]) keep[1] = 0;
    for (DWORD v : keep) if (v && InWorld(game->ride->cars, v)) Do(game->busy, {v, 0, 0, 0, 0}, 1);
    Quiet();
    for (DWORD v : keep) if (v && InWorld(game->ride->cars, v)) Do(game->busy, {v, 0, 0, 0, 0}, 0);
    if (!player) { door = 0; return; }
    all.Read(Read(vm + 0x1FC), Read(vm + 0x200));
    folk.Read(Read(pm + 0x14), Read(pm + 0x18));
    const float* me = Pos(player);
    if (sits && CarOf(player) != sits) sits = 0;
    AtDoor(player, now);
    Car* new_car = 0;
    Man* new_man = 0;
    float car_at = kShow, man_at = kStreetPeople;
    cars_now = people_now = waiting = 0;
    for (Car& c : car) {
        if (!c.used) continue;
        if (c.it && !Ours(c)) c.it = 0;
        bool gone = now - c.heard > kForget;
        if (c.it && Busy(c.it, player, ride)) {
            if (CarOf(player) == c.it && sits != c.it && !(ride && ride->Moves(c.it))) { sits = c.it; if (++got_in <= 20) Tell(c, OnRails(c.it) ? "you got into one of your friend's street cars, and it was not free" : "you got into one of your friend's street cars, and it was free"); }
            c.rests = c.loose = false;
            if (CarOf(player) == c.it && !(ride && ride->Moves(c.it))) Rails(game->ride->cars, c.it, false);
            if (!gone) continue;
            if (!c.lent) B(c.it + kKind) = 2;
            Do(game->busy, {c.it, 0, 0, 0, 0}, 0);
            c.it = 0;
        }
        if (gone && c.it && c.it == door && now - c.heard < kForget + 6) continue;
        if (gone) {
            if (c.it) GiveCar(c);
            c.used = false;
            continue;
        }
        if (!c.named || c.t < -1e8) continue;
        float d = Away(c.s.at, me);
        if (c.it) {
            cars_now++;
            if (Paint(game->paint, game->ride->shade, c.it, c.is.colour)) painted++;
            MoveCar(c, player, now, dt);
            if (!c.sat && d < kRiders && now - c.tried > 0.5) { c.tried = now; Seat(c, now); }
        } else if (waiting += d < kShow, can && d < car_at && now >= c.tried + 0.3) {
            car_at = d;
            new_car = &c;
        }
    }
    for (Man& m : man) {
        if (!m.used) continue;
        if (m.it && !Ours(m)) { Calm(m.it, false); m.it = 0; }
        if (now - m.heard > kForget) {
            if (m.it) GiveMan(m);
            m.used = false;
            continue;
        }
        if (!m.named || m.t < -1e8) continue;
        float d = Away(m.s.at, me);
        if (m.it) {
            people_now++;
            MoveMan(m, now, dt);
        } else if (can && d < man_at && now >= m.tried + 0.3) {
            man_at = d;
            new_man = &m;
        }
    }
    if (now - tried < 0.03) return;
    tried = now;
    if (new_car) MakeCar(*new_car, now);
    if (new_man) MakeMan(*new_man, now);
}
void Street::Numbers() {
    if (sent) Log("  your street for your friend: %d cars, %d people now, %lu messages, %.1f MB", cars_now, people_now, sent, bytes / 1048576.0);
    if (!got) return;
    Log("  your friend's street: %d cars and %d people now, made %d and %d, given back %d and %d, cars of your own used %d, painted %d", cars_now, people_now, made_cars, made_people, given_cars, given_people, adopted, painted);
    int odd = 0;
    for (const Car& c : car) {
        DWORD type = c.used && c.it ? Read(c.it + kTypeOfCar) : 0, first = type ? Read(type + 0x74) : 0, end = type ? Read(type + 0x78) : 0, n = B(c.it ? c.it + kColour : (DWORD)&odd);
        if (first && end > first && n < (end - first) / 128 && memcmp((void*)(c.it + 0x140), (void*)(first + 128 * n), 64)) odd++;
    }
    if (odd) Log("  %d cars have the right paint number but look different", odd);
    Log("  cars %.2f m off on average, worst %.1f, put back %d times. People %.2f m, worst %.1f, put back %d times, falls %d", car_time > 0 ? car_off / car_time : 0, car_worst, placed_cars,
        man_time > 0 ? man_off / man_time : 0, man_worst, placed_people, falls);
    if (loosened || got_in) Log("  you came next to a street car %d times and got into one %d times", loosened, got_in);
    Log("  %d cars wait for their kind. Kinds asked for %d times. Not known here: cars %d, looks %d. No room %d times", waiting, asked, no_type, no_look, full);
}
