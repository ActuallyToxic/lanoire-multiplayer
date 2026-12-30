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
struct Result { float avg[3], worst[3]; };
// The partner reaches a new speed slowly (time constant lag) and slows down for the spot, like in the logs.
static Result Run(float lag, bool ratio_works, DWORD jitter, int drop) {
    static Mirror m;
    m.Clear();
    struct { DWORD at; BYTE b[kBodySize]; bool used; } wire[80];
    memset(wire, 0, sizeof wire);
    Result r = {};
    int n[3] = {}, was = STAND, w = 0;
    float at[3] = {2, 5, -1}, sp = 0, to[3] = {}, goal = 0;
    DWORD c = 0;
    srand(7);
    for (DWORD t = 0; t < 90000; t += 10) {
        DWORD now = 0xFFFFF000 + t;                             // our clock wraps to 0 on the way
        if (t % 50 == 0 && ++c % drop) {
            float p[3];
            Path(t / 1000.0f, p);
            Body b = Make(c, 500000 + t, p[0], p[2]);
            wire[w].at = now + 80 + (jitter ? rand() % jitter : 0); wire[w].used = true;
            Pack(b, wire[w].b);
            w = (w + 1) % 80;
        }
        for (auto& e : wire)
            if (e.used && (int)(now - e.at) >= 0) { Body b; e.used = false; if (Unpack(e.b, kBodySize, &b)) m.Take(b, now); }
        float want[3], v[2];
        if (t % 200 == 0 && m.At(m.Time(now, 200), want)) {
            m.Speed(v);
            float off = Flat(at, want), f = sqrtf(v[0] * v[0] + v[1] * v[1]);
            if (t > 5000) { int k = f < 0.4f ? 0 : f < 3 ? 1 : 2; r.avg[k] += off; n[k]++; if (off > r.worst[k]) r.worst[k] = off; }
            Order o = Steer(at, want, v, was);
            static const float pace[3] = {1.7f, 2.8f, 5.9f};
            goal = o.speed == STAND ? 0 : pace[o.speed] * (ratio_works ? o.ratio : 1);
            memcpy(to, o.to, 12);
            was = o.speed;
        }
        float d = Flat(at, to), g = d < 0.3f ? 0 : goal;
        sp += (g - sp) * 0.01f / lag;
        if (d > 0.01f) { at[0] += (to[0] - at[0]) / d * sp * 0.01f; at[2] += (to[2] - at[2]) / d * sp * 0.01f; }
    }
    for (int k = 0; k < 3; k++) if (n[k]) r.avg[k] /= n[k];
    return r;
}
static bool Show(const char* what, Result r) {
    printf("     %s: standing %.2f, walking %.2f (worst %.2f), running %.2f (worst %.2f)\n", what, r.avg[0], r.avg[1], r.worst[1], r.avg[2], r.worst[2]);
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

    float at[3] = {0, 5, 0}, still[2] = {0, 0}, run[2] = {0, 6.2f}, walk[2] = {0, 1.7f}, near_[3] = {0.3f, 5, 0}, far_[3] = {0, 5, 4}, back[3] = {0, 5, -1};
    Check("there and they stand: stand", Steer(at, near_, still, WALK).speed == STAND);
    Check("small shuffles do not start a walk", (near_[0] = 0.7f, Steer(at, near_, still, STAND).speed == STAND) && Steer(at, near_, still, WALK).speed == WALK);
    Order o = Steer(at, far_, run, RUN);
    Check("behind a runner: run faster, aim ahead", o.speed == RUN && o.ratio == 1.2f && fabsf(o.to[2] - 10.2f) < 1e-3f);
    o = Steer(at, back, walk, WALK);
    Check("too far ahead of a walker: walk slower", o.speed == WALK && o.ratio == 0.8f);
    all = true;
    for (int i = 0; i < 200000; i++) {
        float a[3], w2[3], q[2];
        for (float& f : a) f = rand() % 200 / 10.0f; for (float& f : w2) f = rand() % 200 / 10.0f; for (float& f : q) f = rand() % 160 / 10.0f - 8;
        o = Steer(a, w2, q, rand() % 4 == 3 ? STAND : rand() % 3);
        all &= (o.speed == STAND || (o.speed >= WALK && o.speed <= RUN)) && o.ratio >= 0.8f && o.ratio <= 1.2f && isfinite(o.to[0]) && isfinite(o.to[2]);
    }
    Check("every order stays inside the game's own range", all);

    Check("made-up walker, quick legs", Show("lag 0.3 s", Run(0.3f, true, 0, 50)));
    Check("made-up walker, slow legs", Show("lag 0.7 s", Run(0.7f, true, 0, 50)));
    Check("messages arrive unevenly, 1 in 10 lost", Show("uneven", Run(0.5f, true, 90, 10)));
    Show("(no mark) if the game ignores the ratio", Run(0.7f, false, 0, 50));
    printf("%d failed\n", bad);
    return bad;
}
