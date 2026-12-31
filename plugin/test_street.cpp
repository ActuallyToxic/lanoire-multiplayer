#include "test_two.h"
#include "calm.h"
#include "events.h"

static BYTE* pool;
static const DWORD kPool = 0x2000000;
static DWORD used;
static DWORD New(int n) { DWORD a = ((DWORD)pool + 31 & ~31) + used; used += (n + 31) & ~31; if (used > kPool - 64) { printf("FAIL the made-up memory is full\n"); exit(1); } return a; }
static DWORD& D(DWORD a) { return *(DWORD*)a; }
static WORD& W(DWORD a) { return *(WORD*)a; }
static float* F(DWORD a) { return (float*)a; }
static void Wrong(const char* what) { printf("FAIL %s\n", what); bad++; }
static DWORD Kind(const char* name) {
    DWORD type = New(80), info = New(32), table = New(0x90);
    snprintf((char*)type + 8, 70, ".?AV%s@@", name);
    D(info + 12) = type;
    D(table) = info;
    return table + 4;
}
static DWORD Text_(const char* t) { DWORD a = New((int)strlen(t) + 1); strcpy((char*)a, t); return a; }

static const int kCarsMost = 75, kFolkMost = 100, kTypes = 8, kLooks = 6, kHeads = 12;
struct City {
    DWORD vm, tm, bm, pm, queue, hm, vm_at, tm_at, bm_at, pm_at, queue_at, hm_at, drivers, drivers_at;
    DWORD types[kTypes], looks[kLooks], heads[kHeads];
    double loads[kTypes], ms;
    DWORD plan[256];
    int plans, made, removed, people_made, people_removed, asked, no_room, painted, kicked;
};
static City city[2];
static DWORD links, links_at, linked, car_kind, look_kind, body_kind, dyn_kind, seat_kind, foot_kind, motion_kind;
static std::string script[2];

static WORD LinkTo(DWORD object) {
    if (!object) return 0xFFFF;
    WORD i = W(object + 6);
    if (i == 0xFFFF || !i) { i = (WORD)linked++; if (linked > 1500) { printf("FAIL too many links\n"); exit(1); } W(object + 6) = i; D(links + 8 * i + 4) = object; }
    D(links + 8 * i)++;
    return i;
}
static void Unlink(WORD& slot) {
    if (slot != 0xFFFF) { if (!D(links + 8 * slot)) Wrong("a link was let go too often"); else D(links + 8 * slot)--; }
    slot = 0xFFFF;
}
static void SetLinkTo(DWORD slot, DWORD object) { WORD& s = W(slot); if (s != 0xFFFF) Unlink(s); s = LinkTo(object); }
static int Size(DWORD at) { return (int)(D(at + 4) - D(at)) / 4; }
static bool Out(DWORD at, DWORD x) { for (DWORD a = D(at); a < D(at + 4); a += 4) if (D(a) == x) { D(a) = D(D(at + 4) - 4); D(at + 4) -= 4; return true; } return false; }
static bool In(DWORD at, DWORD x) { for (DWORD a = D(at); a < D(at + 4); a += 4) if (D(a) == x) return true; return false; }
static void Add(DWORD at, DWORD x) { D(D(at + 4)) = x; D(at + 4) += 4; }

static DWORD ActorOf(DWORD p) { return D(p + 0xC8); }
static DWORD Sitter(DWORD car, int s) { WORD l = W(car + 0x11DE + 36 * s); return l == 0xFFFF ? 0 : D(links + 8 * l + 4); }
static void OutOfSeat(DWORD p) {
    if (D(p + 0x18C) != p + 0x1CC4) return;
    DWORD car = D(links + 8 * W(p + 0x1CD4) + 4);
    for (int s = 0; s < 4; s++) if (Sitter(car, s) == ActorOf(p)) Unlink(W(car + 0x11DE + 36 * s));
    Unlink(W(p + 0x1CD4));
    D(p + 0x18C) = p + 0x1A60;
}
static void RemoveMan(City& c, DWORD p) {
    if (!Out(c.pm + 0x14, p)) { Wrong("a person was removed who is not there"); return; }
    OutOfSeat(p);
    DWORD a = ActorOf(p);
    *(BYTE*)(a + 0x1C4) = 0; D(a + 0x1BC) = 0; D(a + 0x1C) = 0;
    Add(c.pm + 0x34, p);
    c.people_removed++;
}
static DWORD MakePerson(City& c, DWORD type, const float* m, DWORD look) {
    if (!*(BYTE*)(c.pm + 0xC4)) return 0;
    if ((DWORD)m & 15) Wrong("a person's place is not on a 16-byte boundary");
    if (D(c.pm + 0x34) == D(c.pm + 0x38)) { c.no_room++; return 0; }
    DWORD p = D(D(c.pm + 0x34)), a = ActorOf(p);
    Out(c.pm + 0x34, p);
    D(a + 0x1BC) = look && W(look) != 0xFFFF ? D(links + 8 * W(look) + 4) : type ? type : c.looks[0];
    D(a + 0x1C) = look ? D(look + 4) : c.heads[0];
    if (!D(a + 0x1C)) Wrong("a person without a head");
    *(BYTE*)(a + 0x20) = look ? *(BYTE*)(look + 8) : 0;
    *(BYTE*)(a + 0x21) = look ? *(BYTE*)(look + 9) : 0xFF;
    *(BYTE*)(a + 0x1C4) = 0;
    memcpy((void*)(p + 0x1A0), m, 64);
    D(p + 0x18C) = p + 0x1A60;
    F(p + 0x9E0)[0] = 100;
    F(p + 0x2100)[3] = -1;
    Add(c.pm + 0x14, p);
    c.people_made++;
    return p;
}
static void SitIn(City&, DWORD p, DWORD car, int s) {
    OutOfSeat(p);
    if (Sitter(car, s)) { Wrong("two people in one seat"); return; }
    W(car + 0x11DE + 36 * s) = LinkTo(ActorOf(p));
    W(p + 0x1CD4) = LinkTo(car);
    D(p + 0x1CD8) = s;
    D(p + 0x18C) = p + 0x1CC4;
}
static bool sticky;
static DWORD flip_of;
static int flips;
static void EmptyCar(City& c, DWORD car) {
    for (int s = 0; s < 4; s++) if (DWORD a = Sitter(car, s)) { if (D(a + 0x1BC)) { RemoveMan(c, D(a + 0x1B4)); if (sticky) W(car + 0x11DE + 36 * s) = LinkTo(a); } else Wrong("a player was thrown out of a car"); }
}
static void FreeCar(City& c, DWORD car) {
    if (!Out(c.vm + 0x1FC, car)) { Wrong("a car was given back that is not in use"); return; }
    Out(c.vm + 0x20C, car);
    EmptyCar(c, car);
    for (int s = 0; s < 4; s++) if (Sitter(car, s)) Wrong("a car is given back with somebody in a seat");
    for (int s = 0; s < 4; s++) if (W(car + 0x11D0 + 36 * s) != 0xFFFF) Unlink(W(car + 0x11D0 + 36 * s));
    D(car + 0x1340) = D(car + 0x1348) = 0; *(BYTE*)(car + 0x135B) = 0;
    *(BYTE*)(car + 0x10DC) = 0; *(BYTE*)(car + 0x1356) = 0; *(BYTE*)(car + 0x19C6) = 0;
    Add(c.vm + 0x1EC, car);
    c.removed++;
}
static void Dye(DWORD v, BYTE colour) { *(BYTE*)(v + 0x19C4) = colour; *(BYTE*)(v + 0x140) = (BYTE)(colour + 10); }
static DWORD MakeOne(City& c, DWORD type) {
    if (!D(type + 0x24) || D(D(type + 0x24) + 4) != 3) { Wrong("a car of a kind that is not loaded"); return 0; }
    if (D(c.vm + 0x1EC) == D(c.vm + 0x1F0)) { Wrong("asked for a car when there is none"); return 0; }
    DWORD v = D(D(c.vm + 0x1EC));
    Out(c.vm + 0x1EC, v);
    D(v + 0xB0) = type;
    *(BYTE*)(v + 0x10DC) = 1; *(BYTE*)(v + 0x1356) = 0; D(v + 0x1340) = 0;
    static BYTE turn_; Dye(v, turn_++ % 6);
    D(D(v + 0x115C) + 8) = 1; D(D(v + 0x115C) + 0xD8) = 1;
    memset((void*)(D(v + 0x115C) + 0x1A0), 0, 32);
    Add(c.vm + 0x1FC, v);
    c.made++;
    return v;
}
static void PlaceOne(City& c, DWORD v, const float* m) {
    if ((DWORD)m & 15) Wrong("a car's place is not on a 16-byte boundary");
    if (*(BYTE*)(v + 0x19C6) & 0x20) return;
    memcpy((void*)(v + 0xFE0), m, 64);
    *(BYTE*)(v + 0x19C6) |= 0x20;
    Add(c.vm + 0x20C, v);
}
static bool Street2(DWORD v) { BYTE k = *(BYTE*)(v + 0x10DC); return k == 2 || k == 3; }

