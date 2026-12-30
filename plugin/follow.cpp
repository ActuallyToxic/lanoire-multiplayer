#include "follow.h"
#include "hold.h"
#include "support.h"
#include <math.h>
#include <string.h>

static const DWORD kBehind = 200;   // play the path this late, so one lost message does not matter

// Two bits the partner behaviour sets when it starts and clears when it ends.
bool Following(DWORD partner) { return (Read(partner + 0x1004) >> 8 & 3) == 3; }

Body BodyOf(DWORD player, DWORD count, DWORD now) {
    const float *p = Pos(player), *m = p - 12;
    Body b = {count, now, {p[0], p[1], p[2]}, {m[8], m[10]}, ELSEWHERE};
    float f = sqrtf(b.face[0] * b.face[0] + b.face[1] * b.face[1]);
    if (f > 0.1f) { b.face[0] /= f; b.face[1] /= f; } else { b.face[0] = 0; b.face[1] = 1; }
    DWORD st = Read(player + 0x18C);
    b.state = st == player + 0x1A60 ? ON_FOOT : st == player + 0x1CC4 ? IN_CAR : ELSEWHERE;
    return b;
}
void PutOn(const Game& g, DWORD player, DWORD partner, const float* spot) {
    alignas(16) float to[16];
    Target(player, partner, 0, 0, to);
    memcpy(to + 12, spot, 12);
    Place(g, partner, to);
}
void Cure::Run(const Game& g, const Legs& l, DWORD player, DWORD partner, const float* at, const float* want, DWORD now) {
    DWORD still = stuck.For(at, now);
    char d[200];
    if (stage && Flat(at, from) > 1) {   // a real metre, not our own put-back
        Log("  walking on their own again after cure %d", stage);
        stage = 0;
    }
    if (still >= 600 && !stage) {
        stage = 1;
        memcpy(from, at, 12);
        Describe(partner, d);
        Log("  stuck at %.2f %.2f %.2f: %s", at[0], at[1], at[2], d);
        Log("  cure 1: stop, then a new order");
        StopWalk(l, partner);
    } else if (still >= 1200 && stage == 1) {
        stage = 2;
        Describe(partner, d);
        Log("  still stuck: %s", d);
        Log("  cure 2: end the idle behaviour, stop, then a new order");
        EndIdle(l, partner);
        StopWalk(l, partner);
    } else if (still >= 1800) {
        stage = 3;
        memcpy(from, want, 12);
        PutOn(g, player, partner, want);
        if (!put++) Log("  cure 3: still stuck, so putting them on the path");
        StopWalk(l, partner);
        stuck.Reset(want, now - 1300);   // again in half a second, unless they walk
    }
}

void Follow::Clear(const Game& g, const Legs& l, const char* w, DWORD s) {
    memset(this, 0, sizeof *this);
    game = g;
    legs = l;
    who = w;
    say = s;
}
void Follow::Begin(DWORD p, DWORD now) {
    partner = p;
    begins++;
    t0 = said = tick = spoke = now;
    was = STAND;
    off_foot = 0;
    have = quiet = false;
    memcpy(before, Pos(p), 12);
    cure.stage = 0;
    cure.stuck.Reset(Pos(p), now);
    if (!Held()) StopWalk(legs, p);
    Hold(p);
}
void Follow::End(bool touch) {
    if (touch && partner && Held() == partner && LegsOk(partner)) StopWalk(legs, partner);
    partner = 0;
    Hold(0);
}
void Follow::Numbers() {
    static const char* const kWhat[3] = {"standing", "walking", "running"};
    for (int i = 0; i < 3; i++)
        if (off[i].n) Log("  %s: average %.2f m off, worst %.2f m, for %.0f s", kWhat[i], off[i].sum / off[i].n, off[i].worst, off[i].n / 5.0);
    Log("  %lu messages used, %lu lost, %lu late, %d orders, stuck and put back %d times, too far and put back %lu times, partner's top speed %.1f",
        mirror.got, mirror.lost, mirror.late, orders, cure.put, far_, fastest);
}
const char* Follow::Step(DWORD player, DWORD now) {
    if (Held() != partner) return "the partner was let go";
    if (!LegsOk(partner)) return "the movement part does not look right";
    if (now - tick < 200) return 0;
    float dt = (now - tick) / 1000.0f;
    tick = now;
    const float* at = Pos(partner);
    float going = Flat(at, before) / dt;
    memcpy(before, at, 12);
    if (going > fastest && going < 12) fastest = going;
    if (Read(partner + 0x18C) != partner + 0x1A60) return ++off_foot > 25 ? "the partner is not on foot" : 0;
    off_foot = 0;
    if (Following(partner)) return 0;                 // give the game a moment to end its own behaviour
    if (!mirror.any) return 0;
    bool lost = mirror.Quiet(now) > 1000, away = mirror.state != ON_FOOT;
    float v[2] = {0, 0};
    if (!lost && !away && mirror.At(mirror.Time(now, kBehind), spot)) { have = true; mirror.Speed(v); }
    if ((lost || away) != quiet) {
        quiet = lost || away;
        if (!quiet) Log("  going on");
        else if (lost) Log("  no message for a second, the partner stands still");
        else Log("  %s not on foot, the partner stands still", who);
    }
    if (quiet || !have) {
        if (was != STAND) StopWalk(legs, partner);
        was = STAND;
        cure.stuck.Reset(at, now);
        return 0;
    }
    float d = Flat(at, spot), fast = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (d > 50) return "more than 50 metres apart";
    if (d > 10) {
        Log("  %.1f m off, so putting them on the path", d);
        PutOn(game, player, partner, spot);
        StopWalk(legs, partner);
        far_++;
        was = STAND;
        cure.stuck.Reset(spot, now);
        memcpy(before, spot, 12);
        return 0;
    }
    if (now - t0 > 5000) {                            // the first seconds are for getting there
        auto& o = off[fast < 0.4f ? 0 : fast < 3 ? 1 : 2];
        o.sum += d;
        o.n++;
        if (d > o.worst) o.worst = d;
    }
    Order o = Steer(at, spot, v, was);
    if (o.speed != STAND && fast < 0.4f && Flat(at, Pos(player)) < 1.2f && Flat(spot, Pos(player)) < 1.2f) o.speed = STAND;   // not into you
    if (o.speed == STAND || (d < 1.2f && !cure.stage)) cure.stuck.Reset(at, now);
    if (o.speed != STAND) {
        cure.Run(game, legs, player, partner, at, spot, now);
        GoTo(legs, partner, o.to, o.speed, true, o.ratio);
        orders++;
    } else if (was != STAND) {
        StopWalk(legs, partner);
    }
    was = o.speed;
    if (now - said >= say || (d > 3 && now - spoke >= 1000)) {
        said = spoke = now;
        Log("  %5.1f s: %.2f m off, their path's speed %.1f, partner's %.1f, order %d x %.2f, partner %.2f %.2f %.2f", (now - t0) / 1000.0, d, fast,
            going, o.speed, o.ratio, at[0], at[1], at[2]);
    }
    return 0;
}
