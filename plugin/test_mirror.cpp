// Tests the message, the receiving side and the steering. The walkers here are made up: they only behave roughly like the game's.
#include "mirror.h"
#include "support.h"
#include "walk.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void Start() {}
static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }

static Body Make(DWORD c, DWORD t, float x, float z, BYTE st = ON_FOOT) { return {c, t, {x, 5, z}, {0, 1}, st}; }

// A path: stand 3, walk 20, run 15, stand 5, walk with turns 20, run with a corner 12, stand 5. Speeds from the game: 1.7 and 6.2.
static void Path(float t, float* p) {
    static float x[1000], z[1000];
    static bool made;
    if (!made) {
        float a = 0, X = 0, Z = 0, sp = 0;
        for (int i = 0; i < 1000; i++) {
            float s = i / 10.0f, to = s < 3 ? 0 : s < 23 ? 1.7f : s < 38 ? 6.2f : s < 43 ? 0 : s < 63 ? 1.7f : s < 75 ? 6.2f : 0;
            sp += fmaxf(-0.8f, fminf(0.8f, to - sp));          // about 8 m/s2
            if (s > 43 && s < 63) a = 1.2f * sinf((s - 43) * 0.6f);
            if (s > 68 && s < 69) a += 0.157f;                  // 90 degrees in a second
            X += sinf(a) * sp / 10; Z += cosf(a) * sp / 10;
            x[i] = X; z[i] = Z;
        }
        made = true;
    }
    int i = t < 0 ? 0 : t > 99.8f ? 998 : (int)(t * 10);
    float k = t < 0 ? 0 : t * 10 - i;
    if (k > 1) k = 1;
    p[0] = x[i] + k * (x[i + 1] - x[i]); p[1] = 5; p[2] = z[i] + k * (z[i + 1] - z[i]);
}
// A path like the F2 run of 2026-12-30: walk 5 s, run 5 s, ten times. Half of the runs have a corner.
static void Path2(float t, float* p) {
    static float x[1000], z[1000];
    static bool made;
    if (!made) {
        float a = 0, X = 0, Z = 0, sp = 0;
        for (int i = 0; i < 1000; i++) {
            float s = i / 10.0f, in = fmodf(s, 10);
            int k = (int)(s / 10);
            sp += fmaxf(-0.8f, fminf(0.8f, (in < 5 ? 1.7f : 6.2f) - sp));
            if (k % 2 && in >= 7 && in < 7.5f) a += k % 4 == 1 ? 0.314f : -0.314f;   // 90 degrees in half a second
            X += sinf(a) * sp / 10; Z += cosf(a) * sp / 10;
            x[i] = X; z[i] = Z;
        }
        made = true;
    }
    int i = t < 0 ? 0 : t > 99.8f ? 998 : (int)(t * 10);
    float k = t < 0 ? 0 : t * 10 - i;
    if (k > 1) k = 1;
    p[0] = x[i] + k * (x[i + 1] - x[i]); p[1] = 5; p[2] = z[i] + k * (z[i + 1] - z[i]);
}
// Two jumps over a fence as the game really did them (2026-12-30, read from the running game): ms, x, height, z.
static const float kJump1[][4] = {
    {24, -.76, -.01, 1.35}, {126, -.45, -.01, .81}, {227, -.12, -.01, .28}, {329, .21, -.01, -.24}, {430, .55, 0, -.76}, {532, .2, 0, -.27}, {600, 0, 0, 0},
    {668, .26, .58, -.36}, {702, .39, .87, -.53}, {769, .65, 1.46, -.89}, {803, .78, 1.75, -1.07}, {905, .78, 1.75, -1.07}, {1007, .78, 1.75, -1.07},
    {1110, .78, 1.75, -1.07}, {1211, .78, 1.75, -1.07}, {1313, .94, 1.75, -1.29}, {1415, 1.13, 1.75, -1.55}, {1482, 1.26, 1.62, -1.73}, {1550, 1.38, 1.12, -1.9},
    {1618, 1.51, .62, -2.07}, {1652, 1.57, .36, -2.15}, {1720, 1.69, -.01, -2.32}, {1821, 1.86, -.01, -2.55}, {1923, 2.04, -.01, -2.8}, {2025, 2.25, -.01, -3.08},
    {2126, 2.51, -.01, -3.48}, {2229, 2.76, -.01, -3.89}, {2330, 3.0, -.01, -4.3}, {2432, 3.25, -.01, -4.7}, {2534, 3.5, -.01, -5.1}};
