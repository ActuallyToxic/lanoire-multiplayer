// Cars on two made-up PCs. Each has its own street with cars, and a body with grip and bumps in every car.
#include "test_two.h"
#include "events.h"
#include "alone.h"

alignas(16) static BYTE pool[0x60000];
static DWORD used;
static DWORD New(int n) { DWORD a = (DWORD)pool + used; used += (n + 31) & ~31; return a; }
static DWORD& D(DWORD a) { return *(DWORD*)a; }
static float* F(DWORD a) { return (float*)a; }
static DWORD Kind(const char* name) {
    DWORD type = New(80), info = New(32), table = New(0x90);
    snprintf((char*)type + 8, 70, ".?AV%s@@", name);
    D(info + 12) = type;
    D(table) = info;
    return table + 4;
}
static const int kCars = 5;
static DWORD seat_link[2][3], car_link[2][kCars];
static DWORD cars[2][kCars], links_at, links, linked, street[2], street_at[2];
static int seats_given[2], stood[2], put[2], refused[2], taken_off[2];
static DWORD drivers[2], drivers_at[2];
static bool no_seat, throw_out, no_exit, solid, hills, rolls;
static float exit_t[2], exit_me[2];
static int exits[2][2];
static DWORD important;
static int removed[2];
static float spin_sign, steer[2], gas[2];
static double fine_ms[2];
static DWORD Link_(DWORD object) { D(links + 8 * linked + 4) = object; return linked++; }
static double RideTime() { return fine_ms[who]; }

extern "C" {
void __cdecl DoSpeed(const float* v, DWORD at) { memcpy((void*)(D(at) + 0x1A0), v, 16); }
void __cdecl DoPlace(const float* m, DWORD c) { put[who]++; memcpy((void*)(c + 0xFE0), m, 64); memset((void*)(D(c + 0x115C) + 0x1A0), 0, 32); }
int __cdecl DoSeat(DWORD person, DWORD car, DWORD seat, DWORD a, DWORD b);
void __cdecl DoStand(DWORD person);
void __cdecl DoNoDriver(DWORD manager, DWORD car, DWORD a);
void FakeNoDriver();
void __cdecl DoRemove(DWORD car);
void __cdecl DoLink(DWORD slot, DWORD object);
void FakeLink();
void FakeRemove();
int __cdecl DoMayGo(DWORD driver);
void FakeMayGo();
void FakeLock(); void FakeWake();
void __cdecl DoLock(DWORD car, DWORD on);
void __cdecl DoWake(DWORD car, const BYTE* how);
void FakeSpeed(); void FakePlace(); void FakeSeat(); void FakeStand();
}
static bool rails = true;
static int paints[2], shades[2];
extern "C" {
void __cdecl DoPaint(DWORD car) { paints[who]++; *(BYTE*)(car + 0x140) = *(BYTE*)(D(D(car + 0xB0) + 0x74) + 0x80 * *(BYTE*)(car + 0x19C4)); }
void __cdecl DoShade(DWORD car) { shades[who]++; *(BYTE*)(car + 0x24C) = *(BYTE*)(car + 0x19C4); }
void FakePaint(); void FakeShade();
}
__asm__(".intel_syntax noprefix\n.globl _FakePaint\n_FakePaint:\n push esi\n call _DoPaint\n add esp, 4\n mov ecx, 0x55555555\n mov edx, ecx\n mov eax, ecx\n ret\n"
        ".globl _FakeShade\n_FakeShade:\n push eax\n call _DoShade\n add esp, 4\n mov ecx, 0x55555555\n mov edx, ecx\n mov eax, ecx\n ret\n.att_syntax prefix\n");
static BYTE Colour(DWORD car) { return *(BYTE*)(car + 0x19C4); }
static bool Painted(DWORD car, BYTE colour) { return Colour(car) == colour && *(BYTE*)(car + 0x140) == 10 + colour && *(BYTE*)(car + 0x24C) == colour; }
static void Give(DWORD type, int colours) { DWORD t = New(0x80 * colours); for (int i = 0; i < colours; i++) *(BYTE*)(t + 0x80 * i) = (BYTE)(10 + i); D(type + 0x74) = t; D(type + 0x78) = t + 0x80 * colours; }
static int locks[2], unlocks[2];
void __cdecl DoLock(DWORD car, DWORD on) { (on ? locks : unlocks)[who]++; *(BYTE*)(car + 0x135B) = (BYTE)on; if (on) D(D(car + 0x115C) + 0xD8) = 6; }
void __cdecl DoWake(DWORD car, const BYTE* how) { if (*how || *(BYTE*)(car + 0x135B)) { printf("FAIL wrong values for full physics\n"); bad++; } D(D(car + 0x115C) + 0xD8) = 4; }
__asm__(".intel_syntax noprefix\n.globl _FakeLock\n_FakeLock:\n push ecx\n push eax\n call _DoLock\n add esp, 8\n ret\n.globl _FakeWake\n_FakeWake:\n push eax\n push esi\n call _DoWake\n add esp, 8\n ret\n.att_syntax prefix\n");
__asm__(".intel_syntax noprefix\n.globl _FakeSpeed\n_FakeSpeed:\n push dword ptr [esp+4]\n push eax\n call _DoSpeed\n add esp, 8\n ret 4\n"
        ".globl _FakePlace\n_FakePlace:\n push ecx\n push eax\n call _DoPlace\n add esp, 8\n ret\n"
        ".globl _FakeSeat\n_FakeSeat:\n mov ecx, esp\n push dword ptr [ecx+16]\n push dword ptr [ecx+12]\n push dword ptr [ecx+8]\n push dword ptr [ecx+4]\n push eax\n call _DoSeat\n add esp, 20\n ret 16\n"
        ".globl _FakeNoDriver\n_FakeNoDriver:\n mov edx, [esp+4]\n movzx eax, al\n push eax\n push edx\n push ecx\n call _DoNoDriver\n add esp, 12\n ret 4\n"
        ".globl _FakeMayGo\n_FakeMayGo:\n push eax\n call _DoMayGo\n add esp, 4\n mov ecx, 0x55555555\n mov edx, ecx\n ret\n"
        ".globl _FakeRemove\n_FakeRemove:\n push eax\n call _DoRemove\n add esp, 4\n mov ecx, 0x55555555\n mov edx, ecx\n ret\n"
        ".globl _FakeLink\n_FakeLink:\n push edx\n push edi\n call _DoLink\n add esp, 8\n mov ecx, 0x55555555\n mov edx, ecx\n mov eax, ecx\n ret\n"
        ".globl _FakeStand\n_FakeStand:\n push eax\n call _DoStand\n add esp, 4\n ret\n.att_syntax prefix\n");
static void __attribute__((thiscall)) FakeSpin(DWORD motion, const float* v) { memcpy((void*)(motion + 0xE0), v, 16); }
static void __stdcall FakeTell(DWORD) {}
static DWORD case_car[2], traffic[2], traffic_at[2];
static int asked[2], gone_back[2];
static double come[2];
static DWORD ordered[2], list_end[2];
static bool no_model;
void __cdecl DoLink(DWORD slot, DWORD object) {
    for (DWORD i = 1; i < linked; i++) if (D(links + 8 * i + 4) == object) { *(WORD*)slot = (WORD)i; return; }
    *(WORD*)slot = (WORD)Link_(object);
}
static void __stdcall FakeSpawn(DWORD c, DWORD) { asked[who]++; come[who] = 2; ordered[who] = EventLinked(D(c + 0x28)); *(BYTE*)(c + 0x13E) = 1; }
static void __stdcall FakeDespawn(DWORD c, DWORD) { gone_back[who]++; *(BYTE*)(c + 0x13E) = 0; if (*(WORD*)(c + 0x138) != 0xFFFF) D(street[who] + 0x210) = D(street[who] + 0x20C); *(WORD*)(c + 0x138) = 0xFFFF; come[who] = 0; }

