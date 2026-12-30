#include "mirror.h"
#include "walk.h"
#include <math.h>
#include <string.h>

void Mirror::Clear() { memset(this, 0, sizeof *this); }

bool Mirror::Take(const Body& b, DWORD now) {
    if (any && now - heard > 1000) {           // gone for a while: they may have started again, so start fresh
        DWORD g = got, l = lost, o = late;
        Clear();
        got = g; lost = l; late = o;
    }
    if (any && (int)(b.count - count) <= 0) { late++; return false; }
    if (any) lost += b.count - count - 1;
    DWORD d = now - b.clock;
    if (!any || (int)(d - shift) < 0) shift = d;
    else if (++creep >= 20) { creep = 0; shift++; }   // clocks drift: allow 1 ms a second
    if (n && (b.state != state || (int)(b.clock - s[Back(0)].t) <= 0)) n = 0;
    any = true;
    count = b.count;
    heard = now;
    state = b.state;
    memcpy(last, b.p, 12);
    got++;
    if (state != ON_FOOT) return true;         // the last spot on foot is kept by whoever steers
    s[next].t = b.clock;
    memcpy(s[next].p, b.p, 12);
    next = (next + 1) % kMax;
    if (n < kMax) n++;
    return true;
}
bool Mirror::At(DWORD t, float* out) const {
    if (!n) return false;
    int i = 0;
    while (i < n - 1 && (int)(t - s[Back(i)].t) < 0) i++;   // the newest one that is not after t
    const auto& a = s[Back(i)];
    memcpy(out, a.p, 12);
    if (!i || (int)(t - a.t) <= 0) return true;
    const auto& b = s[Back(i - 1)];
    float k = float(t - a.t) / float(b.t - a.t);
    for (int c = 0; c < 3; c++) out[c] += k * (b.p[c] - a.p[c]);
    return true;
}
void Mirror::Speed(float* v) const {
    v[0] = v[1] = 0;
    if (n < 2) return;
    const auto& b = s[Back(0)];
    int i = 1;
    while (i < n - 1 && b.t - s[Back(i)].t < 250) i++;
    const auto& a = s[Back(i)];
    DWORD d = b.t - a.t;
    if (d < 40 || d > 1000) return;
    float x = (b.p[0] - a.p[0]) * 1000 / d, z = (b.p[2] - a.p[2]) * 1000 / d;
    if (x * x + z * z > 144) return;           // over 12 m/s is a jump, not running
    v[0] = x;
    v[1] = z;
}

static float Clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

Order Steer(const float* at, const float* want, const float* v, int was) {
    // Seen in the run 6 log: about 1.7 walking, 2.8 jogging, 5.9 running. The game itself uses ratios from 0.5 to 1.2.
    static const float kPace[3] = {1.7f, 2.8f, 5.9f};
    Order o = {STAND, 1, {want[0], want[1], want[2]}};
    float dx = want[0] - at[0], dz = want[2] - at[2], off = sqrtf(dx * dx + dz * dz), fast = sqrtf(v[0] * v[0] + v[1] * v[1]), need;
    if (fast < 0.4f) {
        if (off < (was == STAND ? 0.8f : 0.5f)) return o;
        need = off < 1.2f ? 1.2f : off;
    } else {
        float behind = (dx * v[0] + dz * v[1]) / fast;     // along the way they go. Below 0: too far ahead
        if (off > 2 && behind < off / 2) behind = off / 2;
        need = fast + Clamp(behind, -2, 6) * 0.9f;
        o.to[0] += v[0];                                   // aim a second ahead, so they do not slow down for the spot
        o.to[2] += v[1];
        if (need < 0.6f) return o;
    }
    // Changing between walk, jog and run costs time, so near a border they keep what they have.
    float jog = was == STAND ? 2.1f : was == WALK ? 2.3f : 1.9f, run = was == RUN ? 3.3f : was == STAND ? 3.6f : 3.9f;
    o.speed = need < jog ? WALK : need < run ? JOG : RUN;
    o.ratio = Clamp(need / kPace[o.speed], 0.8f, 1.2f);
    return o;
}