static const float kJump2[][4] = {
    {24, 2.21, .01, -1.14}, {126, 1.65, .01, -.69}, {227, 1.11, 0, -.37}, {329, .52, 0, -.15}, {430, -.1, 0, -.05}, {532, -.04, 0, -.02}, {600, 0, 0, 0},
    {668, -.16, .39, -.09}, {769, -.49, 1.17, -.27}, {871, -.82, 1.95, -.45}, {905, -.88, 2.08, -.49}, {1006, -.88, 2.08, -.49}, {1109, -.88, 2.08, -.49},
    {1210, -.88, 2.08, -.49}, {1312, -.88, 2.08, -.49}, {1414, -.88, 2.08, -.49}, {1516, -.88, 2.08, -.49}, {1618, -1.11, 2.08, -.61}, {1720, -1.33, 2.08, -.74},
    {1822, -1.56, 2.08, -.86}, {1924, -1.75, 1.36, -.97}, {2027, -1.91, .74, -1.06}, {2128, -2.08, .12, -1.14}, {2230, -2.21, -.19, -1.22}, {2332, -2.39, -.21, -1.32},
    {2433, -2.64, -.23, -1.46}, {2501, -2.83, -.19, -1.56}, {2602, -2.83, -.2, -1.55}, {2704, -2.83, -.2, -1.55}, {2806, -2.83, -.2, -1.55}};
