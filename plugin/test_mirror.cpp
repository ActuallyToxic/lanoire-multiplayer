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