extern "C" DWORD __cdecl Handle(const DWORD* r, int i, const DWORD* a) {
    City& c = city[who];
    DWORD eax = r[7], ecx = r[6], edx = r[5], esi = r[1], edi = r[0];
    switch (i) {
        case 0:
        case 1:
            if (a[0] != c.tm) Wrong("wrong values for switching the traffic");
            if (!i) *(BYTE*)(c.tm + 0xB4) = (BYTE)eax;
            if (i || !(BYTE)eax)
                for (int k = Size(c.vm + 0x1FC) - 1; k >= 0; k--) {
                    DWORD v = D(D(c.vm + 0x1FC) + 4 * k);
                    if (*(BYTE*)(v + 0x10DC) == 2 && !*(BYTE*)(v + 0x1356) && !D(v + 0x1348) == !i) FreeCar(c, v);
                }
            return 0;
        case 2: if (edi != c.bm || a[0]) Wrong("wrong values for the buses"); for (int k = Size(c.vm + 0x1FC) - 1; k >= 0; k--) { DWORD v = D(D(c.vm + 0x1FC) + 4 * k); if (*(BYTE*)(v + 0x10DC) == 3) FreeCar(c, v); } return 0;
        case 3: if (edx || a[0] != c.tm) Wrong("wrong values for making room"); return 0;
        case 4: if (eax != c.vm) Wrong("wrong values for a new car"); return MakeOne(c, a[0]);
        case 5: { BYTE& n = *(BYTE*)(eax + 0x1356); if (!In(c.vm + 0x1FC, eax)) Wrong("a car that is not there is kept"); if (a[0] & 0xFF) n++; else if (n) n--; else Wrong("a car is let go twice"); return 0; }
        case 6: c.painted++; if (*(BYTE*)(esi + 0x19C4) > 5) Wrong("no such paint"); else Dye(esi, *(BYTE*)(esi + 0x19C4)); return 0;
        case 25: if (*(BYTE*)(eax + 0x140) != *(BYTE*)(eax + 0x19C4) + 10) Wrong("wrong values for the second paint"); return 0;
        case 7: PlaceOne(c, a[0], (const float*)ecx); return 0;
        case 8: if (*(BYTE*)eax != 2 || !In(c.vm + 0x20C, esi)) Wrong("wrong values for waking a car"); return 0;
        case 9: if (a[0] != 1) Wrong("wrong values for the doors"); return 0;
        case 10: return 0;
        case 11: {
            float f; memcpy(&f, &a[3], 4);
            if (a[0] != c.queue || a[1] != 0xC || a[2] & 15 || f != -1) Wrong("wrong values for loading a kind of car");
            for (int k = 0; k < kTypes; k++) if (c.types[k] == ecx && c.loads[k] <= 0) { c.loads[k] = 1.5; c.asked++; }
            return 0; }
        case 12:
            for (int s = 0; s < 4; s++) {
                DWORD seat = a[0] + 0x11D0 + 36 * s;
                if (!(*(BYTE*)(seat + 0xC) & 2) || Sitter(a[0], s) || W(seat) == 0xFFFF) continue;
                if (DWORD p = MakePerson(c, D(links + 8 * W(seat) + 4), (const float*)(a[0] + 0xFE0), seat)) SitIn(c, p, a[0], s);
            }
            return 1;
        case 13: if (a[0] != c.pm || (a[3] & 0xFF) != 1 || a[4] || a[5] || a[6]) Wrong("wrong values for a new person"); return MakePerson(c, eax, (const float*)a[1], a[2]);
        case 14: if (eax != c.pm) Wrong("wrong values for removing a person"); if (*(BYTE*)(ActorOf(a[0]) + 0x1C4)) Wrong("a person is removed who is still kept"); RemoveMan(c, a[0]); return 0;
        case 15: SetLinkTo(a[0], D(a[1] + 0x1BC)); D(a[0] + 4) = D(a[1] + 0x1C); *(BYTE*)(a[0] + 8) = *(BYTE*)(a[1] + 0x20); *(BYTE*)(a[0] + 9) = *(BYTE*)(a[1] + 0x21); return a[0];
        case 16: if (W(ecx) != 0xFFFF) Unlink(W(ecx)); D(ecx + 4) = 0; return 0;
        case 17: if (a[0] != 1) Wrong("wrong values for emptying a car"); if (*(BYTE*)(edx + 0x10DC) == 2) c.kicked++; sticky = true; EmptyCar(c, edx); sticky = false; return 0;
        case 22: if (Sitter(ecx, eax) != a[0] || a[1] != 1) Wrong("wrong values for clearing a seat"); Unlink(W(ecx + 0x11DE + 36 * eax)); return 0;
        case 18: { BYTE& n = *(BYTE*)(eax + 0x1C4); if (edx & 0xFF) n++; else if (n) n--; else Wrong("a person is let go twice"); return 0; }
        case 19: SetLinkTo(edi, edx); return 0x55555555;
        case 20: { if (!*(BYTE*)(eax + 0x10DC)) Wrong("a car is given back twice"); if (*(BYTE*)(eax + 0x1356)) Wrong("a car is given back that is still kept"); FreeCar(c, eax); return 0x55555555; }
        case 23: flips += eax == flip_of; *(BYTE*)(eax + 0x135B) = (BYTE)ecx; if (ecx & 0xFF) D(D(eax + 0x115C) + 0xD8) = 6; return 0;
        case 24: if (*(BYTE*)eax || *(BYTE*)(esi + 0x135B)) Wrong("wrong values for full physics"); D(D(esi + 0x115C) + 0xD8) = 4; return 0;
        case 21: { memcpy((void*)(ecx + 0xFE0), (void*)eax, 64); memset((void*)(D(ecx + 0x115C) + 0x1A0), 0, 32); return 0; }
    }
    return 0;
}
#define S(n) " .globl _S" #n "\n_S" #n ":\n push " #n "\n jmp _Handled\n"
extern "C" { void S0(); void S1(); void S2(); void S3(); void S4(); void S5(); void S6(); void S7(); void S8(); void S9(); void S10(); void S11(); void S12(); void S13(); void S14(); void S15(); void S16(); void S17(); void S18(); void S19(); void S20(); void S21(); void S22(); void S23(); void S24(); void S25();
void CarSpeed_(); void CarSeat(); void CarStand(); void CarDriver(); void CarMay(); void ManGo(); void ManSpeed(); void ManStop();
void __cdecl DoSpeed(const float* v, DWORD at) { memcpy((void*)(D(at) + 0x1A0), v, 16); }
int __cdecl DoSeat(DWORD p, DWORD car, DWORD seat) {
    if (Sitter(car, seat)) return 0;
    SitIn(city[who], p, car, seat);
    if (!seat) D(car + 0x1340) = 0;
    F(p + 0x1D04)[0] = 3.4e38f; D(p + 0x1CE0) = 8;
    return 1;
}
void __cdecl DoStand(DWORD p) { OutOfSeat(p); }
void __cdecl DoDriver(DWORD manager, DWORD car) { if (manager != city[who].drivers || !D(car + 0x1340)) Wrong("wrong values for taking the driver"); D(car + 0x1340) = 0; }
void __cdecl DoGo(DWORD mover, const float* to_) { DWORD p = mover - 0xE40; if (D(mover) != p || !IsCalm(p)) Wrong("somebody else was told to walk"); memcpy((void*)(p + 0x2100), to_, 12); }
void __cdecl DoPace(DWORD mover, int s) { F(mover - 0xE40 + 0x2100)[3] = s == 0 ? 1.5f : s == 1 ? 2.8f : s == 2 ? 5 : 6.5f; if (s < 0) Wrong("told to walk at no speed"); }
void __cdecl DoStop(DWORD mover) { F(mover - 0xE40 + 0x2100)[3] = -1; }
}
__asm__(".intel_syntax noprefix\n"
        "_Handled:\n pushad\n mov ebp, esp\n lea eax, [ebp+40]\n push eax\n push dword ptr [ebp+32]\n push ebp\n call _Handle\n mov esp, ebp\n mov [esp+28], eax\n popad\n add esp, 4\n mov ecx, 0x55555555\n mov edx, ecx\n ret\n"
        S(0) S(1) S(2) S(3) S(4) S(5) S(6) S(7) S(8) S(9) S(10) S(11) S(12) S(13) S(14) S(15) S(16) S(17) S(18) S(19) S(20) S(21) S(22) S(23) S(24) S(25)
        ".globl _CarSpeed_\n_CarSpeed_:\n push dword ptr [esp+4]\n push eax\n call _DoSpeed\n add esp, 8\n ret 4\n"
        ".globl _CarSeat\n_CarSeat:\n mov ecx, esp\n push dword ptr [ecx+8]\n push dword ptr [ecx+4]\n push eax\n call _DoSeat\n add esp, 12\n ret 16\n"
        ".globl _CarStand\n_CarStand:\n push eax\n call _DoStand\n add esp, 4\n ret\n"
        ".globl _CarDriver\n_CarDriver:\n push dword ptr [esp+4]\n push ecx\n call _DoDriver\n add esp, 8\n ret 4\n"
        ".globl _CarMay\n_CarMay:\n mov eax, 1\n ret\n"
        ".globl _ManGo\n_ManGo:\n push dword ptr [esp+4]\n push esi\n call _DoGo\n add esp, 8\n ret 36\n"
        ".globl _ManSpeed\n_ManSpeed:\n mov edx, [esp+4]\n push ecx\n push edx\n call _DoPace\n add esp, 8\n ret 8\n"
        ".globl _ManStop\n_ManStop:\n push ecx\n call _DoStop\n add esp, 4\n ret\n"
        ".att_syntax prefix\n");
