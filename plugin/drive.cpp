#include "drive.h"
#include "events.h"
#include "place.h"
#include "support.h"
#include <math.h>
#include <string.h>

static const DWORD kMatrix = 0xFE0, kBody = 0x115C, kPhysics = 0x134C;
static const DWORD kMotion = 0xD0, kKind = 0xD8, kWorld = 8, kSpeed = 0x1A0, kSpin = 0x1B0;
static const float kPi = 3.14159265f;

bool FindDrive(DWORD slide, DriveGame* g) {
    static const BYTE kPlace[11] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x4C, 0x0F, 0x28};
    static const BYTE kSet[12] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x1C, 0xF3, 0x0F, 0x10};
    static const BYTE kTell[13] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x83, 0xEC, 0x34, 0x53, 0x8B, 0x5D, 0x08};
    static const BYTE kLock[16] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x51, 0x56, 0x8B, 0xF0, 0x8A, 0x86, 0x5B, 0x13, 0x00, 0x00};
    static const BYTE kWake[16] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x80, 0xA6, 0x58, 0x11, 0x00, 0x00, 0xFB, 0x83, 0xEC, 0x1C};
    *g = {0xB44470 + slide, 0xE25930 + slide, 0xE5FAE0 + slide, 0x1526530 + slide, 0xB470F0 + slide, 0xB46560 + slide};
    if (memcmp((void*)g->lock, kLock, sizeof kLock) || memcmp((void*)g->wake, kWake, sizeof kWake)) return false;
    return !memcmp((void*)g->place, kPlace, sizeof kPlace) && !memcmp((void*)g->speed, kSet, sizeof kSet) && !memcmp((void*)g->tell, kTell, sizeof kTell);
}

float Turned(float a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}
float Heading(const float* m) { return atan2f(m[8], m[10]); }

bool Route::Add(float t, const float* matrix) {
    if (n >= kMost || (n && t <= s[n - 1].t)) return false;
    s[n].t = t;
    memcpy(s[n++].m, matrix, 64);
    return true;
}
Want Route::At(float t) const {
    Want w = {};
    if (!n) return w;
    int i = 0;
    while (i < n - 2 && s[i + 1].t <= t) i++;
    int j = n > 1 ? i + 1 : i;
    float d = s[j].t - s[i].t, u = d > 0 ? (t - s[i].t) / d : 0;
    bool past = u > 1 || n < 2;
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    auto Rate = [&](int k, int c) {
        int a = k > 0 ? k - 1 : k, b = k < n - 1 ? k + 1 : k;
        float dt = s[b].t - s[a].t, by = c < 3 ? s[b].m[12 + c] - s[a].m[12 + c] : Turned(Heading(s[b].m) - Heading(s[a].m));
        return dt > 0 ? by / dt : 0;
    };
    float u2 = u * u, u3 = u2 * u;
    for (int c = 0; c < 3; c++) {
        float a = s[i].m[12 + c], b = s[j].m[12 + c], ra = Rate(i, c), rb = Rate(j, c);
        w.at[c] = (2 * u3 - 3 * u2 + 1) * a + (u3 - 2 * u2 + u) * d * ra + (3 * u2 - 2 * u3) * b + (u3 - u2) * d * rb;
        w.speed[c] = past ? 0 : ra + (rb - ra) * u;
    }
    for (int c = 0; c < 3; c++) w.up[c] = s[i].m[4 + c] + u * (s[j].m[4 + c] - s[i].m[4 + c]);
    float a = Heading(s[i].m), ra = Rate(i, 3), rb = Rate(j, 3);
    w.heading = Turned(a + u * Turned(Heading(s[j].m) - a));
    w.turn = past ? 0 : ra + (rb - ra) * u;
    return w;
}