// Feeds one of them in after 1 s of standing. What the steering sees must stay on the ground the whole time and end on the other side.
static bool Jumped(const float (*j)[4], int n, DWORD phase) {
    static Mirror m;
    m.Clear();
    DWORD c = 0, t0 = 5000 + phase;
    bool ok = true;
    Ahead a;
    for (int i = -20; i < n; i++) {
        const float* s = j[i < 0 ? 0 : i];
        DWORD t = i < 0 ? t0 + i * 50 : t0 + (DWORD)s[0];
        Body b = {++c, t, {100 + s[1], 50 + s[2], 200 + s[3]}, {0, 1}, ON_FOOT};
        ok &= m.Take(b, t + 25);
        if (!m.Look(m.Time(t + 25, 600), &a)) return false;
        // half a metre: up to 0.2 s of the way up is seen before it counts as a jump, then it is taken out again
        if (m.hop.on) ok &= fabsf(a.known[1] - 50) < 0.5f && fabsf(a.aim[1] - 50) < 0.5f && fabsf(a.want[1] - 50) < 0.5f;
    }
    float dx = a.known[0] - 100 - j[n - 1][1], dz = a.known[2] - 200 - j[n - 1][3];
    return ok && m.hops == 1 && !m.hop.on && sqrtf(dx * dx + dz * dz) < 0.1f && isfinite(a.v[0]) && isfinite(a.v[1]);
}
struct Result { float avg[3], worst[3], start; int starts, failed; };
struct Way {
    float lag;                        // the partner reaches a new speed slowly
    bool ratio_works;
    DWORD jitter;
    int drop;                         // one message in this many is lost
    bool like_game;                   // almost stops for hold s when told to run, and stops when sent somewhere off the path, like in the F2 log
    bool old;                         // the steering before 2026-12-30: 0.2 s late, aimed a second straight ahead
    float hold;
};
static Result Run(const Way& y) {
    static Mirror m;
    m.Clear();
    struct { DWORD at; BYTE b[kBodySize]; bool used; } wire[80];
    memset(wire, 0, sizeof wire);
    auto Where = y.like_game ? Path2 : Path;
    Result r = {};
    int n[3] = {}, was = STAND, w = 0;
    float at[3] = {2, 5, -1}, sp = 0, to[3] = {}, goal = 0, held = 0, peak = 0;
    bool fail = false, running = false;
    DWORD c = 0, begun = 0;
    srand(7);
    for (DWORD t = 0; t < 90000; t += 10) {
        DWORD now = 0xFFFFF000 + t;                             // our clock wraps to 0 on the way
        if (t % 50 == 0 && ++c % y.drop) {
            float p[3];
            Where(t / 1000.0f, p);
            Body b = Make(c, 500000 + t, p[0], p[2]);
            wire[w].at = now + 80 + (y.jitter ? rand() % y.jitter : 0); wire[w].used = true;
            Pack(b, wire[w].b);
            w = (w + 1) % 80;
        }
        for (auto& e : wire)
            if (e.used && (int)(now - e.at) >= 0) { Body b; e.used = false; if (Unpack(e.b, kBodySize, &b)) m.Take(b, now); }
        Ahead a;
        if (t % 200 == 0 && m.Look(m.Time(now, y.old ? 200 : 600), &a)) {
            float v[2];
            m.Speed(v);
            if (y.old) { memcpy(a.v, v, 8); memcpy(a.aim, a.want, 12); a.aim[0] += v[0]; a.aim[2] += v[1]; }
            float off = Flat(at, a.want), f = sqrtf(a.v[0] * a.v[0] + a.v[1] * a.v[1]);
            if (t > 5000) { int k = f < 0.4f ? 0 : f < 3 ? 1 : 2; r.avg[k] += off; n[k]++; if (off > r.worst[k]) r.worst[k] = off; }
            if (!running && f >= 4 && t > 5000) { running = true; begun = t; peak = 0; }
            if (f < 2.5f) running = false;
            if (begun) { if (off > peak) peak = off; if (t - begun >= 3000) { r.start += peak; r.starts++; begun = 0; } }
            Order o = Steer(at, a, was);
            if (fail) { sp = 0; held = y.hold; if (!y.old) memcpy(o.to, a.known, 12); fail = false; }   // the game stops them first
            if (y.like_game && o.speed == RUN && was != RUN) held = y.hold;
            static const float pace[3] = {1.7f, 2.8f, 5.9f};
            goal = o.speed == STAND ? 0 : pace[o.speed] * (y.ratio_works ? o.ratio : 1);
            memcpy(to, o.to, 12);
            was = o.speed;
            if (y.like_game && was != STAND) {                  // is there ground the player walked on, near the spot?
                float best = 1e9f, q[3];
                for (int i = -20; i <= 40; i++) { Where(t / 1000.0f + i / 10.0f, q); best = fminf(best, Flat(q, to)); }
                if (best > 2) { fail = true; r.failed++; }
            }
        }
        float d = Flat(at, to), g = d < 0.3f || fail ? 0 : goal;
        if (held > 0) { held -= 0.01f; g = fminf(g, 0.8f); }
        sp += (g - sp) * 0.01f / y.lag;
        if (d > 0.01f) { at[0] += (to[0] - at[0]) / d * sp * 0.01f; at[2] += (to[2] - at[2]) / d * sp * 0.01f; }
    }
    for (int k = 0; k < 3; k++) if (n[k]) r.avg[k] /= n[k];
    if (r.starts) r.start /= r.starts;
    return r;
}
static bool Show(const char* what, Result r) {
    printf("     %s: standing %.2f, walking %.2f (worst %.2f), running %.2f (worst %.2f)\n", what, r.avg[0], r.avg[1], r.worst[1], r.avg[2], r.worst[2]);
    if (r.starts) printf("       %d run starts, worst %.2f m off on average, %d orders with no way there\n", r.starts, r.start, r.failed);
    return r.avg[1] < 1.5f && r.avg[2] < 3;
}