static void __attribute__((thiscall)) FakeSpin(DWORD motion, const float* v) { memcpy((void*)(motion + 0xE0), v, 16); }
static void __stdcall FakeTell(DWORD) {}
static void __stdcall FakeAsk(DWORD, DWORD) {}

static RideGame rg[2];
static StreetGame sg[2];
static Ride ride[2];
static Street street[2];
static Numbered numbered[2];
static double Clock0() { return city[who].ms; }
static float Rand(float a, float b) { return a + (b - a) * rand() / RAND_MAX; }
static float* Spot_(DWORD v) { return F(v + 0x1010); }
static float Angle(DWORD v) { float* m = F(v + 0xFE0); return atan2f(m[8], m[10]); }
static void Turn(float* m, float a) { m[0] = cosf(a); m[2] = -sinf(a); m[8] = sinf(a); m[10] = cosf(a); m[5] = m[15] = 1; m[1] = m[3] = m[4] = m[6] = m[7] = m[9] = m[11] = 0; }

static DWORD Look_(int c, int i) { return city[c].looks[i % kLooks]; }
static DWORD Walker(int c, float x, float z, int look, float pace) {
    who = c;
    alignas(16) float m[16]; Turn(m, Rand(-3, 3)); m[12] = x; m[13] = 5; m[14] = z;
    alignas(4) BYTE l[12] = {0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0, 0};
    SetLinkTo((DWORD)l, Look_(c, look)); D((DWORD)l + 4) = city[c].heads[look * 7 % kHeads]; l[8] = (BYTE)(look % 5);
    DWORD p = MakePerson(city[c], 0, m, (DWORD)l);
    Unlink(W((DWORD)l));
    if (p) { F(p + 0x2200)[0] = pace; F(p + 0x2200)[1] = Rand(-3, 3); }
    return p;
}
static DWORD Traffic(int c, int type, float x, float z, float speed_, bool parked, int people = 1) {
    who = c;
    City& y = city[c];
    if (D(y.vm + 0x1EC) == D(y.vm + 0x1F0)) return 0;
    DWORD v = MakeOne(y, y.types[type]);
    alignas(16) float m[16]; Turn(m, parked ? Rand(-3, 3) : speed_ > 0 ? 1.57f : -1.57f); m[12] = x; m[13] = 5; m[14] = z;
    *(BYTE*)(v + 0x10DC) = 2; Dye(v, (BYTE)(rand() % 6)); D(v + 0x1348) = parked;
    PlaceOne(y, v, m);
    F(v + 0x19D0)[0] = parked ? 0 : fabsf(speed_);
    F(v + 0x19D0)[1] = 0;
    if (!parked) {
        D(v + 0x1340) = 1;
        for (int s = 0; s < people; s++) {
            SetLinkTo(v + 0x11D0 + 36 * s, Look_(c, rand())); D(v + 0x11D4 + 36 * s) = y.heads[rand() % kHeads]; *(BYTE*)(v + 0x11D8 + 36 * s) = (BYTE)(rand() % 5); *(BYTE*)(v + 0x11D9 + 36 * s) = 0xFF;
        }
        if (rand() % 2) { DWORD a[2] = {v, 0}, r[8] = {}; Handle(r, 12, a); }
    }
    return v;
}
static bool lively = true, far_bodies;
static DWORD drives;                                       // this one drives straight on although the others stand
static void Tick(int c, float dt) {
    City& y = city[c];
    who = c;
    y.ms += dt * 1000;
    for (int k = 0; k < kTypes; k++) if (y.loads[k] > 0 && (y.loads[k] -= dt) <= 0) { DWORD mo = New(16); D(mo + 4) = 3; D(y.types[k] + 0x24) = mo; }
    if (!*(BYTE*)(y.pm + 0xC4)) for (int k = Size(y.pm + 0x14) - 1; k >= 0; k--) { DWORD p = D(D(y.pm + 0x14) + 4 * k); if (!*(BYTE*)(ActorOf(p) + 0x1C4)) RemoveMan(y, p); }
    for (int k = 0; k < Size(y.vm + 0x20C); k++) {
        DWORD v = D(D(y.vm + 0x20C) + 4 * k), b = D(v + 0x115C);
        float *vel_ = F(b + 0x1A0), *w = F(b + 0x1B0), *m = F(v + 0xFE0);
        if (Street2(v)) {
            float* go = F(v + 0x19D0);
            if ((D(v + 0x1340) && lively) || v == drives) {
                float a = Angle(v) + go[1] * dt, u = go[0];
                Turn(m, a);
                vel_[0] = sinf(a) * u; vel_[2] = cosf(a) * u; w[1] = go[1];
                m[12] += vel_[0] * dt; m[14] += vel_[2] * dt;
                if (v != drives) {
                float home = Turned(atan2f(At(0, 0)[0] - m[12], At(0, 0)[2] - m[14]) - a);
                if (Flat(m + 12, At(0, 0)) > 110) go[1] = home > 0 ? 0.6f : -0.6f;
                else if (rand() % 300 == 0) go[1] = Rand(-0.5f, 0.5f);
                if (rand() % 500 == 0) go[0] = rand() % 3 ? Rand(4, 16) : 0;
                }
            } else memset(vel_, 0, 32);
            if (far_bodies) D(b + 8) = Flat(m + 12, At(c, 0)) < 60;
        } else if (D(b + 8)) {
            for (int i = 0; i < 3; i++) m[12 + i] += vel_[i] * dt;
            float a = Angle(v) + w[1] * dt, keep[3] = {m[12], m[13], m[14]};
            Turn(m, a); memcpy(m + 12, keep, 12);
            if (D(b + 0xD8) == 6) continue;
            float fast = sqrtf(vel_[0] * vel_[0] + vel_[2] * vel_[2]), slow = fast > 0 ? fmaxf(0, fast - 5 * dt) / fast : 0;
            vel_[0] *= slow; vel_[2] *= slow; w[1] *= 0.98f;
        }
        for (int s = 0; s < 4; s++) if (DWORD a = Sitter(v, s)) memcpy((void*)(D(a + 0x1B4) + 0x1D0), m + 12, 12);
    }
    for (int k = 0; k < Size(y.pm + 0x14); k++) {
        DWORD p = D(D(y.pm + 0x14) + 4 * k);
        float *at = F(p + 0x1D0), *m = F(p + 0x1A0);
        MoveFrame(p, dt, 5);
        if (D(p + 0x18C) != p + 0x1A60) continue;
        if (IsCalm(p)) {
            float *go = F(p + 0x2100), d = Flat(at, go);
            if (go[3] > 0 && d > 0.2f) {
                float x = (go[0] - at[0]) / d, z = (go[2] - at[2]) / d, keep[3];
                at[0] += x * go[3] * dt; at[2] += z * go[3] * dt; memcpy(keep, at, 12);
                Turn(m, atan2f(x, z)); memcpy(at, keep, 12);
            }
        } else if (lively && c == 0) {
            float* go = F(p + 0x2200);
            if (go[0] > 0) { float keep[3] = {at[0] + sinf(go[1]) * go[0] * dt, at[1], at[2] + cosf(go[1]) * go[0] * dt}; Turn(m, go[1]); memcpy(at, keep, 12); if (rand() % 400 == 0) go[1] += Rand(-1.5f, 1.5f); if (Flat(at, At(0, 0)) > 70) go[1] = atan2f(At(0, 0)[0] - at[0], At(0, 0)[2] - at[2]); }
        }
    }
    for (int i = 0; i < 2; i++) if (D(P(c, i) + 0x18C) == P(c, i) + 0x1CC4 && CarOf(P(c, i))) memcpy(At(c, i), Spot_(CarOf(P(c, i))), 12);
}
static void Town_(float apart = 6) {
    World(apart);
    used = 0;
    memset(pool, 0, kPool);
    CalmNobody();
    links = New(8 * 2000); links_at = New(4); { DWORD m = New(0x20); D(links_at) = m; D(m + 8) = links; D(m + 0xC) = links + 8 * 2000; } linked = 1;
    EventLinks(links_at);
    car_kind = Kind("VehicleInstance"); look_kind = Kind("GenericActor"); body_kind = Kind("hkpRigidBody"); dyn_kind = Kind("CarDynamicsInstance"); seat_kind = Kind("Actor_Vehicle"); foot_kind = Kind("Actor_OnFoot"); motion_kind = Kind("hkpBoxMotion");
    DWORD type_kind = Kind("VehicleType"), head_kind = Kind("ActorHead"), actor_kind = Kind("Actor");
    D(motion_kind + 0x44) = (DWORD)FakeSpin;
    lively = true; far_bodies = false;
    for (int c = 0; c < 2; c++) {
        City& y = city[c];
        memset(&y, 0, sizeof y);
        y.ms = 1e6 + c * 7e7;
        for (DWORD* p : {&y.vm, &y.tm, &y.bm, &y.pm, &y.queue, &y.hm, &y.drivers}) *p = New(0x300);
        for (auto x : {&y.vm, &y.tm, &y.bm, &y.pm, &y.queue, &y.hm}) { DWORD cell = New(4); D(cell) = *x; x[&y.vm_at - &y.vm] = cell; }
        y.drivers_at = New(4); D(y.drivers_at) = y.drivers;
        *(BYTE*)(y.tm + 0xB4) = *(BYTE*)(y.tm + 0xB5) = *(BYTE*)(y.bm + 0x54) = *(BYTE*)(y.pm + 0xC4) = *(BYTE*)(y.pm + 0xC5) = 1;
        for (DWORD at : {y.vm + 0x18, y.vm + 0x1EC, y.vm + 0x1FC, y.vm + 0x20C, y.pm + 0x14, y.pm + 0x34, y.hm + 0x1C}) D(at) = D(at + 4) = New(4 * 128);
        char n[40];
        for (int k = 0; k < kTypes; k++) {
            DWORD ty = y.types[c ? kTypes - 1 - k : k] = New(0x400);
            snprintf(n, sizeof n, "Car_kind_%d", c ? kTypes - 1 - k : k);
            D(ty) = type_kind; D(ty + 0xC) = Text_(n); W(ty + 6) = 0xFFFF; Add(y.vm + 0x18, ty);
            D(ty + 0x74) = New(6 * 0x80); D(ty + 0x78) = D(ty + 0x74) + 6 * 0x80; for (int i = 0; i < 6; i++) *(BYTE*)(D(ty + 0x74) + 0x80 * i) = (BYTE)(10 + i);
        }
        for (int k = 0; k < (c ? 3 : kTypes); k++) { DWORD mo = New(16); D(mo + 4) = 3; D(y.types[k] + 0x24) = mo; }
        for (int k = 0; k < kLooks; k++) { DWORD l = y.looks[k] = New(0x100); snprintf(n, sizeof n, "ped_kind_%d", k); D(l) = look_kind; D(l + 0xC) = Text_(n); W(l + 6) = 0xFFFF; LinkTo(l); }
        for (int k = 0; k < kHeads; k++) { int h = c ? (k + 5) % kHeads : k; DWORD l = y.heads[h] = New(0x100); snprintf(n, sizeof n, "head_%d", h); D(l) = head_kind; D(l + 0xC) = Text_(n); W(l + 6) = 0xFFFF; Add(y.hm + 0x1C, l); }
        for (int k = 0; k < kCarsMost; k++) {
            DWORD v = New(0x1A00), b = New(0x400), p = New(0x900);
            D(v) = car_kind; W(v + 6) = 0xFFFF; D(b) = body_kind; D(p) = dyn_kind; D(b + 0xD0) = motion_kind; D(v + 0x115C) = b; D(v + 0x134C) = p;
            for (int s = 0; s < 4; s++) { W(v + 0x11D0 + 36 * s) = 0xFFFF; D(v + 0x11DC + 36 * s) = 0xFFFF0002; }
            Add(y.vm + 0x1EC, v);
        }
        for (int k = 0; k < kFolkMost; k++) {
            DWORD p = New(0x2400), a = New(0x280);
            D(p) = (DWORD)vt; D(p + 0xC8) = a; D(p + 0xE40) = p; D(p + 0x1A60) = foot_kind; D(p + 0x1A64) = 7; D(p + 0x1CC4) = seat_kind; W(p + 0x1CD4) = 0xFFFF;
            D(a) = actor_kind; W(a + 6) = 0xFFFF; D(a + 0x1B4) = p;
            Add(y.pm + 0x34, p);
        }
        for (int i = 0; i < 3; i++) {
            DWORD a = New(0x280); D(a) = actor_kind; W(a + 6) = 0xFFFF; D(a + 0x1B4) = P(c, i);
            Set(c, i, 0xC8, a); Set(c, i, 0x1CD4, 0xFFFF); F(P(c, i) + 0x9E0)[0] = 100; Set(c, i, 0x1A60, foot_kind); Set(c, i, 0x1A64, 7); Set(c, i, 0x1CC4, seat_kind);
        }
        rg[c] = {{(DWORD)S21, (DWORD)CarSpeed_, (DWORD)FakeTell, y.vm_at, (DWORD)S23, (DWORD)S24}, (DWORD)CarSeat, (DWORD)CarStand, y.tm_at, 1, (DWORD)FakeAsk, (DWORD)FakeAsk, y.drivers_at, (DWORD)CarDriver, (DWORD)S20, (DWORD)CarMay, (DWORD)S19, (DWORD)S6, (DWORD)S25, Clock0};
        sg[c] = {&rg[c], {(DWORD)ManGo, (DWORD)ManSpeed, (DWORD)ManStop, 0, legs.moves}, y.tm_at, y.pm_at, y.bm_at, y.queue_at, y.hm_at, links_at, (DWORD)vt, look_kind,
                 (DWORD)S0, (DWORD)S1, (DWORD)S2, (DWORD)S3, (DWORD)S4, (DWORD)S5, (DWORD)S6, (DWORD)S7, (DWORD)S8, (DWORD)S9, (DWORD)S10, (DWORD)S11, (DWORD)S12, (DWORD)S13, (DWORD)S14, (DWORD)S15, (DWORD)S16, (DWORD)S17, (DWORD)S18, (DWORD)S22};
        memset(&ride[c], 0, sizeof ride[c]);
        memset(&street[c], 0, sizeof street[c]);
        ride[c].game = &rg[c];
        street[c].game = &sg[c];
        numbered[c] = {&street[c], [](void* s, DWORD v) { return ((Street*)s)->NumberOf(v); }, [](void* s, WORD n_) { return ((Street*)s)->Give(n_); }, [](void* s, DWORD v) { ((Street*)s)->Clear(v); }};
        ride[c].numbers = &numbered[c];
        t[c].ride = &ride[c];
        t[c].street = &street[c];
        for (int k = 0; k < 14; k++) Traffic(c, rand() % (c ? 3 : kTypes), Rand(-100, 100), 20 + 6 * k, Rand(-12, 12), k > 7);
        for (int k = 0; k < 20; k++) Walker(c, Rand(-60, 60), Rand(-60, 60), rand() % 30, k % 3 ? 1.5f : 0);
    }
    Begin(0, HOST); Begin(1, GUEST);
}
static DWORD Copy(int k) { who = 1; WORD id = 0; DWORD v = D(D(city[0].vm + 0x20C) + 4 * k); float best = 6; DWORD r = 0;
    for (int i = 0; i < Size(city[1].vm + 0x20C); i++) { DWORD o = D(D(city[1].vm + 0x20C) + 4 * i); float d = Flat(Spot_(v), Spot_(o)); if (d < best && street[1].NumberOf(o)) { best = d; r = o; } }
    (void)id; return r; }