Push Toward(const Want& w, const float* m, const float* speed, const float* spin, float sign) {
    Push p;
    float d[3] = {w.at[0] - m[12], w.at[1] - m[13], w.at[2] - m[14]}, turn = Turned(w.heading - Heading(m));
    p.off = sqrtf(d[0] * d[0] + d[2] * d[2]);
    p.side = fabsf(d[0] * cosf(w.heading) - d[2] * sinf(w.heading));
    p.turn_off = fabsf(turn);
    p.speed[0] = w.speed[0] + 4 * d[0];
    p.speed[2] = w.speed[2] + 4 * d[2];
    p.speed[1] = fabsf(d[1]) > 0.4f ? w.speed[1] + 3 * (d[1] > 0 ? d[1] - 0.4f : d[1] + 0.4f) : speed[1];
    float fast = sqrtf(p.speed[0] * p.speed[0] + p.speed[2] * p.speed[2]);
    if (fast > 60) { p.speed[0] *= 60 / fast; p.speed[2] *= 60 / fast; }
    float turn_speed = w.turn + 5 * turn;
    turn_speed = turn_speed > 4 ? 4 : turn_speed < -4 ? -4 : turn_speed;
    p.spin[0] = spin[0];
    p.spin[1] = sign * turn_speed;
    p.spin[2] = spin[2];
    return p;
}

const float* CarMatrix(DWORD car) { return (const float*)(car + kMatrix); }
const float* CarSpeed(DWORD body) { return (const float*)(body + kSpeed); }