void __cdecl DoNoDriver(DWORD manager, DWORD car, DWORD a) {
    if (manager != drivers[who] || a || !D(car + 0x1340)) { printf("FAIL wrong values for taking the driver out\n"); bad++; }
    D(car + 0x1340) = 0;
    taken_off[who]++;
}
void __cdecl DoRemove(DWORD car) {
    DWORD a = D(street[who] + 0x20C), end = D(street[who] + 0x210);
    if (*(BYTE*)(car + 0x10DC) != 2) { printf("FAIL a car was removed that is not a street car\n"); bad++; }
    for (; a < end; a += 4) if (D(a) == car) { removed[who]++; D(a) = D(end - 4); D(street[who] + 0x210) = end - 4; return; }
    printf("FAIL a car was removed that is not there\n"); bad++;
}
int __cdecl DoMayGo(DWORD driver) { return driver == important ? 0x5500 : 0x5501; }
static int Index(DWORD person) { return (int)((person - (DWORD)body[who]) / 0x2400); }
static DWORD CarIn(int c, int i) { return D(P(c, i) + 0x18C) == P(c, i) + 0x1CC4 ? EventLinked(D(P(c, i) + 0x1CD4)) : 0; }
static int SeatIs(int c, int i) { return (int)D(P(c, i) + 0x1CD8); }
void __cdecl DoStand(DWORD person) {
    int i = Index(person);
    DWORD car = CarIn(who, i);
    if (car) { *(WORD*)(car + 0x11DE + 36 * SeatIs(who, i)) = 0xFFFF; stood[who]++; }
    Set(who, i, 0x18C, person + 0x1A60);
}
int __cdecl DoSeat(DWORD person, DWORD car, DWORD seat, DWORD a, DWORD b) {
    int i = Index(person);
    if (a != 1 || b != 0 || seat > 3) { printf("FAIL wrong values for the seat\n"); bad++; }
    DoStand(person);
    WORD& s = *(WORD*)(car + 0x11DE + 36 * seat);
    if (no_seat || s != 0xFFFF) { refused[who]++; return 0x5500; }
    s = (WORD)seat_link[who][i];
    if (!seat) D(car + 0x1340) = 0;
    for (int k = 0; k < kCars; k++) if (cars[who][k] == car) Set(who, i, 0x1CD4, car_link[who][k] | 0xABCD0000);
    Set(who, i, 0x1CD8, seat);
    Set(who, i, 0x18C, person + 0x1CC4);
    *(float*)(person + 0x1D04) = 3.40282347e+38f;
    Set(who, i, 0x1CE0, 8);
    seats_given[who]++;
    return 0x5501;
}