int main() {
    BYTE b[kBodySize];
    Body in = Make(7, 1234567, -1795.75f, 3322.47f, IN_CAR), out = {};
    Pack(in, b);
    Check("a message comes out as it went in", Unpack(b, kBodySize, &out) && out.count == 7 && out.clock == 1234567 && !memcmp(out.p, in.p, 12) &&
          !memcmp(out.face, in.face, 8) && out.state == IN_CAR);
    bool all = true;
    for (int i = 0; i < 100; i++) if (i != kBodySize) { BYTE big[100] = {}; memcpy(big, b, kBodySize); all &= !Unpack(big, i, &out); }
    Check("any other size is refused", all);
    all = true;
    for (int i = 0; i < 8; i++) { BYTE x[kBodySize]; memcpy(x, b, sizeof x); x[i] ^= 0x40; all &= !Unpack(x, kBodySize, &out); }
    Check("wrong mark, version, kind or state is refused", all);
    Body w = in; w.p[1] = NAN; Pack(w, b); all = !Unpack(b, kBodySize, &out);
    w = in; w.p[0] = INFINITY; Pack(w, b); all &= !Unpack(b, kBodySize, &out);
    w = in; w.p[2] = 30000; Pack(w, b); all &= !Unpack(b, kBodySize, &out);
    w = in; w.face[1] = 9; Pack(w, b); all &= !Unpack(b, kBodySize, &out);
    w = in; w.face[0] = NAN; Pack(w, b); all &= !Unpack(b, kBodySize, &out);
    Check("numbers that are not sane are refused", all);
    srand(1);
    all = true;
    for (int i = 0; i < 1000000; i++) {
        Pack(in, b);
        for (int k = 6; k < kBodySize; k++) b[k] = (BYTE)rand();
        if (Unpack(b, kBodySize, &out)) for (float v : out.p) all &= fabsf(v) < 20000;
    }
    Check("a million random messages: nothing bad gets through", all);

    BYTE c[kTrickSize];
    Trick j = {JUMP, 200, 1, 9, 77, {1, 2, 3}, {1, 2, 6}, {0, 1}, 0, 0xABCD}, l = {CLIMB, 7, UP, 9, 77, {1, 2, 3}, {}, {}, 4.5f, 0}, g = {};
    PackTrick(j, c); all = UnpackTrick(c, kTrickSize, &g) && !memcmp(&g, &j, sizeof g);
    PackTrick(l, c); all &= UnpackTrick(c, kTrickSize, &g) && !memcmp(&g, &l, sizeof g);
    Check("a jump and a climb come out as they went in", all);
    all = true;
    for (int i = 0; i < 6; i++) { BYTE x[kTrickSize]; memcpy(x, c, sizeof x); x[i] ^= 0x40; all &= !UnpackTrick(x, kTrickSize, &g); }
    for (int i = 0; i < 100; i++) if (i != kTrickSize) { BYTE big[100] = {}; memcpy(big, c, kTrickSize); all &= !UnpackTrick(big, i, &g); }
    Trick q = j; q.to[1] = NAN; PackTrick(q, c); all &= !UnpackTrick(c, kTrickSize, &g);
    q = j; q.way[0] = 1; PackTrick(q, c); all &= !UnpackTrick(c, kTrickSize, &g);
    q = j; q.to[0] = 60; PackTrick(q, c); all &= !UnpackTrick(c, kTrickSize, &g);
    q = l; q.up = INFINITY; PackTrick(q, c); all &= !UnpackTrick(c, kTrickSize, &g);
    q = l; q.kind = 3; PackTrick(q, c); all &= !UnpackTrick(c, kTrickSize, &g);
    q = l; q.what = 60; PackTrick(q, c); all &= !UnpackTrick(c, kTrickSize, &g);
    Check("wrong marks, sizes and numbers in it are refused", all);
    for (int i = 0; i < 1000000; i++) {
        PackTrick(i & 1 ? j : l, c);
        for (int k = 6; k < kTrickSize; k++) if (k < 9 || k > 11) c[k] = (BYTE)rand();
        if (UnpackTrick(c, kTrickSize, &g)) { for (float f : g.spot) all &= fabsf(f) < 20000; for (float f : g.to) all &= fabsf(f) < 20000; all &= g.up < 200 && g.what <= 0x14; }
    }
    Check("a million random ones: nothing bad gets through", all);
    static Doing d;
    Doing::Step st;
    d.Clear();
    for (DWORD i = 0; i < 100; i++) { l.clock = 5000 + i * 60; l.up = i * 0.07f; d.Take(l); }
    Check("a climb is blended, and over a quarter second after the last word", d.Climbing(5000 + 90 * 60 + 30, &st) && fabsf(st.up - 6.335f) < 1e-3f && !d.Climbing(5000 + 99 * 60 + 251, &st) && !d.Climbing(100, &st));
    d.Take(j); d.done = true; d.Take(j);
    Check("the same jump told twice is one jump", d.done && d.any);
    j.n++; j.clock += 900; d.Take(j);
    Check("the next one is a new one", !d.done);

    static Mirror m;
    float p[3], v[2];
    m.Clear();
    Check("nothing heard yet is safe", !m.At(0, p) && m.Quiet(5) == 0xFFFFFFFF && (m.Speed(v), v[0] == 0));
    for (DWORD i = 0; i < 40; i++) m.Take(Make(i + 1, 1000 + i * 50, i * 0.1f, 0), 9000 + i * 50);
    m.Speed(v);
    Check("path blends, and the speed is right", m.At(1000 + 1025, p) && fabsf(p[0] - 2.05f) < 1e-3f && fabsf(v[0] - 2) < 1e-2f && fabsf(v[1]) < 1e-4f);
    Check("after the newest spot it stays there", m.At(99999, p) && fabsf(p[0] - 3.9f) < 1e-4f);
    Check("clock difference is found", m.Time(9000 + 39 * 50, 200) >= 1000 + 39 * 50 - 202 && m.Time(9000 + 39 * 50, 200) <= 1000 + 39 * 50 - 200);
    Check("double and old messages are dropped", !m.Take(Make(40, 2950, 9, 9), 10960) && !m.Take(Make(3, 2950, 9, 9), 10960) && m.late == 2);
    m.Take(Make(45, 3200, 4, 0), 11210);
    Check("lost ones are counted", m.lost == 4);
    m.Take(Make(46, 3250, 4, 0, IN_CAR), 11260);
    Check("in a car: known, and no path", m.state == IN_CAR && !m.At(3250, p));
    m.Take(Make(47, 3300, 80, 0), 11310); m.Speed(v);
    Check("out of the car: a fresh path", m.state == ON_FOOT && m.At(3300, p) && p[0] == 80 && v[0] == 0);
    Check("a restart on the other side is accepted after a second", m.Take(Make(1, 5, 1, 1), 12400) && m.At(5, p) && p[0] == 1);
    m.Take(Make(2, 55, 40, 1), 12450); m.Speed(v);
    Check("a jump is not taken for running", v[0] == 0);
    for (DWORD i = 0; i < 100000; i++) m.Take(Make(i + 3, 105 + i * 50, 1, 1), 12500 + i * 50);
    Check("a long run stays in its space", m.n == Mirror::kMax);

    m.Clear();
    for (DWORD i = 0; i < 40; i++) m.Take(Make(i + 1, 1000 + i * 50, i < 30 ? i * 0.1f : 3 + (i - 30) * 0.3f, 0), 9000 + i * 50);   // 2 m/s, then 6
    Ahead a;
    bool got = m.Look(1000 + 39 * 50 - 600, &a);
    Check("0.6 s late: a run that is coming is seen before it is there", got && fabsf(a.want[0] - 2.7f) < 0.01f && fabsf(a.v[0] - 6) < 0.01f);
    Check("they are sent along the real path, only the last 0.4 s is a guess", fabsf(a.known[0] - 5.7f) < 0.01f && fabsf(a.aim[0] - 8.1f) < 0.01f);
    for (DWORD i = 40; i < 46; i++) m.Take(Make(i + 1, 1000 + i * 50, 5.7f, 0), 9000 + i * 50);
    got = m.Look(1000 + 45 * 50 - 600, &a);
    Check("the other one stops: they go on to the last spot, not past it", got && fabsf(a.v[0] - 3) < 0.02f && fabsf(a.aim[0] - 5.7f) < 0.01f);
    m.Clear();
    Check("nothing heard: nothing to look at", !m.Look(5, &a));

    float at[3] = {0, 5, 0};
    auto Plan = [](float x, float z, float vx, float vz) { Ahead h = {{x, 5, z}, {x, 5, z}, {x + vx, 5, z + vz}, {vx, vz}}; return h; };
    Check("there and they stand: stand", Steer(at, Plan(0.3f, 0, 0, 0), WALK).speed == STAND);
    Check("small shuffles do not start a walk", Steer(at, Plan(0.7f, 0, 0, 0), STAND).speed == STAND && Steer(at, Plan(0.7f, 0, 0, 0), WALK).speed == WALK);
    Order o = Steer(at, Plan(0, 4, 0, 6.2f), RUN);
    Check("behind a runner: run faster, aim ahead", o.speed == RUN && o.ratio == 1.2f && fabsf(o.to[2] - 10.2f) < 1e-3f);
    o = Steer(at, Plan(0, -1, 0, 1.7f), WALK);
    Check("too far ahead of a walker: walk slower", o.speed == WALK && o.ratio == 0.8f);
    all = true;
    for (int i = 0; i < 200000; i++) {
        float p1[3], q[4];
        for (float& f : p1) f = rand() % 200 / 10.0f;
        for (float& f : q) f = rand() % 160 / 10.0f - 8;
        o = Steer(p1, Plan(q[0] + 10, q[1] + 10, q[2], q[3]), rand() % 4 == 3 ? STAND : rand() % 3);
        all &= (o.speed == STAND || (o.speed >= WALK && o.speed <= RUN)) && o.ratio >= 0.8f && o.ratio <= 1.2f && isfinite(o.to[0]) && isfinite(o.to[2]);
    }
    Check("every order stays inside the game's own range", all);

    bool j1 = true, j2 = true;
    for (DWORD ph = 0; ph < 200; ph += 10) { j1 &= Jumped(kJump1, 30, ph); j2 &= Jumped(kJump2, 30, ph); }
    Check("a real jump over a 1.75 m fence: the path stays on the ground, take-off to landing", j1);
    Check("a real jump over a 2.08 m fence: the same", j2);
    Hop h;
    h.Reset();
    int over = 0, began = 0;
    for (int i = 0; i < 600; i++) {                            // 30 s up a stair at 6 m/s, 35 degrees, then along
        float s = i * 0.05f * 5, y = s < 60 ? s * 0.7f : 42, q[3] = {s, y, 0};
        over += h.Step(q, 1000 + i * 50);
        began += h.on;
    }
    Check("running up stairs is not a jump", !over && !began);
    Check("made-up walker, quick legs", Show("lag 0.3 s", Run({0.3f, true, 0, 50, false, false, 0})));
    Check("made-up walker, slow legs", Show("lag 0.7 s", Run({0.7f, true, 0, 50, false, false, 0})));
    Check("messages arrive unevenly, 1 in 10 lost", Show("uneven", Run({0.5f, true, 90, 10, false, false, 0})));
    Show("(no mark) if the game ignores the ratio", Run({0.7f, false, 0, 50, false, false, 0}));
    printf("     The F2 log of 2026-12-30 had: walking 1.25, running 3.53, 5.7 m off on average after a run start\n");
    static const float kHolds[3] = {0.3f, 0.6f, 0.9f};
    for (float hold : kHolds) {
        Way y = {0.4f, true, 0, 50, true, true, hold};
        Result before = Run(y);
        y.old = false;
        Result after = Run(y);
        printf("     like the game, stops for %.1f s when a run starts:\n", hold);
        Show("  old steering", before);
        Show("  new steering", after);
        Check("  the new steering is closer while running, after a start, and not worse walking", after.avg[2] < before.avg[2] && after.start < before.start && after.avg[1] < before.avg[1] + 0.2f);
    }
    printf("%d failed\n", bad);
    return bad;
}
