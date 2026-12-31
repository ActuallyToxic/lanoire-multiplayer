#include "mirror.h"
#include "walk.h"
#include <math.h>
#include <string.h>

void Mirror::Clear() { memset(this, 0, sizeof *this); }

bool Mirror::Take(const Body& b, DWORD now) {
    if (any && now - heard > 1000) {           // gone for a while: they may have started again, so start fresh
        DWORD g = got, l = lost, o = late, h = hops;
        Clear();
        got = g; lost = l; late = o; hops = h;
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
    if (state == IN_CAR) raws = 0;
    else if (!raws || (int)(b.clock - raw[(raw_next + kMax - 1) % kMax].t) > 0) {
        raw[raw_next].t = b.clock;
        raw[raw_next].state = state;
        memcpy(raw[raw_next].p, b.p, 12);
        memcpy(raw[raw_next].face, b.face, 8);
        memcpy(raw[raw_next].way, b.way, 8);
        raw[raw_next].gait = b.gait;
        raw_next = (raw_next + 1) % kMax;
        if (raws < kMax) raws++;
    }
    if (state != ON_FOOT) { hop.Reset(); return true; }   // the last spot on foot is kept by whoever steers
    bool air = hop.on;
    bool over = hop.Step(b.p, b.clock);
    if (hop.on) {
        if (!air) {
            while (n && (int)(s[Back(0)].t - hop.since) > 0) { next = Back(0); n--; }
        }
        return true;
    }
    if (over && hop.landed && n) {
        const float* from = s[Back(0)].p;
        float way = Flat(from, b.p);
        if ((hop.top - hop.base > 0.7f || fabsf(b.p[1] - hop.base) > 0.7f) && way > 0.8f && way < 12) hops++;
    }
    s[next].t = b.clock;
    memcpy(s[next].p, b.p, 12);
    next = (next + 1) % kMax;
    if (n < kMax) n++;
    return true;
}
bool Mirror::Raw(DWORD t, float* out, BYTE* st, float* face) const {
    if (!raws) return false;
    int i = 0;
    while (i < raws - 1 && (int)(t - raw[(raw_next + kMax - 1 - i) % kMax].t) < 0) i++;
    const auto& a = raw[(raw_next + kMax - 1 - i) % kMax];
    memcpy(out, a.p, 12);
    *st = a.state;
    if (face) memcpy(face, a.face, 8);
    if (!i || (int)(t - a.t) <= 0) return true;
    const auto& b = raw[(raw_next + kMax - i) % kMax];
    if (Flat(a.p, b.p) > 5) return true;               // they were put somewhere else: no spots in between
    float k = float(t - a.t) / float(b.t - a.t);
    for (int c = 0; c < 3; c++) out[c] += k * (b.p[c] - a.p[c]);
    if (face) {
        float x = a.face[0] + k * (b.face[0] - a.face[0]), z = a.face[1] + k * (b.face[1] - a.face[1]), n = sqrtf(x * x + z * z);
        if (n > 0.1f) { face[0] = x / n; face[1] = z / n; }
    }
    return true;
}
bool Mirror::Pace(DWORD t, float* v) const {
    float a[3], b[3];
    BYTE st;
    v[0] = v[1] = 0;
    if (!Raw(t - 100, a, &st) || !Raw(t + 100, b, &st)) return false;
    float x = (b[0] - a[0]) * 5, z = (b[2] - a[2]) * 5;
    if (x * x + z * z > 144) return false;
    v[0] = x;
    v[1] = z;
    return true;
}
bool Mirror::Stick(DWORD t, int* gait, float* way) const {
    int i = 0;
    while (i < raws - 1 && (int)(t - raw[(raw_next + kMax - 1 - i) % kMax].t) < 0) i++;
    const auto& a = raw[(raw_next + kMax - 1 - i) % kMax];
    if (!raws || !a.gait) return false;
    *gait = a.gait - 3;
    memcpy(way, a.way, 8);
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
bool Mirror::Look(DWORD t, Ahead* a) const {
    if (!At(t, a->want)) return false;
    const auto& b = s[Back(0)];
    float lead = (int)(b.t - t) / 1000.0f, v[2];
    memcpy(a->known, b.p, 12);
    memcpy(a->aim, b.p, 12);
    Speed(v);
    memcpy(a->v, v, 8);
    float more = lead < 0 ? 1 : lead < 1 ? 1 - lead : 0;
    a->aim[0] += v[0] * more;                  // only the part of the second that is not known yet is a guess
    a->aim[2] += v[1] * more;
    if (lead < 0.1f) return true;
    float x = (b.p[0] - a->want[0]) / lead, z = (b.p[2] - a->want[2]) / lead, f = x * x + z * z;
    if (f > v[0] * v[0] + v[1] * v[1] && f <= 144) { a->v[0] = x; a->v[1] = z; }   // they stopped or slowed down, but the partner is not there yet
    return true;
}

static float Clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }

Order Steer(const float* at, const Ahead& a, int was) {
    // Seen in the run 6 log: about 1.7 walking, 2.8 jogging, 5.9 running. The game itself uses ratios from 0.5 to 1.2.
    static const float kPace[3] = {1.7f, 2.8f, 5.9f};
    const float *want = a.want, *v = a.v;
    Order o = {STAND, 1, {want[0], want[1], want[2]}};
    float dx = want[0] - at[0], dz = want[2] - at[2], off = sqrtf(dx * dx + dz * dz), fast = sqrtf(v[0] * v[0] + v[1] * v[1]), need;
    if (fast < 0.4f) {
        if (off < (was == STAND ? 0.8f : 0.5f)) return o;
        need = off < 1.2f ? 1.2f : off;
    } else {
        float behind = (dx * v[0] + dz * v[1]) / fast;     // along the way they go. Below 0: too far ahead
        if (off > 2 && behind < off / 2) behind = off / 2;
        need = fast + Clamp(behind, -2, 6) * 0.9f;
        memcpy(o.to, a.aim, 12);                           // ahead, so they do not slow down for the spot
        if (need < 0.6f) return o;
    }
    // Changing between walk, jog and run costs time, so near a border they keep what they have.
    float jog = was == STAND ? 2.1f : was == WALK ? 2.3f : 1.9f, run = was == RUN ? 3.3f : was == STAND ? 3.6f : 3.9f;
    o.speed = need < jog ? WALK : need < run ? JOG : RUN;
    o.ratio = Clamp(need / kPace[o.speed], 0.8f, 1.2f);
    return o;
}