static __attribute__((noinline)) void CallPlace(DWORD fn, DWORD car, const float* where) {
    __asm__ volatile("call *%%edx" : "+a"(where), "+c"(car), "+d"(fn) : : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
void PlaceCar(const DriveGame& g, DWORD car, const float* where) {
    alignas(16) float to[16];
    memcpy(to, where, 64);
    CallPlace(g.place, car, to);
}
static __attribute__((noinline)) void SetSpeed(DWORD fn, DWORD body_at, const float* v) {
    __asm__ volatile("pushl %%ecx\n call *%%edx" : "+a"(v), "+c"(body_at), "+d"(fn) : : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
static void SetSpin(DWORD body, const float* v) {
    DWORD fn = Read(Read(body + kMotion) + 0x44);
    if (fn) ((void(__attribute__((thiscall))*)(DWORD, const float*))fn)(body + kMotion, v);
}
static bool Is(DWORD object, const char* kind) {
    char t[60];
    ClassOf(object, t, sizeof t);
    return !strcmp(t, kind);
}
bool IsCar(DWORD object) { return Is(object, "VehicleInstance"); }
bool InWorld(const DriveGame& g, DWORD car) {
    DWORD m = Read(g.cars_ptr), a = m ? Read(m + 0x20C) : 0, end = m ? Read(m + 0x210) : 0;
    for (; a && a < end; a += 4)
        if (Read(a) == car) return IsCar(car);
    return false;
}
DWORD BodyOfCar(DWORD car) {
    DWORD body = Read(car + kBody), physics = Read(car + kPhysics);
    return body && physics && Read(body + kWorld) && Is(body, "hkpRigidBody") && Is(physics, "CarDynamicsInstance") ? body : 0;
}
DWORD CarOf(DWORD person) {
    if (!person || !Is(Read(person + 0x18C), "Actor_Vehicle")) return 0;
    DWORD car = EventLinked(Read(person + 0x1CD4));
    return car && Is(car, "VehicleInstance") ? car : 0;
}

bool Floats(DWORD body) { return (Read(body + kKind) & 0xFF) == 6; }
static __attribute__((noinline)) void CallLock(DWORD fn, DWORD car, DWORD on) {
    __asm__ volatile("call *%%edx" : "+a"(car), "+c"(on), "+d"(fn) : : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
static __attribute__((noinline)) void CallWake(DWORD fn, DWORD car, const BYTE* how) {
    __asm__ volatile("call *%%edx" : "+a"(how), "+d"(fn) : "S"(car) : "ecx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
}
bool OnRails(DWORD car) { return Read(car + 0x135B) & 1; }
void Rails(const DriveGame& g, DWORD car, bool on) {
    if (!g.lock || OnRails(car) == on || !BodyOfCar(car)) return;
    alignas(4) const BYTE full[4] = {};
    CallLock(g.lock, car, on);
    if (!on) CallWake(g.wake, car, full);
}
Want Stay(const float* m) {
    Want w = {{m[12], m[13], m[14]}, {}, Heading(m), 0, {m[4], m[5], m[6]}};
    return w;
}
static float Most(float x, float most) { return x > most ? most : x < -most ? -most : x; }
Push Steer(const DriveGame& g, DWORD car, DWORD body, const Want& want, float sign, bool* moved) {
    const float *m = CarMatrix(car), *up = want.up;
    Push p = Toward(want, m, CarSpeed(body), (const float*)(body + kSpin), sign);
    *moved = p.off <= 8;
    if (!*moved) return p;
    if (Floats(body)) {
        p.speed[1] = want.speed[1] + Most(6 * (want.at[1] - m[13]), 15);
        p.spin[0] = p.spin[2] = 0;
        if (up[0] * up[0] + up[1] * up[1] + up[2] * up[2] > 0.5f) {
            p.spin[0] = sign * Most(8 * (m[5] * up[2] - m[6] * up[1]), 4);
            p.spin[2] = sign * Most(8 * (m[4] * up[1] - m[5] * up[0]), 4);
        }
    }
    alignas(16) float v[4] = {p.speed[0], p.speed[1], p.speed[2]}, w[4] = {p.spin[0], p.spin[1], p.spin[2]};
    SetSpeed(g.speed, car + kBody, v);
    SetSpin(body, w);
    ((void(__stdcall*)(DWORD))g.tell)(Read(car + kPhysics));
    return p;
}

void Halt(const DriveGame& g, DWORD car) {
    DWORD body = BodyOfCar(car);
    if (!body) return;
    alignas(16) float v[4] = {0, Floats(body) ? 0 : CarSpeed(body)[1], 0}, w[4] = {};
    SetSpeed(g.speed, car + kBody, v);
    SetSpin(body, w);
    ((void(__stdcall*)(DWORD))g.tell)(Read(car + kPhysics));
}

void Fit::Step(const float* m, DWORD body, float dt) {
    float h = Heading(m);
    if (!body || dt > 0.2f) since = 0;
    if (since > 0) {
        const float *v = CarSpeed(body), *w = (const float*)(body + kSpin);
        for (int i = 0; i < 3; i++) gone[i] += v[i] * dt;
        turned += w[1] * dt;
        since += dt;
    }
    if (since > 0 && since <= 0.33f) return;
    if (since > 0) {
        float x = m[12] - before[0], z = m[14] - before[2], turn = Turned(h - heading), fast = sqrtf(x * x + z * z) / since;
        if (fast < 70) {
            top += gone[0] * x + gone[2] * z;
            low += x * x + z * z;
            turn_top += turned * turn;
            turn_low += turn * turn;
            if (fast > fastest) fastest = fast;
        }
    }
    memcpy(before, m + 12, 12);
    memset(gone, 0, sizeof gone);
    turned = 0;
    since = body ? 0.0001f : 0;
    heading = h;
}

void Drive::Begin(DWORD c) {
    car = c;
    route.Clear();
    doing = RECORD;
    fit = {};
    asleep = 0;
    good = false;
    char name[60];
    What(car, name, sizeof name);
    memset(type, 0, sizeof type);
    for (int i = 0; i < 23 && name[i]; i++) type[i] = name[i] == '%' ? '_' : name[i];
    DWORD body = BodyOfCar(car);
    Log("---- car replay: writing down how you drive the %s. Get out when you are done, or press F6", name);
    Log("  its body: %s, kind of motion %lu", body ? "found" : "NOT FOUND", body ? Read(body + kKind) & 0xFF : 0);
}
void Drive::Finish(const char* why) {
    doing = NOTHING;
    last_car = car;
    double speed = fit.Speed(), turn = fit.Turn();
    const Spot &a = route.s[0], &b = route.s[route.n ? route.n - 1 : 0];
    float dx = b.m[12] - a.m[12], dz = b.m[14] - a.m[14];
    Log("  written down: %.1f seconds, %d spots, top speed %.0f km/h, the end is %.0f m from the start (%s)", route.Length(), route.n, fit.fastest * 3.6f, sqrtf(dx * dx + dz * dz), why);
    Log("  the body's speed against the real one: %.3f, its spin against the real turn: %.3f (both should be 1). No body for %d frames", speed, turn, asleep);
    sign = turn < 0 ? -1.0f : 1.0f;
    good = route.Length() > 2 && speed > 0.8 && speed < 1.2 && (!turn || (fabs(turn) > 0.7 && fabs(turn) < 1.3));
    if (good) Log("  Now step aside and press F6 on foot: the road is driven again");
    else if (route.Length() <= 2) Log("  Too short. Get in and press F6 again");
    else Log("RESULT: STOPPED. The numbers in the car's body are not what was expected, so nothing is moved");
}
void Drive::End(const char* why) {
    doing = NOTHING;
    int n = frames ? frames : 1;
    bool pass = !strcmp(why, "the end of the road") && worst <= 1 && !placed;
    Log("  average %.2f m off, worst %.2f. Sideways %.2f, worst %.2f. Turned %.1f degrees off, worst %.1f", sum / n, worst, sum_side / n, worst_side, sum_turn / n * 180 / kPi, worst_turn * 180 / kPi);
    Log("  %d frames, over 1 m off in %d of them, put back on the road %d times, no body for %d", frames, late, placed, asleep);
    Log("RESULT: %s, %s. F6 on foot drives it again", pass ? "PASS" : "NOT PASSED", why);
}

void Drive::Play(const DriveGame& g, double ms) {
    float t = (float)((ms - start) / 1000);
    DWORD body = BodyOfCar(car);
    if (!body) {
        if (++asleep > 180) End("the car lost its body, too far away?");
        return;
    }
    if (t > route.Length() + 1) { End("the end of the road"); return; }
    bool moved;
    Want want = route.At(t);
    Push p = Steer(g, car, body, want, sign, &moved);
    if (!moved) {
        if (++placed > 10) { End("it could not stay on the road"); return; }
        int i = 0;
        while (i < route.n - 1 && route.s[i + 1].t <= t) i++;
        Log("  %.1f s: %.1f m off, so putting it on the road", t, p.off);
        PlaceCar(g, car, route.s[i].m);
        return;
    }
    if (t > 1 && t < route.Length()) {
        frames++;
        sum += p.off;
        sum_side += p.side;
        sum_turn += p.turn_off;
        late += p.off > 1;
        if (p.off > worst) worst = p.off;
        if (p.side > worst_side) worst_side = p.side;
        if (p.turn_off > worst_turn) worst_turn = p.turn_off;
    }
    if (ms - settle >= 2000) {
        settle = ms;
        Log("  %5.1f s: %.2f m off, %.2f sideways, %.0f degrees, wanted speed %.0f km/h", t, p.off, p.side, p.turn_off * 180 / kPi,
            3.6f * sqrtf(want.speed[0] * want.speed[0] + want.speed[2] * want.speed[2]));
    }
}

void Drive::Frame(const DriveGame& g, DWORD player, bool key, double ms) {
    if (doing == NOTHING && !key) return;
    DWORD in = CarOf(player);
    double dt = (ms - last) / 1000;
    last = ms;
    if (doing == NOTHING) {
        if (in) { Begin(in); start = ms; }
        else if (!route.n || !last_car) Log("F6: get in a car first, then press it");
        else if (!good) Log("F6: there is no good drive to repeat. Get in a car and press it again");
        else if (!player || !InWorld(g, last_car)) Log("F6: the car is gone. Get in another one and press it again");
        else {
            car = last_car;
            doing = SETTLE;
            settle = ms;
            frames = late = placed = asleep = 0;
            sum = sum_side = sum_turn = 0;
            worst = worst_side = worst_turn = 0;
            Log("---- car replay: %.1f seconds, by itself", route.Length());
            PlaceCar(g, car, route.s[0].m);
        }
        return;
    }
    if (!InWorld(g, car)) {
        if (doing == RECORD) Finish("the car is gone");
        else End("the car is gone");
        last_car = 0;
        return;
    }
    if (doing == RECORD) {
        const float* m = CarMatrix(car);
        float t = (float)((ms - start) / 1000);
        DWORD body = BodyOfCar(car);
        if (!body) asleep++;
        fit.Step(m, body, (float)dt);
        bool full = false;
        if (!route.n || t - route.s[route.n - 1].t >= 0.05f) full = !route.Add(route.n ? t : 0, m) || t >= 60;
        if (key || in != car || full) Finish(key ? "you pressed F6" : full ? "a minute is the most" : "you got out");
        return;
    }
    if (key) { End("you pressed F6"); return; }
    if (in == car) { End("you got in"); return; }
    if (doing == SETTLE) {
        if (ms - settle < 1500) return;
        doing = PLAY;
        start = settle = ms;
    }
    Play(g, ms);
}