static RideGame rg[2];
static Ride ride[2];
static float Angle(DWORD c) { float* m = F(c + 0xFE0); return atan2f(m[8], m[10]); }
static void Turn(DWORD c, float a) { float* m = F(c + 0xFE0); m[0] = cosf(a); m[2] = -sinf(a); m[8] = sinf(a); m[10] = cosf(a); m[5] = m[15] = 1; }
static float Rand(float a, float b) { return a + (b - a) * rand() / RAND_MAX; }
static float* Spot_(DWORD c) { return F(c + 0x1010); }
static void Cars(int c, float dt) {
    fine_ms[c] += dt * 1000;
    if (come[c] > 0 && !no_model && (come[c] -= dt) <= 0) {
        D(cars[c][kCars - 1] + 0xB0) = ordered[c];
        D(street[c] + 0x210) = list_end[c]; D(street[c] + 0x20C) = list_end[c] - 4;
        memcpy((void*)(cars[c][kCars - 1] + 0xFE0), (void*)(case_car[c] + 0x150), 64);
        *(WORD*)(case_car[c] + 0x138) = (WORD)car_link[c][kCars - 1];
        D(cars[c][kCars - 1] + 0x1340) = 1;
    }
    DWORD mine = CarIn(c, 0);
    if (mine && SeatIs(c, 0)) mine = 0;
    for (DWORD k : cars[c]) {
        DWORD b = D(k + 0x115C);
        if (!b || !D(b + 8)) continue;
        float *v = F(b + 0x1A0), *w = F(b + 0x1B0);
        if (k == mine) {
            float fast = v[0] * sinf(Angle(k)) + v[2] * cosf(Angle(k));
            fast += (gas[c] - fast) * dt * 1.5f;
            v[0] = sinf(Angle(k)) * fast;
            v[2] = cosf(Angle(k)) * fast;
            w[1] = spin_sign * steer[c] * (fast < 5 ? fast / 5 : 1);
        } else if (D(b + 0xD8) == 6) {
            float* m = F(k + 0xFE0);
            float x = spin_sign * w[0] * dt, z = spin_sign * w[2] * dt;
            for (int r = 0; r < 12; r += 4) {
                float a = m[r], h = m[r + 1], c_ = m[r + 2];
                m[r] = a - z * h; m[r + 1] = h + z * a - x * c_; m[r + 2] = c_ + x * h;
                float n = sqrtf(m[r] * m[r] + m[r + 1] * m[r + 1] + m[r + 2] * m[r + 2]);
                for (int i = 0; i < 3; i++) m[r + i] /= n;
            }
        } else {
            if (rolls && !*(BYTE*)(D(k + 0x134C) + 0x22)) { v[0] += 1.5f * dt; v[2] += 1.5f * dt; }
            float fast = sqrtf(v[0] * v[0] + v[2] * v[2]), slow = fast > 0 ? fmaxf(0, fast - 6 * dt) / fast : 0;
            if (fast > 0.05f) { v[0] = v[0] * slow + Rand(-0.1f, 0.1f); v[2] = v[2] * slow + Rand(-0.1f, 0.1f); }
            w[1] *= 0.97f;
        }
        if (solid && k != mine)
            for (DWORD x = D(street[c] + 0x20C); x < D(street[c] + 0x210); x += 4) {
                DWORD o = D(x);
                float ox = Spot_(o)[0] - Spot_(k)[0], oz = Spot_(o)[2] - Spot_(k)[2];
                if (o != k && ox * ox + oz * oz < 9 && ox * v[0] + oz * v[2] > 0) v[0] = v[2] = 0;
            }
        if (*(BYTE*)(k + 0x10DD) < 2) *(BYTE*)(k + 0x10DD) = v[0] * v[0] + v[2] * v[2] < 0.2f;
        for (int i = 0; i < 3; i++) Spot_(k)[i] += v[i] * dt;
        if (D(b + 0xD8) == 6 && k != mine) {
            float *m = F(k + 0xFE0), y = spin_sign * w[1] * dt;
            for (int r = 0; r < 12; r += 4) { float a = m[r], h = m[r + 2]; m[r] = a * cosf(y) + h * sinf(y); m[r + 2] = h * cosf(y) - a * sinf(y); }
        } else Turn(k, Angle(k) + spin_sign * w[1] * dt);
        if (hills && k == mine) {
            float *m = F(k + 0xFE0), h = Angle(k), s = 0.2f * cosf(Spot_(k)[0] / 15) * sinf(h), p = atanf(s);
            Spot_(k)[1] = 5 + 3 * sinf(Spot_(k)[0] / 15);
            m[8] = sinf(h) * cosf(p); m[9] = sinf(p); m[10] = cosf(h) * cosf(p);
            m[4] = -sinf(h) * sinf(p); m[5] = cosf(p); m[6] = -cosf(h) * sinf(p);
            m[0] = cosf(h); m[1] = 0; m[2] = -sinf(h);
        }
    }
    for (int i = 0; i < 2; i++)
        if (DWORD k = CarIn(c, i)) { memcpy(At(c, i), Spot_(k), 12); At(c, i)[0] += SeatIs(c, i) ? 0.5f : -0.5f; }
    if (DWORD k = CarIn(c, 1)) {
        if (*(float*)(P(c, 1) + 0x1D04) <= 0 && !no_exit && D(P(c, 1) + 0x1CE0) == 8 && *(BYTE*)(k + 0x10DD)) { Set(c, 1, 0x1CE0, 2); exit_t[c] = 2.5f; }
    }
    for (int i = 0; i < 2; i++) {
        DWORD k = CarIn(c, i);
        if (!k || D(P(c, i) + 0x1CE0) != 2) continue;
        exits[c][i]++;
        if ((i || exit_me[c]) && ((i ? exit_t[c] : exit_me[c]) -= dt) <= 0) {
            *(WORD*)(k + 0x11DE + 36 * SeatIs(c, i)) = 0xFFFF;
            Set(c, i, 0x18C, P(c, i) + 0x1A60);
            At(c, i)[2] += 1.8f;
            if (!i) exit_me[c] = 0;
        }
    }
    if (throw_out && c == 1 && CarIn(1, 1)) { DWORD keep = who; who = 1; DoStand(P(1, 1)); who = keep; }
}
static void Street() {
    World(6);
    used = 0;
    memset(pool, 0, sizeof pool);
    links_at = New(4); DWORD m = New(0x20); links = New(8 * 80); D(links_at) = m; D(m + 8) = links; linked = 1;
    EventLinks(links_at);
    no_seat = throw_out = no_exit = solid = hills = rolls = no_model = false;
    important = 0;
    memset(exits, 0, sizeof exits);
    exit_me[0] = exit_me[1] = 0;
    spin_sign = 1;
    DWORD kind = Kind("VehicleInstance"), hk = Kind("hkpRigidBody"), dyn = Kind("CarDynamicsInstance"), motion = Kind("hkpBoxMotion"), sit = Kind("Actor_Vehicle"), foot = Kind("Actor_OnFoot"), case_kind = Kind("CaseVehicle"), type_kind = Kind("VehicleType"), actor = Kind("Actor");
    D(motion + 0x44) = (DWORD)FakeSpin;
    static const char* const kNames[2][kCars] = {{"Nash_600", "Buick_Super", "Ford_Coupe", "Nash_600", "Cadillac"}, {"Ford_Coupe", "Buick_Super", "Nash_600", "Chevrolet", "Nash_600"}};
    for (int c = 0; c < 2; c++) {
        fine_ms[c] = 1e6 + c * 7e7;
        gas[c] = steer[c] = 0;
        seats_given[c] = stood[c] = put[c] = refused[c] = 0;
        street[c] = New(0x220); street_at[c] = New(4); D(street_at[c]) = street[c];
        DWORD list = New(4 * kCars);
        D(street[c] + 0x20C) = list; D(street[c] + 0x210) = list_end[c] = list + 4 * kCars;
        for (int k = 0; k < kCars; k++) {
            DWORD v = cars[c][k] = New(0x1A00), b = New(0x400), p = New(0x900), t = New(0x80), name = New(20);
            D(v) = kind; D(t) = type_kind; D(b) = hk; D(p) = dyn; D(b + 8) = 1; D(b + 0xD0) = motion;
            D(v + 0x115C) = b; D(v + 0x134C) = p; D(v + 0xB0) = t; D(t + 0xC) = name;
            strcpy((char*)name, kNames[c][k]);
            Give(t, 8); *(BYTE*)(v + 0x19C4) = *(BYTE*)(v + 0x24C) = (BYTE)(c ? k : 7 - k); *(BYTE*)(v + 0x140) = 10 + Colour(v);
            for (int s = 0; s < 4; s++) { D(v + 0x11DC + 36 * s) = 0xFFFF0002; }
            float* at = Spot_(v);
            at[0] = 3 + 14 * k; at[1] = 5; at[2] = 8;
            Turn(v, 1.57f);
            D(list + 4 * k) = v;
            car_link[c][k] = Link_(v);
        }
        asked[c] = gone_back[c] = paints[c] = shades[c] = 0;
        come[c] = 0;
        DWORD cc = case_car[c] = New(0x200), cn = New(24), cl = New(4);
        traffic[c] = New(0x180); traffic_at[c] = New(4); D(traffic_at[c]) = traffic[c]; D(cl) = cc;
        D(traffic[c] + 0x174) = cl; D(traffic[c] + 0x178) = cl + 4;
        D(cc) = case_kind; D(cc + 0xC) = cn; strcpy((char*)cn, "Detective_Buick");
        *(WORD*)(cc + 0x138) = 0xFFFF; *(WORD*)(cc + 0x28) = (WORD)Link_(D(cars[c][4] + 0xB0)); *(BYTE*)(cc + 0xE5) = 1;
        DWORD types = New(4 * kCars + 4), other = New(0x80), on = New(20); D(street[c] + 0x18) = types; D(street[c] + 0x1C) = types + 4 * kCars + 4;
        D(other) = type_kind; D(other + 0xC) = on; strcpy((char*)on, c ? "Cadillac" : "Hudson"); D(types + 4 * kCars) = other;
        for (int k = 0; k < kCars; k++) D(types + 4 * k) = D(cars[c][k] + 0xB0);
        taken_off[c] = removed[c] = 0;
        drivers[c] = New(16); drivers_at[c] = New(4); D(drivers_at[c]) = drivers[c];
        for (int i = 0; i < 3; i++) {
            DWORD a = New(0x280); D(a) = actor; Set(c, i, 0xC8, a); *(float*)(P(c, i) + 0x9E0) = 100;
            Set(c, i, 0x1A60, foot); Set(c, i, 0x1CC4, sit);
            seat_link[c][i] = Link_(D(P(c, i) + 0xC8));
        }
        rg[c] = {{(DWORD)FakePlace, (DWORD)FakeSpeed, (DWORD)FakeTell, street_at[c], rails ? (DWORD)FakeLock : 0, (DWORD)FakeWake}, (DWORD)FakeSeat, (DWORD)FakeStand, traffic_at[c], case_kind, (DWORD)FakeSpawn, (DWORD)FakeDespawn, drivers_at[c], (DWORD)FakeNoDriver, (DWORD)FakeRemove, (DWORD)FakeMayGo, (DWORD)FakeLink, (DWORD)FakePaint, (DWORD)FakeShade, RideTime};
        memset(&ride[c], 0, sizeof ride[c]);
        ride[c].game = &rg[c];
        t[c].ride = &ride[c];
    }
    Begin(0, HOST); Begin(1, GUEST); Go(8);
}
static void GetIn(int c, int k, int seat = 0) { who = c; DoSeat(P(c, 0), cars[c][k], seat, 1, 0); }
static void GetOut(int c) { who = c; DWORD k = CarIn(c, 0); DoStand(P(c, 0)); if (k) At(c, 0)[2] += 2; gas[c] = 0; }
static void Laps(int c, float seconds) {
    for (float s = 0; s < seconds; s += 6) { gas[c] = Rand(6, 17); steer[c] = Rand(0.25f, 0.5f); Go(3); steer[c] = Rand(-0.1f, 0.4f); Go(3); }
    gas[c] = steer[c] = 0;
    Go(5);
}
static DWORD Theirs(int c) { return CarIn(c, 1); }
static BYTE& Safe(int c, int i) { return *(BYTE*)(D(P(c, i) + 0xC8) + 0x1D9); }
static float Gap(int c) { DWORD k = Theirs(c), r = CarIn(!c, 0); return k && r ? Flat(Spot_(k), Spot_(r)) : 999; }
static void Show(int c, const char* t) { size_t a = lines[c].rfind(t); if (a != std::string::npos) printf("     %s\n", lines[c].substr(a, lines[c].find('\n', a) - a).c_str()); }