static const char* Name_(DWORD x) { return (const char*)D(x + 0xC); }
struct Tally { int cars, found, same, colour, doubles, people, found_people, looks; float worst, sum, man_worst, man_sum; };
static bool chatty = true;
static Tally Compare(float reach = 240) {
    Tally y = {};
    for (int k = 0; k < Size(city[0].vm + 0x20C); k++) {
        DWORD v = D(D(city[0].vm + 0x20C) + 4 * k);
        if (!Street2(v) || Flat(Spot_(v), At(1, 0)) > reach || CarOf(P(0, 0)) == v || CarOf(P(0, 1)) == v) continue;
        y.cars++;
        DWORD o = Copy(k);
        if (!o) {
            if (chatty) { float nearest = 999; for (int i = 0; i < Size(city[0].vm + 0x20C); i++) { DWORD x = D(D(city[0].vm + 0x20C) + 4 * i); if (x != v) nearest = fminf(nearest, Flat(Spot_(x), Spot_(v))); }
                float here = 999; for (int i = 0; i < Size(city[1].vm + 0x20C); i++) here = fminf(here, Flat(Spot_(D(D(city[1].vm + 0x20C) + 4 * i)), Spot_(v)));
                printf("     missing %s at %.0f %.0f, %.0f m from the guest, next car on the host's %.1f m, on the guest's %.1f m, parked %lu\n", Name_(D(v + 0xB0)), Spot_(v)[0], Spot_(v)[2], Flat(Spot_(v), At(1, 0)), nearest, here, D(v + 0x1348)); }
            continue;
        }
        y.found++;
        float d = Flat(Spot_(v), Spot_(o));
        y.sum += d; if (d > y.worst) y.worst = d;
        y.same += !strcmp(Name_(D(v + 0xB0)), Name_(D(o + 0xB0)));
        y.colour += *(BYTE*)(v + 0x19C4) == *(BYTE*)(o + 0x19C4) && *(BYTE*)(v + 0x140) == *(BYTE*)(o + 0x140);
    }
    for (int i = 0; i < Size(city[1].vm + 0x20C); i++) for (int k = i + 1; k < Size(city[1].vm + 0x20C); k++) y.doubles += Flat(Spot_(D(D(city[1].vm + 0x20C) + 4 * i)), Spot_(D(D(city[1].vm + 0x20C) + 4 * k))) < 0.5f;
    for (int k = 0; k < Size(city[0].pm + 0x14); k++) {
        DWORD p = D(D(city[0].pm + 0x14) + 4 * k);
        if (D(p + 0x18C) == p + 0x1CC4 || Flat(F(p + 0x1D0), At(1, 0)) > 120) continue;
        y.people++;
        float best = 5; DWORD o = 0;
        for (int i = 0; i < Size(city[1].pm + 0x14); i++) {
            DWORD q = D(D(city[1].pm + 0x14) + 4 * i);
            float d = Flat(F(p + 0x1D0), F(q + 0x1D0));
            if (d < best && D(q + 0x18C) != q + 0x1CC4 && !strcmp(Name_(D(ActorOf(p) + 0x1BC)), Name_(D(ActorOf(q) + 0x1BC)))) { best = d; o = q; }
        }
        if (!o) continue;
        y.found_people++;
        y.man_sum += best; if (best > y.man_worst) y.man_worst = best;
        y.looks += !strcmp(Name_(D(ActorOf(p) + 0x1C)), Name_(D(ActorOf(o) + 0x1C))) && *(BYTE*)(ActorOf(p) + 0x20) == *(BYTE*)(ActorOf(o) + 0x20);
    }
    return y;
}
static void Print(const char* n, const Tally& y) {
    printf("     %s: cars %d of %d there, %d right kind, %d right colour, %d doubles, %.2f m off, worst %.2f. People %d of %d, %d right look, %.2f m off, worst %.2f\n", n, y.found, y.cars, y.same, y.colour, y.doubles,
           y.found ? y.sum / y.found : 0, y.worst, y.found_people, y.people, y.looks, y.found_people ? y.man_sum / y.found_people : 0, y.man_worst);
}
static bool Good(const Tally& y, int miss = 0) { return y.cars && y.found >= y.cars - miss && y.same == y.found && y.colour == y.found && !y.doubles && y.found_people >= y.people - miss && y.looks >= y.found_people - 2 - miss; }
static int Own(int c) { int n = 0; for (int k = 0; k < Size(city[c].vm + 0x1FC); k++) { DWORD v = D(D(city[c].vm + 0x1FC) + 4 * k); n += Street2(v); } return n; }
static int Copies(int c) { int n = 0; for (int k = 0; k < Size(city[c].vm + 0x1FC); k++) n += *(BYTE*)(D(D(city[c].vm + 0x1FC) + 4 * k) + 0x10DC) == 1; return n; }
static bool Whole(int c) { return Size(city[c].vm + 0x1EC) + Size(city[c].vm + 0x1FC) == kCarsMost && Size(city[c].pm + 0x14) + Size(city[c].pm + 0x34) == kFolkMost; }
static bool Loud_(int c) { return *(BYTE*)(city[c].tm + 0xB4) && *(BYTE*)(city[c].tm + 0xB5) && *(BYTE*)(city[c].bm + 0x54) && *(BYTE*)(city[c].pm + 0xC4); }
static void Show_(int c, const char* x) { size_t a = lines[c].rfind(x); if (a != std::string::npos) printf("     %s\n", lines[c].substr(a, lines[c].find('\n', a) - a).c_str()); }

static int __attribute__((thiscall)) Yes(void*, DWORD, void*) { return 1; }
static int __attribute__((thiscall)) No(void*, DWORD, void*) { return 0; }

int main() {
    pool = (BYTE*)VirtualAlloc(0, kPool, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    srand(5);
    more = Tick;
    t_now = 0xFFFE0000;

    StreetWord w;
    StreetSpot in[kSpots], out[kSpots];
    bool same = true;
    DWORD clock = 0;
    for (int kind : {(int)CARS_AT, (int)PEOPLE_AT}) {
        w.Begin((BYTE)kind, 777);
        int n = 0;
        for (;; n++) {
            float a = Rand(-3.1f, 3.1f), v = Rand(0, 12);
            in[n] = {(WORD)(n + 1), {Rand(-4000, 4000), Rand(-50, 300), Rand(-4000, 4000)}, a, {0, 1, 0}, {v * sinf(a), 0, v * cosf(a)}, (BYTE)(rand() % 8)};
            if (!w.Add(in[n])) break;
        }
        int m = StreetKind(w.b, w.size, &clock) == kind ? ReadSpots(w.b, w.size, out) : -1;
        same &= m == n && n > 50 && clock == 777 && w.size <= 1200;
        for (int i = 0; i < m; i++) same &= out[i].id == in[i].id && Flat(out[i].at, in[i].at) < 0.02f && fabsf(out[i].at[1] - in[i].at[1]) < 0.02f && fabsf(Turned(out[i].heading - in[i].heading)) < 0.03f && fabsf(out[i].speed[0] - in[i].speed[0]) < 0.3f && out[i].how == in[i].how;
    }
    Check("where things are goes over and comes out the same", same);
    StreetCar cars[kSpots], cars2[kSpots];
    w.Begin(CARS_ARE, 1);
    int n = 0;
    for (;; n++) { cars[n] = {(WORD)(n + 9), (DWORD)rand() + 1, (BYTE)rand(), {}}; for (Face& f : cars[n].seat) if (rand() % 2) f = {(DWORD)rand() + 1, (DWORD)rand(), 3, 0xFF}; if (!w.Add(cars[n])) break; }
    Check("what the cars are goes over and comes out the same", StreetKind(w.b, w.size, &clock) && ReadCars(w.b, w.size, cars2) == n && n > 20 && !memcmp(cars, cars2, n * sizeof *cars));
    StreetMan men[kSpots], men2[kSpots];
    w.Begin(PEOPLE_ARE, 1);
    memset(men, 0, sizeof men);
    for (n = 0;; n++) { men[n].id = (WORD)(n + 3); men[n].face.type = rand() + 1; men[n].face.head = rand(); men[n].face.body = 7; if (!w.Add(men[n])) break; }
    same = StreetKind(w.b, w.size, &clock) && ReadPeople(w.b, w.size, men2) == n && n > 50;
    for (int i = 0; i < n && same; i++) same = men[i].id == men2[i].id && men[i].face.type == men2[i].face.type && men[i].face.head == men2[i].face.head && men2[i].face.body == 7;
    Check("who the people are goes over and comes out the same", same);
    int odd = 0;
    for (int i = 0; i < 200000; i++) {
        BYTE b[1200]; int size = 1 + rand() % 1200;
        for (int k = 0; k < size && k < 60; k++) b[k] = (BYTE)rand();
        if (size > 12) { memcpy(b, "LNMP\1", 5); b[5] = (BYTE)(8 + rand() % 4); b[6] = (BYTE)(1 + rand() % 120); b[7] = 0; }
        int kind = StreetKind(b, size, &clock);
        if (kind) odd += (kind == CARS_ARE ? ReadCars(b, size, cars2) : kind == PEOPLE_ARE ? ReadPeople(b, size, men2) : ReadSpots(b, size, out)) > 0;
    }
    printf("     %d of 200000 random messages were taken\n", odd);
    Check("rubbish does no harm", odd < 2000);

    static DWORD tables[2][4] = {{0, 0, (DWORD)&Yes, 0}, {0, 0, (DWORD)&No, 0}};
    DWORD at[2] = {(DWORD)tables[0], (DWORD)tables[1]}, wrong[2] = {(DWORD)&Yes, (DWORD)&Yes}, right[2] = {(DWORD)&Yes, (DWORD)&No};
    Check("the answers are not touched when one is not as expected", !InstallCalm(at, wrong, 2) && tables[0][2] == (DWORD)&Yes && tables[1][2] == (DWORD)&No);
    InstallCalm(at, right, 2);
    auto Asks = [&](int k, DWORD who_) { void* self = tables[k]; return ((int(__attribute__((thiscall))*)(void*, DWORD, void*))tables[k][2])(&self, who_, 0); };
    same = Asks(0, 50) == 1 && Asks(1, 50) == 0;
    Calm(50, true); Calm(60, true);
    same &= Asks(0, 50) == 0 && Asks(0, 60) == 0 && Asks(0, 70) == 1;
    Calm(50, false);
    Check("only our own people are kept still", same && Asks(0, 50) == 1 && Asks(0, 60) == 0);

    Town_();
    Go(3);
    Go(12);
    Tally y = Compare();
    Print("after 15 s", y);
    Check("the guest has the host's cars and people, no others", Good(y) && !Own(1) && !Own(1) && Says(1, "You see your friend's street now"));
    Check("kinds of car that were not there are asked for", city[1].asked > 0 && city[1].asked < 12);
    Check("the host's own street is not touched", Own(0) == 14 && !city[0].removed && Loud_(0));
    float sum = 0, worst = 0, man_sum = 0, man_worst = 0; int bad_looks = 0;
    for (int i = 0; i < 60; i++) { Go(1); y = Compare(200); sum += y.found ? y.sum / y.found : 9; worst = fmaxf(worst, y.worst); man_sum += y.found_people ? y.man_sum / y.found_people : 9; man_worst = fmaxf(man_worst, y.man_worst); bad_looks += !Good(y, 1); }
    Print("a minute later", y);
    printf("     over a minute: cars %.2f m off, worst %.2f. People %.2f m off, worst %.2f\n", sum / 60, worst, man_sum / 60, man_worst);
    Check("for a minute they stay where the host has them", sum / 60 < 0.6f && worst < 4 && man_sum / 60 < 0.5f && man_worst < 4 && !bad_looks);
    int riders = 0, wanted = 0;
    for (int k = 0; k < Size(city[0].vm + 0x20C); k++) {
        DWORD v = D(D(city[0].vm + 0x20C) + 4 * k), o = Copy(k);
        if (!o || Flat(Spot_(o), At(1, 0)) > 60 || W(v + 0x11D0) == 0xFFFF) continue;
        wanted++;
        DWORD a = Sitter(o, 0);
        riders += a && !strcmp(Name_(D(a + 0x1BC)), Name_(D(links + 8 * W(v + 0x11D0) + 4))) && !strcmp(Name_(D(a + 0x1C)), Name_(D(v + 0x11D4)));
    }
    printf("     %d of %d cars near the guest have the right driver\n", riders, wanted);
    Check("the same drivers sit in the cars near the guest", wanted > 0 && riders == wanted);

    DWORD gone = 0;
    for (int k = 0; k < Size(city[0].vm + 0x20C) && !gone; k++) if (D(D(D(city[0].vm + 0x20C) + 4 * k) + 0x1348)) gone = D(D(city[0].vm + 0x20C) + 4 * k);
    int copies = Copies(1);
    who = 0; FreeCar(city[0], gone);
    DWORD walker = D(D(city[0].pm + 0x14)); for (int k = 0; D(walker + 0x18C) == walker + 0x1CC4; k++) walker = D(D(city[0].pm + 0x14) + 4 * k);
    RemoveMan(city[0], walker);
    Go(8);
    y = Compare();
    Check("what goes from the host's street goes from the guest's", Copies(1) == copies - 1 && Good(y));
    DWORD more_ = Traffic(0, 6, 20, -20, 0, true), fresh = Walker(0, 10, 10, 11, 0);
    Go(5);
    y = Compare();
    Check("what comes on the host's street comes on the guest's", Copies(1) == copies && Good(y));

    { DWORD v = more_, o = 0; for (int k = 0; k < Size(city[0].vm + 0x20C); k++) if (D(D(city[0].vm + 0x20C) + 4 * k) == v) o = Copy(k);
    int before_ = city[1].painted; who = 0; Dye(v, (BYTE)((*(BYTE*)(v + 0x19C4) + 1) % 6)); Go(4);
    Check("a car gets another paint on the host's street: its copy too, once", o && *(BYTE*)(o + 0x140) == *(BYTE*)(v + 0x140) && city[1].painted == before_ + 1);
    before_ = city[1].painted; Go(5);
    Check("nothing is painted again and again", city[1].painted - before_ < 3); }

    who = 0; MoveFall(fresh, 0); D(fresh + 0x1874) = 1; m_falls = 0;
    Go(4);
    int down = 0;
    for (int i = 0; i < Size(city[1].pm + 0x14); i++) { DWORD q = D(D(city[1].pm + 0x14) + 4 * i); down += D(q + 0x18C) == q + 0x1860; }
    Check("somebody who falls on the host's street lies on the guest's", down == 1 && m_falls == 1);
    D(fresh + 0x18C) = fresh + 0x1A60;
    Go(6);
    down = 0;
    for (int i = 0; i < Size(city[1].pm + 0x14); i++) { DWORD q = D(D(city[1].pm + 0x14) + 4 * i); down += D(q + 0x18C) == q + 0x1860; }
    Check("and gets up again", !down && Good(Compare()));

    DWORD parked = more_;
    int which = 0; for (int k = 0; k < Size(city[0].vm + 0x20C); k++) if (D(D(city[0].vm + 0x20C) + 4 * k) == parked) which = k;
    DWORD twin = Copy(which);
    int made = city[1].made;
    memcpy(At(0, 0), Spot_(parked), 12); At(0, 0)[2] += 2; who = 0; DoSeat(P(0, 0), parked, 0);
    Go(5);
    Check("the host takes a street car: the guest sees them in the very same one", CarOf(P(1, 1)) == twin && twin && city[1].made <= made + 1);
    for (int i = 0; i < 40; i++) { float* v = F(D(parked + 0x115C) + 0x1A0); *(BYTE*)(parked + 0x10DC) = 1; v[0] = 4; Go(0.2f); }
    *(BYTE*)(parked + 0x10DC) = 2; memset((void*)(D(parked + 0x115C) + 0x1A0), 0, 32);
    Go(3);
    Check("it drives off with them", CarOf(P(1, 1)) == twin && Flat(Spot_(twin), Spot_(parked)) < 2);
    who = 1; DoSeat(P(1, 0), twin, 1); flip_of = twin; flips = 0; Go(4);
    Check("the guest rides along in it: its physics are not switched back and forth", CarOf(P(1, 0)) == twin && OnRails(twin) && !flips);
    who = 1; OutOfSeat(P(1, 0)); At(1, 0)[2] += 2; Go(1);
    who = 0; OutOfSeat(P(0, 0)); At(0, 0)[2] += 2;
    Go(20);
    y = Compare();
    Print("after a ride", y);
    Check("they get out and it is a street car again, not two of them", Good(y) && Flat(Spot_(twin), Spot_(parked)) < 1.5f && Whole(1));
    float from_[3]; memcpy(from_, Spot_(twin), 12);
    drives = parked; F(parked + 0x19D0)[0] = 5; F(parked + 0x19D0)[1] = 0; Go(4); bool rails_ = OnRails(twin) && Flat(Spot_(twin), from_) > 15; drives = 0; Go(3);
    printf("     moves again: rails %d, %.2f m apart, from the guest %.1f\n", rails_, Flat(Spot_(twin), Spot_(parked)), Flat(Spot_(twin), At(1, 0)));
    Check("and when it moves again on the host's street, it moves on the guest's", rails_ && Flat(Spot_(twin), Spot_(parked)) < 1);

    { float guest_[3], host_[3]; memcpy(guest_, At(1, 0), 12); memcpy(host_, At(0, 0), 12); lively = false; Go(3);
    auto Near = [&](DWORD v, float d) { memcpy(At(1, 0), Spot_(v), 12); At(1, 0)[2] += d; };
    auto Loose = [&](float from) { int n = 0; for (int i = 0; i < Size(city[1].vm + 0x20C); i++) { DWORD o = D(D(city[1].vm + 0x20C) + 4 * i); n += street[1].NumberOf(o) && D(D(o + 0x115C) + 8) && !OnRails(o) && Flat(Spot_(o), At(1, 0)) >= from; } return n; };
    auto CopyOf = [&](DWORD v) { for (int k = 0; k < Size(city[0].vm + 0x20C); k++) if (D(D(city[0].vm + 0x20C) + 4 * k) == v) return Copy(k); return (DWORD)0; };
    DWORD slot_ = New(0x20), cell_ = New(4); D(cell_) = slot_; sg[1].near_ptr = cell_;
    Near(twin, 12); Go(2); lines[1].clear();
    Check("a parked street car far from the guest is held", OnRails(twin) && !Loose(9));
    D(slot_ + 0x10) = twin; Go(0.5f);
    Check("the log says which car the game picks, and that it is held", Says(1, "as the one near you, Immobile on"));
    Near(twin, 2); Go(1);
    Check("the guest stands next to it: free, with normal physics, none far away is", !OnRails(twin) && D(D(twin + 0x115C) + 0xD8) == 4 && !Loose(9) && Says(1, "you are next to a car") && Says(1, "Immobile off") && Says(1, "as the one near you, Immobile off"));
    flip_of = twin; flips = 0; Go(8);
    Show_(1, "still outside");
    Check("it is not switched back and forth, stays where it is, and the log says they are still outside", !flips && Flat(Spot_(twin), Spot_(parked)) < 0.3f && Says(1, "still outside, and the game picks it"));
    D(slot_ + 0x10) = 0; Near(twin, 12); Go(1); Near(twin, 2); Go(8);
    Check("and if the game does not pick it, the log says that", Says(1, "still outside, and the game does not pick it"));
    Near(twin, 8); Go(1); same = !OnRails(twin); Near(twin, 10); Go(1);
    Check("they walk away: it is held again", same && OnRails(twin) && !Loose(9));
    Near(twin, 2); Go(1); same = !OnRails(twin); Spot_(twin)[0] += 1.6f; Go(0.2f); same &= OnRails(twin) != 0; Go(1.5f);
    Check("it is pushed away: it is held again and goes back to its spot", same && Flat(Spot_(twin), Spot_(parked)) < 0.3f && Says(1, "was pushed away"));
    Go(2);
    Check("  and is free again after that", !OnRails(twin));
    drives = parked; F(parked + 0x19D0)[0] = 5; F(parked + 0x19D0)[1] = 0; Go(2); same = OnRails(twin) && Flat(Spot_(twin), Spot_(parked)) < 1.5f; drives = 0; Go(3);
    Check("the host's car drives off while the guest stands there: the copy drives too", same);
    Near(twin, 2); Go(1); lines[1].clear(); who = 1; DoSeat(P(1, 0), twin, 0); Go(4);
    Show_(1, "you got into one");
    Check("they get in: it is theirs, with normal physics, and the partner sits in the host's very own car", CarOf(P(1, 0)) == twin && !OnRails(twin) && CarOf(P(0, 1)) == parked && Says(1, "street cars, and it was free"));
    who = 1; OutOfSeat(P(1, 0)); At(1, 0)[2] += 2; Go(8);
    Check("they get out next to it: they can get in again", !OnRails(twin));
    Near(twin, 30); Go(6);
    DWORD full_ = 0, real_ = 0; for (int k = 0; k < Size(city[0].vm + 0x20C) && !full_; k++) { DWORD v = D(D(city[0].vm + 0x20C) + 4 * k), o = Copy(k); if (o && v != parked && D(v + 0x1340) && W(v + 0x11D0) != 0xFFFF) { full_ = o; real_ = v; } }
    if (full_) { Near(full_, 2); Go(4); }
    Check("a car with a driver that stands is free too, the driver stays in", full_ && Sitter(full_, 0) && !OnRails(full_) && Flat(Spot_(full_), Spot_(real_)) < 0.3f);
    Near(twin, 30); Go(2);
    DWORD one_ = Traffic(0, 0, At(0, 0)[0] + 15, At(0, 0)[2] - 15, 0, true), two_ = Traffic(0, 0, At(0, 0)[0] + 18, At(0, 0)[2] - 15, 0, true); Go(6);
    DWORD its_ = CopyOf(one_), other_ = CopyOf(two_);
    if (its_) { Near(its_, 2); Go(1); }
    Check("two parked cars next to them: both are free", its_ && other_ && its_ != other_ && !OnRails(its_) && !OnRails(other_));
    who = 0; FreeCar(city[0], one_); FreeCar(city[0], two_); Go(8);
    same = its_ && In(city[1].vm + 0x1FC, its_) && !In(city[1].vm + 0x1FC, other_); Near(its_, 12); Go(1);
    Check("the host's cars are gone while they stand at a door: that one goes when they have walked away", same && !In(city[1].vm + 0x1FC, its_) && Whole(1));
    sg[1].near_ptr = 0; memcpy(At(1, 0), guest_, 12); memcpy(At(0, 0), host_, 12); lively = true; Go(5); }

    { DWORD full_ = 0, copy_ = 0; lively = false; Go(3);
    float stood_[3], host_[3]; memcpy(stood_, At(1, 0), 12); memcpy(host_, At(0, 0), 12);
    for (int k = 0; k < Size(city[0].vm + 0x20C) && !copy_; k++) {
        DWORD v = D(D(city[0].vm + 0x20C) + 4 * k);
        if (v == parked || !D(v + 0x1340) || !Sitter(v, 0) && W(v + 0x11D0) == 0xFFFF) continue;
        DWORD o = Copy(k);
        if (!o) continue;
        who = 1; memcpy(At(1, 0), Spot_(o), 12); At(1, 0)[2] += 4; Go(4);
        if (Sitter(o, 0) && street[1].NumberOf(o)) { full_ = v; copy_ = o; }
    }
    if (copy_ && !Sitter(copy_, 1)) { who = 1; SetLinkTo(copy_ + 0x11D0 + 36, Look_(1, 3)); D(copy_ + 0x11D4 + 36) = city[1].heads[0]; BYTE may_ = *(BYTE*)(city[1].pm + 0xC4); *(BYTE*)(city[1].pm + 0xC4) = 1; DWORD p = MakePerson(city[1], 0, (const float*)(copy_ + 0xFE0), copy_ + 0x11D0 + 36); *(BYTE*)(city[1].pm + 0xC4) = may_; if (p) SitIn(city[1], p, copy_, 1); }
    bool two = copy_ && Sitter(copy_, 0) && Sitter(copy_, 1); BYTE paint_ = copy_ ? *(BYTE*)(copy_ + 0x140) : 0;
    who = 0; if (full_) { EmptyCar(city[0], full_); D(full_ + 0x1340) = 0; memcpy(At(0, 0), Spot_(full_), 12); At(0, 0)[2] += 2; DoSeat(P(0, 0), full_, 0); }
    Go(4);
    Check("the host pulls a driver out and takes the car: the guest sees them in the very same one, same paint, nobody else in it", two && CarOf(P(1, 1)) == copy_ && !Sitter(copy_, 1) && *(BYTE*)(copy_ + 0x140) == paint_ && Says(1, "the very same one"));
    who = 0; OutOfSeat(P(0, 0)); memcpy(At(0, 0), host_, 12); memcpy(At(1, 0), stood_, 12); Go(20); y = Compare(); Print("after that", y);
    Check("they get out: a street car again", Good(y, 1) && Whole(1)); lively = true; }

    DWORD target = 0, mine = 0;
    lively = false;
    Go(3);
    for (int k = 0; k < Size(city[0].vm + 0x20C) && !mine; k++) { DWORD v = D(D(city[0].vm + 0x20C) + 4 * k); if (D(v + 0x1340) && W(v + 0x11D0) != 0xFFFF) { target = v; mine = Copy(k); } }
    who = 0; if (!Sitter(target, 0)) { DWORD a[2] = {target, 0}, r[8] = {}; Handle(r, 12, a); }
    memcpy(At(1, 0), Spot_(mine), 12); At(1, 0)[2] += 2;
    who = 1; EmptyCar(city[1], mine); DoSeat(P(1, 0), mine, 0);
    city[0].kicked = 0;
    Go(6);
    Check("the guest takes a car with a driver: the host's own driver is out and the partner sits in that very car", CarOf(P(0, 1)) == target && target && city[0].kicked && Says(0, "Your friend took a car off your street"));
    lively = true;
    Go(10);
    int follow = 0, loose = 0;
    for (int i = 0; i < Size(city[1].vm + 0x20C); i++) { DWORD o = D(D(city[1].vm + 0x20C) + 4 * i); if (o != mine && street[1].NumberOf(o) && D(D(o + 0x115C) + 8)) (OnRails(o) ? follow : loose)++; }
    printf("     %d copies only follow, %d do not\n", follow, loose);
    Check("a car the guest drives has its normal physics, all other copies only follow", !OnRails(mine) && D(D(mine + 0x115C) + 0xD8) == 4 && follow > 5 && !loose);
    Check("it stays the guest's car", CarOf(P(1, 0)) == mine && In(city[1].vm + 0x1FC, mine) && CarOf(P(0, 1)) == target);
    who = 1; OutOfSeat(P(1, 0)); At(1, 0)[2] += 2;
    Go(20);
    y = Compare();
    Print("after the guest's ride", y);
    Check("and a shared street car after that", Good(y, 1) && Whole(1));

    { lively = false; Go(3);
    DWORD real_ = 0, copy_ = 0; int loose_ = 0, seen_ = 0;
    float stood_[3]; memcpy(stood_, At(1, 0), 12);
    for (int k = 0; k < Size(city[0].vm + 0x20C) && !copy_; k++) {
        DWORD v = D(D(city[0].vm + 0x20C) + 4 * k), o = Copy(k);
        if (o && o != mine && Flat(Spot_(o), Spot_(v)) < 0.3f && D(D(o + 0x115C) + 8) && !Sitter(o, 0) && Flat(Spot_(o), stood_) > 15) { real_ = v; copy_ = o; }
    }
    bool before_ = copy_ && OnRails(copy_);
    memcpy(At(1, 0), Spot_(copy_), 12); At(1, 0)[2] += 2;
    flip_of = copy_; flips = 0;
    Go(5);
    printf("     next to a standing street car: rails %d, before %d, %d flips, %.2f m from where it stands\n", OnRails(copy_), before_, flips, Flat(Spot_(copy_), Spot_(real_)));
    Check("the guest walks up to a standing street car: it can be driven, and stays where it is", before_ && !OnRails(copy_) && D(D(copy_ + 0x115C) + 0xD8) == 4 && flips == 1 && Flat(Spot_(copy_), Spot_(real_)) < 0.3f && Says(1, "you are next to a car"));
    float at_[3]; memcpy(at_, Spot_(copy_), 12);
    DWORD foot_ = D(P(1, 0) + 0x18C);
    Set(1, 0, 0x18C, P(1, 0) + 0x1CC4);
    drives = real_; F(real_ + 0x19D0)[0] = 4; F(real_ + 0x19D0)[1] = 0; Go(1.5f); drives = 0;
    printf("     drives off: rails %d, moved %.2f here, %.2f there\n", OnRails(copy_), Flat(Spot_(copy_), at_), Flat(Spot_(real_), at_));
    Check("  it drives off on the host's street while they get in: it waits for them", !OnRails(copy_) && Flat(Spot_(copy_), at_) < 0.3f && Flat(Spot_(real_), at_) > 4);
    Set(1, 0, 0x18C, foot_);
    who = 1; EmptyCar(city[1], copy_); DoSeat(P(1, 0), copy_, 0); Go(6);
    Check("  they sit in it: the partner sits in the same one on the host's street", CarOf(P(1, 0)) == copy_ && CarOf(P(0, 1)) == real_ && !OnRails(copy_) && Says(1, "you got into one of your friend's street cars"));
    who = 1; OutOfSeat(P(1, 0)); memcpy(At(1, 0), stood_, 12); Go(20);
    for (int i = 0; i < Size(city[1].vm + 0x20C); i++) { DWORD o = D(D(city[1].vm + 0x20C) + 4 * i); if (o != copy_ && street[1].NumberOf(o) && D(D(o + 0x115C) + 8) && Flat(Spot_(o), stood_) > 12) { seen_++; loose_ += !OnRails(o); } }
    Check("  they get out and walk away: the car stays theirs, all others only follow", seen_ > 5 && !loose_ && !OnRails(copy_) && Whole(1));
    int made_ = city[1].made; lines[1].clear();
    DWORD on_ = D(P(0, 0) + 0x18C);
    Set(0, 0, 0x18C, P(0, 0) + 0x16D0); Go(12); Set(0, 0, 0x18C, on_); Go(3);
    Check("the host is on a ladder for 12 seconds: the guest keeps the street", Copies(1) > 5 && !Says(1, "Your own street is back") && city[1].made <= made_ + 3);
    lively = true; Go(3); }

    lively = false; Go(1); lively = true;
    float back = At(1, 0)[0];
    At(1, 0)[0] += 230; Go(3);
    Check("far apart: the guest's own street is back and nothing of the host's is left", Loud_(1) && !Copies(1) && !Size(city[1].pm + 0x14) && Whole(1) && Says(1, "Your own street is back"));
    for (int k = 0; k < 10; k++) { Traffic(1, k % 3, At(1, 0)[0] + 10 * k, 40, 5, k > 5); Walker(1, At(1, 0)[0] + k, 10, k, 1); }
    DWORD kept_ = 0, real_ = 0;
    for (int k = 0; k < Size(city[0].vm + 0x20C) && !kept_; k++) { DWORD v = D(D(city[0].vm + 0x20C) + 4 * k); int kind_ = 0; while (city[0].types[kind_] != D(v + 0xB0)) kind_++;
        if (!D(v + 0x1348) || !D(city[1].types[kind_] + 0x24)) continue;
        real_ = v; kept_ = Traffic(1, kind_, Spot_(v)[0] + 0.5f, Spot_(v)[2], 0, true); *(BYTE*)(kept_ + 0x1356) = 1; Dye(kept_, (BYTE)((*(BYTE*)(v + 0x19C4) + 2) % 6)); }
    int took = street[1].adopted;
    At(1, 0)[0] = back; Go(14);
    Check("a car of the guest's own stands in the very same place: it is used, and gets the host's paint", kept_ && street[1].adopted > took && street[1].NumberOf(kept_) && *(BYTE*)(kept_ + 0x140) == *(BYTE*)(real_ + 0x140));
    y = Compare();
    Print("together again", y);
    Check("together again: the host's street, none of the guest's", Good(y, 1) && !Own(1));

    who = 1;
    for (int k = Size(city[1].vm + 0x1FC) - 1; k >= 0; k--) FreeCar(city[1], D(D(city[1].vm + 0x1FC) + 4 * k));
    for (int k = Size(city[1].pm + 0x14) - 1; k >= 0; k--) RemoveMan(city[1], D(D(city[1].pm + 0x14) + 4 * k));
    *(BYTE*)(city[1].tm + 0xB4) = *(BYTE*)(city[1].pm + 0xC4) = 1;
    DWORD state = D(P(1, 0) + 0x18C); Set(1, 0, 0x18C, 0); Go(4); Set(1, 0, 0x18C, state);
    Traffic(1, 1, 30, 30, 0, true);
    Go(12);
    y = Compare();
    Print("after a load", y);
    Check("a load on the guest's PC: the street is made again", Good(y, 1) && Whole(1));

    lines[1].clear();
    One(1, KEY_HANDS); Go(1);
    Check("F9 gives the guest their own street", Loud_(1) && !Copies(1) && Whole(1));
    One(1, KEY_HANDS); Go(12);
    Check("F9 again: the host's", Good(Compare(), 1));
    { DWORD o = 0; float stood_[3]; memcpy(stood_, At(1, 0), 12); lively = false; Go(3);
    for (int k = 0; k < Size(city[0].vm + 0x20C) && !o; k++) { DWORD v = D(D(city[0].vm + 0x20C) + 4 * k), c = Copy(k); if (c && D(v + 0x1348) && D(D(c + 0x115C) + 8) && OnRails(c)) o = c; }
    memcpy(At(1, 0), Spot_(o), 12); At(1, 0)[2] += 2; Go(1); same = o && !OnRails(o) && !Sitter(o, 0);
    One(1, KEY_HANDS); Go(1);
    Check("F9 while they stand at the door of a street car: that one stays, as a car of their own", same && In(city[1].vm + 0x1FC, o) && *(BYTE*)(o + 0x10DC) == 2 && !Copies(1) && Whole(1));
    memcpy(At(1, 0), stood_, 12); One(1, KEY_HANDS); Go(12); lively = true; Go(1);
    Check("  and F9 again: the host's street, no car twice", Good(Compare(), 1)); }

    Town_();
    for (int k = 0; k < 61; k++) Traffic(0, rand() % kTypes, Rand(-150, 150), Rand(-150, 150), Rand(-14, 14), k % 2, 1 + rand() % 2);
    for (int k = 0; k < 80; k++) Walker(0, Rand(-80, 80), Rand(-80, 80), rand() % 30, k % 4 ? 1.4f : 0);
    far_bodies = true;
    Go(25);
    DWORD bytes = street[0].bytes;
    Go(20);
    y = Compare(150);
    Print("a full street", y);
    printf("     %.1f KB a second, %d cars and %d people in the host's game, %d and %d here\n", (street[0].bytes - bytes) / 20.0 / 1024, Size(city[0].vm + 0x20C), Size(city[0].pm + 0x14), Size(city[1].vm + 0x20C), Size(city[1].pm + 0x14));
    Check("a full street fits in 25 KB a second", (street[0].bytes - bytes) / 20.0 / 1024 < 25);
    Check("a full street comes over", y.found >= y.cars * 9 / 10 && y.same >= y.found - 2 && y.found_people >= y.people * 8 / 10 && y.sum / y.found < 1);

    Town_();
    chatty = false;
    t_loss = 100;
    bool whole = true; int poor = 0;
    for (int s = 0; s < 150; s++) {
        who = 0;
        if (s % 2) { int k = rand() % Size(city[0].vm + 0x1FC); DWORD v = D(D(city[0].vm + 0x1FC) + 4 * k); if (v != CarOf(P(0, 0)) && v != CarOf(P(0, 1)) && !*(BYTE*)(v + 0x1356)) FreeCar(city[0], v); }
        else Traffic(0, rand() % kTypes, Rand(-150, 150), Rand(-150, 150), Rand(-14, 14), rand() % 2);
        if (s % 3) { if (Size(city[0].pm + 0x14)) { DWORD p = D(D(city[0].pm + 0x14) + 4 * (rand() % Size(city[0].pm + 0x14))); if (D(p + 0x18C) != p + 0x1CC4) RemoveMan(city[0], p); } }
        else for (int k = 0; k < 2; k++) Walker(0, Rand(-80, 80), Rand(-80, 80), rand() % 30, 1.4f);
        Go(1);
        whole &= Whole(1) && Whole(0);
        Tally z = Compare(200);
        poor += s > 15 && z.found < z.cars - 3;
    }
    printf("     %d poor seconds of 135\n", poor);
    Check("two and a half minutes of coming and going with 10% lost: nothing is left over", whole && poor < 14 && Copies(1) <= Own(0) + 12);
    who = 1; One(1, KEY_END); Go(2);
    Check("the end: everything of the host's is gone and the guest's street is on", Loud_(1) && !Copies(1) && !Size(city[1].pm + 0x14) && Whole(1));
    int kept = 0; for (DWORD i = 1; i < linked; i++) { DWORD o = D(links + 8 * i + 4); if (o && D(o) == look_kind) for (int k = 0; k < kLooks; k++) if (city[1].looks[k] == o) kept += D(links + 8 * i) - 1; }
    Check("no link to a look is left behind", !kept);
    Show_(1, "your friend's street:");
    Show_(1, "cars ");
    Show_(1, "Kinds asked");
    Check("nothing was called with wrong values", !m_wrong);
    printf(bad ? "%d FAILED\n" : "all good\n", bad);
    return bad != 0;
}