int main() {
    float slid = 0, hop = 0;
    srand(11);
    more = Cars;
    t_now = 0xFFFE0000;
    CarWord w = {7, 9, 2, {}, "Nash_600", {-0.35f, 1, 0, 5}, true, 513}, r;
    BYTE b[kCarSize];
    float tilt[16] = {0.8f, 0, -0.6f, 0, 0, 1, 0, 0, 0.6f, 0, 0.8f, 0, 100, 5, -300, 1};
    memcpy(w.m, tilt, 64);
    PackCar(w, b);
    bool same = UnpackCar(b, kCarSize, &r) && r.count == 7 && r.clock == 9 && r.seat == 2 && !strcmp(r.type, "Nash_600");
    for (int i = 0; i < 16; i++) same &= fabsf(r.m[i] - tilt[i]) < 0.001f;
    same &= r.number == 513 && r.hand && fabsf(r.pedals[0] + 0.35f) < 0.001f && r.pedals[1] == 1 && r.pedals[2] == 0 && r.pedals[3] == 1.27f;
    Check("a car goes into 88 bytes and comes out the same", same);
    w.colour = 37; PackCar(w, b); same = UnpackCar(b, kCarSize, &r) && r.colour == 37 && !b[79];
    b[78] = 0; same &= UnpackCar(b, kCarSize, &r) && r.colour == 0xFF && !strcmp(r.type, "Nash_600");
    w.colour = 0; PackCar(w, b); same &= UnpackCar(b, kCarSize, &r) && r.colour == 0;
    w.colour = 0xFF; PackCar(w, b); same &= UnpackCar(b, kCarSize, &r) && r.colour == 0xFF && !b[78];
    memset(w.type, 'x', 39); w.colour = 5; PackCar(w, b); same &= UnpackCar(b, kCarSize, &r) && r.colour == 0xFF && strlen(r.type) == 39;
    Check("its paint goes along, and a friend with an older version just sends none", same);
    int through = 0;
    for (int i = 0; i < 300000; i++) { for (BYTE& x : b) x = (BYTE)rand(); memcpy(b, "LNMP\1\6\0\0", 8); b[79] = b[84] = b[85] = b[86] = b[87] = 0; through += UnpackCar(b, kCarSize, &r); }
    printf("     %d of 300000 random messages look like a car\n", through);
    Check("rubbish is not taken for a car", through < 300 && !UnpackCar(b, 63, &r));

    Street();
    Check("both walk together before any car", t[0].follow.partner == P(0, 1) && t[1].follow.partner == P(1, 1));
    GetIn(0, 0); Go(1.5f);
    Check("the host gets in: the guest's partner sits at a wheel", Theirs(1) && !SeatIs(1, 1) && Says(1, "Your friend drives a Nash_600"));
    Check("the name stays on the partner in the car", t[1].body == P(1, 1) && t[0].body == P(0, 1));
    Check("it is the same kind of car, the nearest one", Theirs(1) == cars[1][2] && Gap(1) < 1);
    Check("he is held and not told to walk", held[1] == P(1, 1) && !t[1].follow.partner && !walking[1]);
    Check("it has the paint of the real one, put on once", Painted(Theirs(1), Colour(cars[0][0])) && paints[1] == 1 && shades[1] == 1 && Says(1, "gets the paint of theirs"));
    Laps(0, 120);
    Check("and keeps it, without painting it again and again", Painted(Theirs(1), Colour(cars[0][0])) && paints[1] == 1);
    Show(1, "their car:");
    printf("     standing %.2f m off, put back %d times, %lu messages lost\n", Gap(1), ride[1].placed, ride[1].lost);
    Check("two minutes of driving: it stays with the real one", ride[1].steered > 100 && !ride[1].placed && !ride[1].wide && Gap(1) < 0.6f);
    Check("the host's own cars were not touched", !put[0] && !paints[0] && seats_given[0] == 1 && CarIn(0, 0) == cars[0][0]);
    int g = seats_given[1];
    memcpy(At(1, 0), Spot_(Theirs(1)), 12); At(1, 0)[2] += 2.5f;
    One(1, KEY_CAR); Go(1.5f);
    Check("F6 next to it: the guest sits beside the driver", CarIn(1, 0) == Theirs(1) && SeatIs(1, 0) == 1 && seats_given[1] == g + 1 && Says(1, "you ride along"));
    Check("the host sees the partner get in next to them", CarIn(0, 1) == cars[0][0] && SeatIs(0, 1) == 1 && Says(0, "Your friend rides along in your Nash_600"));
    Laps(0, 200);
    Show(1, "their car:");
    Check("over 3 minutes in one car", ride[1].along > 180 && ride[0].rode > 180 && !ride[1].placed && Gap(1) < 0.6f && CarIn(1, 0) && CarIn(0, 1));
    gas[0] = 14; Go(4); One(1, KEY_CAR); Go(0.5f);
    Check("F6 while it drives: stay in", CarIn(1, 0) && Says(1, "wait until the car stands still"));
    gas[0] = 0; Go(6); One(1, KEY_CAR); Go(2);
    Check("F6 when it stands: the guest is out, next to the car", !CarIn(1, 0) && Flat(At(1, 0), Spot_(Theirs(1))) < 3 && Flat(At(1, 0), Spot_(Theirs(1))) > 1.5f);
    Go(3);
    Check("the partner on the host's PC is out too, where the guest is", !CarIn(0, 1) && Flat(At(0, 1), At(1, 0)) < 2);
    GetOut(0); Go(6);
    Check("the host gets out: the partner is out and follows on foot again", !Theirs(1) && t[1].follow.partner == P(1, 1) && t[0].follow.partner == P(0, 1) && Off(1) < 2 && Off(0) < 2);
    Walk(0, 0, 1.7f); Go(10); Walk(0, 0, 0); Go(3);
    Check("and walks along as before", Off(1) < 2);
    memcpy(At(0, 0), Spot_(cars[0][0]), 12); At(0, 0)[2] += 2; DWORD was = ride[1].car; GetIn(0, 0); Go(2);
    Check("the host gets in again: the same car is used", Theirs(1) == was);
    One(0, KEY_END); Go(3);
    Check("it ends: everyone is out, nobody is held, and there is a result", !Theirs(1) && !held[1] && !held[0] && Says(0, "RESULT CARS") && Says(1, "your friend is gone"));
    One(1, KEY_END); Go(2);
    Show(1, "cars: friend"); Show(1, "their car: average"); Show(1, "the bodies'"); Show(1, "RESULT CARS");
    Check("over 5 minutes, and the cars pass", Says(1, "RESULT CARS: PASS"));

    Street(); GetIn(0, 0); GetIn(1, 0); Go(3);
    Check("each in their own car: both see the other one at a wheel", Theirs(0) && Theirs(1) && !SeatIs(0, 1) && !SeatIs(1, 1) && Theirs(1) != cars[1][0] && Theirs(0) != cars[0][0]);
    Check("both have the other one's paint, and nobody's own car is painted", Painted(Theirs(0), Colour(cars[1][0])) && Painted(Theirs(1), Colour(cars[0][0])) && Colour(cars[0][0]) == 7 && Colour(cars[1][0]) == 0);
    for (int i = 0; i < 12; i++) { gas[0] = Rand(5, 12); gas[1] = Rand(5, 12); steer[0] = 0.4f; steer[1] = -0.4f; Go(5); }
    gas[0] = gas[1] = 0; Go(5);
    printf("     %.2f and %.2f m off, put back %d and %d times\n", Gap(0), Gap(1), ride[0].placed, ride[1].placed);
    Check("a minute like that: both stay right", Gap(0) < 0.6f && Gap(1) < 0.6f && !ride[0].placed && !ride[1].placed && !ride[0].wide && !ride[1].wide);
    GetOut(0); GetOut(1); memcpy(At(1, 0), At(0, 0), 12); At(1, 0)[0] += 9; Go(6);
    Check("both get out and walk on", !Theirs(0) && !Theirs(1) && held[0] && held[1]);

    for (int way = 1; way > -2; way -= 2) {
        Street(); hills = true; spin_sign = (float)way; for (DWORD k : cars[1]) D(D(k + 0x115C) + 0xD8) = 6;
        GetIn(0, 0); Laps(0, 90);
        float *a = F(cars[0][0] + 0xFE0), *b_ = F(Theirs(1) + 0xFE0), high = fabsf(a[13] - b_[13]), lean = a[4] * b_[4] + a[5] * b_[5] + a[6] * b_[6];
        slid = ride[1].slid; hop = ride[1].hopped; Go(20);
        printf("     over hills without gravity: worst %.2f m off, %.2f m in height, at the end %.3f m and leaning %.4f. Standing for 20 s it moved %.3f m and %.3f m up and down\n", ride[1].worst, ride[1].high, high, lean, ride[1].slid - slid, ride[1].hopped - hop);
        Check("a car without gravity stays on the road, up and down hills, and stands still when theirs does", ride[1].steered > 90 && ride[1].high < 0.25f && high < 0.02f && lean > 0.999f && ride[1].slid - slid < 0.05f && ride[1].hopped - hop < 0.02f && Gap(1) < 0.05f && !ride[1].placed);
        DWORD c_ = Theirs(1); GetOut(0); Go(6); float was_[3]; memcpy(was_, Spot_(c_), 12); Go(20);
        Check("  they get out: it stays where it is", !Theirs(1) && Flat(was_, Spot_(c_)) < 0.02f && fabsf(was_[1] - Spot_(c_)[1]) < 0.02f && Flat(Spot_(c_), Spot_(cars[0][0])) < 0.2f);
    }
    Street(); rolls = true; GetIn(0, 0); Laps(0, 12); slid = ride[1].slid; Go(20);
    printf("     a car that rolls away without a hand brake: it moved %.2f m in 20 s\n", ride[1].slid - slid);
    Check("their car stands: ours has the hand brake on and does not roll", ride[1].slid - slid < 0.6f && Gap(1) < 0.1f && *(BYTE*)(D(Theirs(1) + 0x134C) + 0x22) == 1);
    { DWORD p = D(cars[0][0] + 0x134C); F(p + 0x24)[0] = 0.3f; F(p + 0x24)[1] = 0.8f; gas[0] = 9; Go(3); DWORD q = D(Theirs(1) + 0x134C);
    Check("they drive: the wheels turn like theirs, and the hand brake is off", fabsf(F(q + 0x24)[0] - 0.3f) < 0.01f && fabsf(F(q + 0x24)[1] - 0.8f) < 0.01f && !*(BYTE*)(q + 0x22)); }

    Street(); { DWORD cc = case_car[1], own = EventLinked(D(cc + 0x28)); GetIn(0, 4); Go(8); char n_[40]; if (Theirs(1)) What(Theirs(1), n_, sizeof n_);
    Check("they take a kind of car that is not on your street: the game is asked for exactly that kind, and it is used", Theirs(1) && !strcmp(n_, "Cadillac") && asked[1] == 1 && Says(1, "Detective_Buick as a Cadillac") && Gap(1) < 0.5f);
    Check("  the story car's own kind is put back at once", EventLinked(D(cc + 0x28)) == own && *(BYTE*)(cc + 0xE5) == 1 && *(BYTE*)(cc + 0x190) == 1);
    GetOut(0); Go(5); memcpy(At(0, 0), Spot_(cars[0][1]), 12); GetIn(0, 1); Go(8); if (Theirs(1)) What(Theirs(1), n_, sizeof n_);
    Check("  they change to another kind: the first one is given back and the game is asked for the other", Theirs(1) && !strcmp(n_, "Buick_Super") && asked[1] == 2 && gone_back[1] == 1 && Gap(1) < 0.5f && EventLinked(D(cc + 0x28)) == own); }
    Street(); no_model = true; GetIn(0, 4); Go(6); { bool waits = !Theirs(1); Go(8);
    Check("that kind does not come: another one after 8 seconds, once", waits && Theirs(1) && asked[1] == 1 && gone_back[1] == 1 && Says(1, "did not give a Cadillac")); }
    Check("  a car of another kind keeps its own paint", Theirs(1) && !paints[1]);
    Street(); D(D(cars[1][2] + 0xB0) + 0x78) = D(D(cars[1][2] + 0xB0) + 0x74) + 0x80 * 3; GetIn(0, 0); Go(4);
    Check("a paint number this game does not have is not used", Theirs(1) == cars[1][2] && !paints[1] && Painted(cars[1][2], 2));
    Street(); *(BYTE*)(cars[0][0] + 0x19C4) = 0xFF; GetIn(0, 0); Go(4);
    Check("a car with a paint of its own, outside the list: ours stays as it is", Theirs(1) == cars[1][2] && !paints[1]);
    *(BYTE*)(cars[0][0] + 0x19C4) = 4; Go(1);
    Check("their paint changes: ours too", Painted(cars[1][2], 4) && paints[1] == 1);
    Street(); GetIn(1, 3); Go(4);
    Check("a kind your game does not know: another one at once", Theirs(0) && !asked[0] && Says(0, "does not know a Chevrolet"));

    Street(); spin_sign = -1; GetIn(0, 0); Laps(0, 40);
    Check("cars that count turns the other way: noticed, then followed", Says(1, "the other way round") && Gap(1) < 0.6f);
    Street(); t_loss = 250; t_jitter = 120; t_delay = 90; GetIn(0, 0); Laps(0, 90);
    Show(1, "their car:");
    printf("     lost %lu of %lu\n", ride[1].lost, ride[1].got);
    Check("a bad line, a quarter lost: still near", Gap(1) < 1 && ride[1].wide * 20 < ride[1].steered * 60);

    Street(); GetIn(0, 0); Go(2); gas[0] = 15; Go(5); frozen[0] = true; Go(10); DWORD k = Theirs(1); float at[3]; memcpy(at, Spot_(k), 12); Go(10);
    Check("the driver's game stops: the car stops, the partner stays in", k && Theirs(1) == k && Flat(at, Spot_(k)) < 0.5f);
    frozen[0] = false; Go(4);
    Check("and goes on after it", Gap(1) < 9 && Theirs(1));
    gas[0] = 0; Go(6); frozen[0] = true; Go(70);
    Check("nothing for over a minute: the partner gets out", !Theirs(1) && Says(1, "nothing from your friend for a minute"));

    Street(); GetIn(0, 0); Go(2); k = Theirs(1); D(street[1] + 0x20C) += 4 * 3; Go(3);
    Check("the car disappears from the street: another one is taken", Theirs(1) && Theirs(1) != k && Says(1, "the car is gone"));
    Street(); D(street[1] + 0x20C) = D(street[1] + 0x210); GetIn(0, 0); Go(8);
    Check("no car on the street: the game is asked for one, once, and it is used", Theirs(1) == cars[1][kCars - 1] && asked[1] == 1 && Says(1, "Within 200 m: 0 cars") && Gap(1) < 0.6f);
    One(1, KEY_END); Go(2);
    Check("and it is given back at the end", gone_back[1] == 1 && !D(case_car[1] + 0x150) && !*(BYTE*)(case_car[1] + 0x190) && !Theirs(1));
    Street(); D(street[1] + 0x20C) = D(street[1] + 0x210); *(BYTE*)(case_car[1] + 0x190) = 1; GetIn(0, 0); Go(32);
    size_t n = 0, a = 0; while ((a = lines[1].find("No empty car near", a)) != std::string::npos) { n++; a++; }
    Check("none to give either: said, not over and over", !Theirs(1) && !asked[1] && n >= 2 && n <= 5);
    Street(); for (DWORD k : cars[1]) *(BYTE*)(k + 0x10DD) = 3; D(cars[1][2] + 0x1340) = 1; *(WORD*)(cars[1][1] + 0x11DE) = (WORD)seat_link[1][2]; D(D(cars[1][0] + 0x115C) + 8) = 0; *(BYTE*)(case_car[1] + 0x190) = 1;
    GetIn(0, 0); Go(2);
    Check("cars that cannot be used: the log says why", Says(1, "5 cars, 1 with people in them, 1 driven by the game, 1 without a body, 2 lying on their side"));
    Street(); GetIn(0, 0); no_seat = true; Go(9);
    Check("the game gives no seat: tried now and then, nobody gets lost", !Theirs(1) && refused[1] >= 2 && refused[1] < 8 && Says(1, "did not give the partner that seat"));
    Street(); GetIn(0, 0); Go(2); throw_out = true; Go(6); throw_out = false; Go(4);
    Check("the game takes him out: he is put back in", Theirs(1) && Says(1, "The game took the partner out"));
    Street(); GetIn(0, 0); Go(2); manager[1][5] = P(1, 2); Go(1);
    Check("another partner, as after a load: the old one is not touched any more", ride[1].who != P(1, 1));
    Street(); GetIn(0, 0); Go(2); manager[1][5] = 0; manager[1][4] = 0xDEAD0000; Go(3);
    Check("everybody gone, as in a load: nothing is read from them", !ride[1].who && !held[1]);
    Street(); GetIn(0, 0); Go(2); One(1, KEY_HANDS); Go(3); bool out = !Theirs(1) && !held[1]; One(1, KEY_HANDS); Go(5);
    Check("F9 lets him out, F9 again puts him back in", out && Theirs(1));
    Street(); GetIn(0, 0); Go(2); gas[0] = 20; Go(18); bool seen = Theirs(1); Go(8); k = ride[1].car;
    printf("     %.0f m away, the partner %.0f m from the friend\n", Flat(At(1, 0), At(0, 0)), Off(1));
    Check("300 m away: still seen driving. Over 400 m: out of the car, but kept near the friend", seen && !Theirs(1) && Says(1, "too far away") && held[1] == P(1, 1) && Off(1) < 40);
    Go(10); gas[0] = 0; Go(4); steer[0] = 0; Turn(cars[0][0], Angle(cars[0][0]) + 3.14159f); gas[0] = 20; Go(24);
    Check("they drive back: in a car again, the same one, nothing asked for", Theirs(1) == k && !asked[1] && Gap(1) < 6);
    n = 0, a = 0; while ((a = lines[1].find("drives too far away from you", a)) != std::string::npos) { n++; a++; }
    Check("it is not said over and over", n == 1);
    Street(); D(street[1] + 0x20C) = D(street[1] + 0x210); GetIn(0, 0); Go(8); k = Theirs(1);
    D(street[1] + 0x210) = D(street[1] + 0x20C); *(WORD*)(case_car[1] + 0x138) = 0xFFFF; Go(1); bool lost_ = !Theirs(1) && k; D(street[1] + 0x210) += 4; D(street[1] + 0x20C) = D(street[1] + 0x210); Go(12);
    Check("the car the game gave vanishes: given back, and a new one is asked for", lost_ && gone_back[1] == 1 && asked[1] == 2 && Theirs(1) && Says(1, "asked for is gone"));
    Street(); memcpy(At(1, 0), Spot_(cars[0][0]), 12); GetIn(0, 0); Go(3); out = Says(1, "step aside") && !Theirs(1); At(1, 0)[2] += 6; Go(3);
    Check("you stand where the car has to be: it waits until you step aside", out && Theirs(1));
    Street(); One(1, KEY_CAR); Go(1); Check("F6 without a friend at the wheel: said", Says(1, "not driving a car near you"));
    GetIn(0, 0); Go(3); At(1, 0)[2] += 30; One(1, KEY_CAR); Go(1); Check("F6 too far from the car: said", Says(1, "go closer than 8") && !CarIn(1, 0));
    GetIn(1, 4); Go(1); One(1, KEY_CAR); Go(1); Check("F6 at the wheel yourself: said", Says(1, "you are at the wheel") && CarIn(1, 0));
    Street(); GetIn(0, 0); Go(3); memcpy(At(1, 0), Spot_(Theirs(1)), 12); At(1, 0)[2] += 2.5f; One(1, KEY_CAR); Go(2); One(1, KEY_END); Go(3);
    Check("the guest ends it from inside the car: both are out", !CarIn(1, 0) && !CarIn(1, 1) && !held[1] && !t[1].role);
    Check("and on the host's PC the partner is out too", !CarIn(0, 1) && Says(0, "The partner gets out of the car"));
    Street(); GetIn(0, 0); Go(3); GetOut(0); GetIn(0, 1); Go(3);
    Check("the host changes cars: the partner changes too", Theirs(1) == cars[1][1]);
    Check("and was put next to the old one only for a moment", seats_given[1] == 2 && held[1] == P(1, 1));
    GetOut(0); GetIn(0, 2); D(street[1] + 0x210) = D(street[1] + 0x20C); Go(2); GetOut(0); Go(6);
    Check("changing to one that is not on this street, then on foot: he is not left behind in a car", !Theirs(1) && t[1].follow.partner == P(1, 1));
    Street(); GetIn(0, 0); Go(3); who = 1; DoStand(P(1, 1)); GetIn(1, 2); Go(4);
    Check("you take the wheel of your friend's car: they get another one", CarIn(1, 0) == cars[1][2] && Theirs(1) && Theirs(1) != cars[1][2]);
    Street(); t[0].ride = 0; Set(0, 0, 0x18C, P(0, 0) + 0x1CC4); Go(9);
    Check("a friend with an older version: said once", Says(1, "Do both have the newest version") && !Theirs(1));

    Street(); GetIn(0, 0); D(street[1] + 0x20C) += 4 * 3; for (int i = 3; i < kCars; i++) D(cars[1][i] + 0x1340) = 1;
    *(WORD*)(case_car[1] + 0x138) = (WORD)car_link[1][3]; Go(3);
    Check("a story car that stands still with the game's driver in it is used, nothing is asked for", Theirs(1) == cars[1][3] && !asked[1] && !D(cars[1][3] + 0x1340) && !taken_off[1]);
    gas[0] = 12; Go(3); D(cars[1][3] + 0x1340) = 1; Go(3); gas[0] = 0; Go(5);
    Check("the game puts its driver back in on the way: out again, once, and it stays right", taken_off[1] == 1 && Theirs(1) && Gap(1) < 0.6f && Says(1, "put its own driver in their car"));
    Street(); D(street[1] + 0x20C) += 4 * 3; for (int i = 3; i < kCars; i++) D(cars[1][i] + 0x1340) = 1;
    *(WORD*)(case_car[1] + 0x138) = (WORD)car_link[1][3]; F(D(cars[1][3] + 0x115C) + 0x1A0)[0] = 9; *(BYTE*)(case_car[1] + 0x190) = 1; GetIn(0, 0); Go(0.3f);
    Check("a story car that drives is left alone", !Theirs(1) && D(cars[1][3] + 0x1340) && Says(1, "2 driven by the game"));

    auto Same = [&](DWORD a, DWORD b) { return Flat(Spot_(a), Spot_(b)) < 0.3f && fabsf(Turned(Angle(a) - Angle(b))) < 0.1f; };
    Street(); GetIn(0, 0); Laps(0, 20); k = Theirs(1); gas[0] = 9; Go(3); gas[0] = 0; int before = put[1]; GetOut(0); Go(6);
    printf("     %.2f m apart after the driver jumped out\n", Flat(Spot_(cars[0][0]), Spot_(k)));
    Check("the driver gets out while it rolls: both cars end in the same place, with no jump", !Theirs(1) && Same(cars[0][0], k) && put[1] == before);
    at[0] = Spot_(k)[0]; at[1] = Spot_(k)[2]; put[1] = 0;
    Spot_(k)[0] += 30; Spot_(k)[2] += 9; memcpy(At(1, 0), Spot_(cars[0][0]), 12); At(1, 0)[0] -= 15; Go(4);
    Check("a restart moves it away on one PC: put back where the driver left it, once", Same(cars[0][0], k) && put[1] == 1 && Says(1, "is put where they left it"));
    Spot_(k)[0] += 30; memcpy(At(1, 0), Spot_(k), 12); At(1, 0)[2] += 3; Go(8);
    Check("you stand next to it: it does not vanish before your eyes", !Same(cars[0][0], k) && put[1] == 1);
    At(1, 0)[0] -= 12; Go(3);
    Check("you walk off: then it goes back", Same(cars[0][0], k) && put[1] == 2);
    D(D(k + 0x115C) + 8) = 0; Spot_(k)[0] += 500; DWORD other = k == cars[1][2] ? cars[1][4] : cars[1][2]; memcpy(Spot_(other), Spot_(cars[0][0]), 12); Spot_(other)[0] += 40; Go(4);
    bool soon = Same(cars[0][0], other); Go(6);
    Check("theirs is gone after a restart: another one of the same kind stands there", Same(cars[0][0], other) && !soon);
    int places_ = put[0]; Go(30);
    Check("half a minute later: nothing moves any more, and the driver's own car was never touched", put[1] == 3 && !places_ && !put[0]);

    Street(); GetIn(0, 0); Laps(0, 12); k = Theirs(1); GetOut(0); Go(4); put[0] = put[1] = 0;
    who = 1; DoSeat(P(1, 0), k, 0, 1, 0); Go(3);
    Check("you take the car your friend parked: they see you in that same car", Theirs(0) == cars[0][0] && Gap(0) < 0.6f && !put[0]);
    Laps(1, 12); GetOut(1); Go(15);
    Check("and park it: it stands there for both, no other car was moved", Same(cars[0][0], k) && !put[0] && !put[1] && !Theirs(0));
    GetIn(0, 0); Go(2); Laps(0, 12); GetOut(0); Go(15); memcpy(At(1, 0), Spot_(k), 12); At(1, 0)[2] += 20; Go(4);
    Check("the friend takes it back and parks far away, you come after them: the same place for both", Same(cars[0][0], k) && !put[0] && !put[1]);
    Street(); GetIn(0, 0); Laps(0, 6); GetOut(0); Go(4); D(street[0] + 0x210) = D(street[0] + 0x20C); Go(6); put[1] = 0; Spot_(ride[1].car)[0] += 40; Go(12);
    Check("the friend's own car is gone from their street: no more is said about it", !put[1] && !ride[0].mine);

    Street(); GetIn(0, 0); Go(3); stood[1] = 0; who = 0; k = Theirs(1); Set(0, 0, 0x1CE0, 2); exit_me[0] = 2.5f; Go(0.8f);
    bool started = CarIn(1, 1) && exits[1][1] > 10 && held[1] == P(1, 1); Go(3.5f);
    Check("the driver opens the door: the partner gets out by himself at the same time, and is held meanwhile", started && !stood[1] && k && Says(1, "gets out of the car by himself") && Says(1, "he is out after"));
    Check("and then walks after them", t[1].follow.partner == P(1, 1) && Off(1) < 3);
    Street(); no_exit = true; GetIn(0, 0); Go(3); stood[1] = 0; GetOut(0); Go(3); started = Theirs(1); Go(4);
    Check("he does not get out by himself: after 4 seconds he is put next to it as before", started && !Theirs(1) && stood[1] == 1 && Says(1, "did not get out by himself") && t[1].follow.partner == P(1, 1));
    Street(); GetIn(0, 0); Go(3); gas[0] = 15; Go(4); stood[1] = 0; who = 0; DoStand(P(0, 0)); Go(1);
    Check("thrown out at speed: put on foot at once, not slowly out of a driving car", stood[1] == 1 && !Theirs(1));
    Street(); GetIn(0, 0); Go(3); memcpy(At(1, 0), Spot_(Theirs(1)), 12); At(1, 0)[2] += 2.5f; One(1, KEY_CAR); Go(2); memcpy(at, Spot_(cars[0][0]), 12); stood[0] = 0; One(1, KEY_CAR); Go(0.7f); gas[0] = 9; Go(3);
    Check("your passenger gets out by himself, and your own car is not steered by it", !CarIn(0, 1) && !stood[0] && Flat(Spot_(cars[0][0]), at) > 8);
    gas[0] = 0; Go(3);

    auto Road = [&](int kind, float fast, DWORD driver = 0) {
        Street(); solid = true; for (DWORD c : cars[1]) *(BYTE*)(c + 0x10DC) = 1;
        if (kind == 3) *(BYTE*)(cars[1][0] + 0x10DC) = 2; else Spot_(cars[1][0])[0] -= 40;
        GetIn(0, 0); Go(3); if (kind == 3) return; Turn(cars[0][0], 0); Turn(Theirs(1), 0); Go(1);
        k = cars[1][1] == Theirs(1) ? cars[1][0] : cars[1][1]; memcpy(Spot_(k), Spot_(cars[0][0]), 12); Spot_(k)[2] += 14; *(BYTE*)(k + 0x10DC) = (BYTE)kind; if (driver) D(k + 0x1340) = driver, important = driver;
        At(1, 0)[0] -= 9; put[1] = 0; gas[0] = fast; Go(54 / fast); gas[0] = 0; Go(5);
        printf("     kind %d: %.1f m off, over 2 m for %lu frames, removed %d, put past it %d\n", kind, Gap(1), ride[1].wide, removed[1], put[1]);
    };
    Road(2, 9);
    Check("a street car stands in the way that the friend does not have: taken off the street, no jump", removed[1] == 1 && !put[1] && Theirs(1) && Gap(1) < 0.6f && Says(1, "stands in the way of your friend's car"));
    Road(2, 4, 77);
    Check("the game says the driver of that car is needed, so it is not taken away but passed", !removed[1] && put[1] == 1 && Gap(1) < 0.6f);
    Road(3, 9);
    Check("a street car stands right where the friend's car is: gone before the car is put there", removed[1] == 1 && Theirs(1) && Gap(1) < 0.6f);
    Road(1, 4);
    Check("a story car stands in the way: it stays, and the friend's car is put past it", !removed[1] && put[1] == 1 && Theirs(1) && Gap(1) < 0.6f && Says(1, "put past it"));
    Road(1, 12);
    Check("the same at 43 km/h", !removed[1] && put[1] >= 1 && put[1] <= 2 && Theirs(1) && Gap(1) < 0.6f);

    Street();
    Check("the partner cannot die, the player can, on both PCs", Safe(0, 1) == 1 && Safe(1, 1) == 1 && !Safe(0, 0) && !Safe(1, 0) && Says(0, "cannot die in your game"));
    Safe(1, 1) = 0; Go(0.1f);
    Check("the game takes the mark away: it is there again", Safe(1, 1) == 1);
    manager[1][5] = P(1, 2); Go(1);
    Check("another partner after a restart: that one has it, the old one not", Safe(1, 2) == 1 && !Safe(1, 1));
    One(1, KEY_HANDS); Go(0.5f); bool off_ = !Safe(1, 2); One(1, KEY_HANDS); Go(0.5f);
    Check("F9 takes it off, F9 again puts it on", off_ && Safe(1, 2) == 1);
    manager[1][5] = 0; Go(1); bool gone = !Safe(1, 2); manager[1][5] = P(1, 2); Go(1);
    Check("nobody there for a while: off, then on again", gone && Safe(1, 2) == 1);
    *(float*)(P(1, 2) + 0x9E0) = 0; Go(1); size_t f1 = lines[1].find("died in your game all the same"), f2 = lines[1].rfind("died in your game all the same");
    Check("they die all the same: said once", f1 != std::string::npos && f1 == f2);
    One(0, KEY_END); Go(2);
    Check("it ends on one PC: off on both", !Safe(0, 1) && !Safe(1, 2));
    Street(); One(1, KEY_END); Go(1); Safe(1, 1) = 1; Begin(1, GUEST); Go(6); One(1, KEY_END); Go(1);
    Check("a partner the story made unkillable stays that way", Safe(1, 1) == 1);

    Street(); D(street[1] + 0x20C) += 4 * 3; D(street[1] + 0x210) -= 4; k = cars[1][3]; memcpy(At(1, 0), Spot_(k), 12); At(1, 0)[2] += 3; Go(1); memcpy(at, Spot_(k), 12); GetIn(0, 0); Go(1.5f);
    Check("the only car stands next to you and is another kind: it does not vanish, the game is asked for one", Flat(Spot_(k), at) < 0.1f && asked[1] == 1 && Says(1, "1 yours or next to you"));
    Street(); GetIn(1, 3); Go(1); GetOut(1); k = cars[1][3]; D(street[1] + 0x20C) += 4 * 3; D(street[1] + 0x210) -= 4; memcpy(at, Spot_(k), 12); At(1, 0)[0] -= 40; Go(1); GetIn(0, 0); Go(1.5f);
    Check("your own parked car is not taken for them either", Flat(Spot_(k), at) < 0.1f && !Theirs(1) && asked[1] == 1);

    static Route road;
    static Alone alone;
    static DWORD alone_held;
    auto Begin_ = [&] {
        Street(); One(1, KEY_END); Go(2); t[1].ride = 0; lines[1].clear(); seats_given[1] = stood[1] = 0; alone_held = 0;
        road.Clear();
        float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 5, 0, 1}, a = 0, x = 30, z = 20;
        for (int i = 0; i < 500; i++) {
            float s = i * 0.05f, fast = s < 4 ? 3 * s : s > 21 ? 3 * (25 - s) : 12;
            a += 0.3f * 0.05f * (fast / 12); x += sinf(a) * fast * 0.05f; z += cosf(a) * fast * 0.05f;
            m[0] = m[10] = cosf(a); m[2] = -sinf(a); m[8] = sinf(a); m[12] = x; m[14] = z;
            road.Add(s, m);
        }
        who = 1; alone.Start(rg[1], game[1], road, "Nash_600");
    };
    static bool press, end_;
    step = [](int c, int keys) {
        t[c].Frame(Ticks(c), keys, front[c], away[c]);
        if (c == 1) { bool o = alone.Frame(P(1, 0), manager[1][5], press, end_); alone_held = o ? P(1, 1) : 0; press = false; }
    };
    Begin_(); Go(3);
    Check("alone: the partner sits in a car of that kind at the start of the drive", Theirs(1) && Flat(Spot_(Theirs(1)), road.s[0].m + 12) < 0.6f && alone_held == P(1, 1));
    memcpy(At(1, 0), Spot_(Theirs(1)), 12); At(1, 0)[2] += 2; press = true; Go(1);
    Check("alone: F6 and you sit beside them", CarIn(1, 0) == Theirs(1) && SeatIs(1, 0) == 1);
    Go(32);
    Check("alone: it drives the road with you, and stands at the end", CarIn(1, 0) && Flat(Spot_(Theirs(1)), road.s[road.n - 1].m + 12) < 0.6f && Says(1, "F6 gets you out"));
    press = true; Go(3);
    Show(1, "their car: average"); Show(1, "RESULT ALONE");
    Check("alone: you get out, the partner too, and it passes", !CarIn(1, 0) && !Theirs(1) && !alone.on && !alone_held && Says(1, "RESULT ALONE: PASS, the end of the road, you rode along"));
    Begin_(); Go(60);
    Check("alone: without you it drives after 20 seconds", !alone.on && Says(1, "RESULT ALONE: PASS, the end of the road, you did not ride along"));
    Begin_(); Go(3); memcpy(At(1, 0), Spot_(Theirs(1)), 12); At(1, 0)[2] += 2; press = true; Go(8); end_ = true; Go(0.1f); end_ = false; Go(1);
    Check("alone: F9 in the middle of it, everyone is out", !alone.on && !CarIn(1, 0) && !Theirs(1) && !alone_held && Says(1, "NOT PASSED, you ended it"));
    Begin_(); *(BYTE*)(case_car[1] + 0x190) = 1; D(street[1] + 0x20C) = D(street[1] + 0x210); Go(65);
    Check("alone: no car at all: it ends by itself", !alone.on && Says(1, "did not get a car within a minute"));
    Begin_(); Go(3); manager[1][5] = 0; Go(3); bool still = alone.on; manager[1][5] = P(1, 1); Go(60);
    Check("alone: the partner is gone for a while, as in a load: it goes on after it", still && !alone.on && Says(1, "RESULT ALONE"));
    step = Step;
    printf("%d failed\n", bad);
    Street(); locks[1] = unlocks[1] = 0; GetIn(0, 0); Go(4); { DWORD k = Theirs(1); bool locked = OnRails(k) && locks[1] == 1 && !unlocks[1]; Laps(0, 20); locked &= OnRails(k) && locks[1] == 1; GetOut(0); Go(8);
    Check("the friend's car only follows while they drive, and has normal physics again after", locked && !Theirs(1) && !OnRails(k) && D(D(k + 0x115C) + 0xD8) == 4 && unlocks[1] >= 1); }
    rails = false; Street(); GetIn(0, 0); Laps(0, 90);
    printf("     without that switch: %.2f m off, worst %.2f, put back %d times\n", Gap(1), ride[1].worst, ride[1].placed);
    Check("without that switch it goes on as before", ride[1].steered > 80 && !ride[1].placed && !ride[1].wide && Gap(1) < 0.6f);
    rails = true;
    return bad;
}
