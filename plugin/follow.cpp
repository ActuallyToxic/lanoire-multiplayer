#include "follow.h"
#include "hold.h"
#include "support.h"
#include <math.h>
#include <string.h>

// Play the path this late. The partner needs about a second to get going, so they have to see a run coming. It also means they are sent
// along ground the other player really walked on. With 200, before 2026-12-30, they were 5.7 m off on average after a run started.
static const DWORD kBehind = 600;
static const float kWalks = 300, kNoCar = 30;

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
    reach = 1e9f;
}
void Follow::Begin(DWORD p, DWORD now) {
    partner = p;
    begins++;
    t0 = said = tick = spoke = now;
    was = STAND;
    off_foot = 0;
    have = quiet = running = timing = climbing = waiting = crossing = roomy = distant = false;
    hops = mirror.hops;
    mirror.waiting = 0;
    no_way = 0;
    hop.Reset();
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
    if (starts.n) Log("  %d run starts: worst %.2f m off on average, %d up to speed within 3 s, after %.1f s on average", starts.n, starts.off / starts.n, starts.quick,
                      starts.quick ? starts.after / starts.quick : 0);
    if (mirror.hops || jumps || climbs) Log("  fences: the other player jumped %lu times, the partner %d times. The partner climbed %d times", mirror.hops, jumps, climbs);
    if (crossed || helped || turned) Log("  after them: %d times over alone, %d times put over, %d times they came back first", crossed, helped, turned);
    if (moved) Log("  far away: the partner was moved along %d times, up to %.0f m from you, without ground under them %d times", moved, gone_far, bare);
    if (sunk) Log("  the other player sank into the ground %d times, the partner stayed up", sunk);
    Log("  orders the game found no way for: %d, still working on at the next order: %d", failed, slow);
}
// Measures the first 3 seconds of every run, counted from the first order that sees it coming.
void Follow::RunStart(float fast, float going, float d, DWORD now) {
    if (!running && fast >= 4) { running = timing = true; run_at = now; run_quick = 0; run_off = 0; }
    if (running && fast < 2.5f) running = false;
    if (!timing) return;
    if (d > run_off) run_off = d;
    if (!run_quick && going >= 4.5f) run_quick = now - run_at + 1;   // not 0
    if (now - run_at < 3000) return;
    starts.n++;
    starts.off += run_off;
    if (run_quick) { starts.quick++; starts.after += run_quick / 1000.0; Log("  run start: up to speed after %.1f s, worst %.2f m off", run_quick / 1000.0, run_off); }
    else Log("  run start: not up to speed within 3 s, worst %.2f m off", run_off);
    timing = false;
}
// Is this spot on the far side of a jump?
static bool Over(const Mirror::Jump& j, const float* at) {
    if (fabsf(at[1] - j.to[1]) > 0.8f) return false;
    if (Flat(at, j.to) < 0.7f) return true;
    float x = j.to[0] - j.from[0], z = j.to[2] - j.from[2], len = sqrtf(x * x + z * z), dx = at[0] - j.from[0], dz = at[2] - j.from[2];
    return (dx * x + dz * z) / len > 0.75f * len && fabsf(dx * z - dz * x) / len < 3;
}
static bool CameBack(const Mirror::Jump& a, const Mirror::Jump& b) {
    float ax = a.to[0] - a.from[0], az = a.to[2] - a.from[2], bx = b.to[0] - b.from[0], bz = b.to[2] - b.from[2];
    return ax * bx + az * bz < -0.5f * sqrtf((ax * ax + az * az) * (bx * bx + bz * bz)) && Flat(a.to, b.from) < 8 && fabsf(a.from[1] - b.to[1]) < 1;
}
// The other player jumped a fence. In the third test the partner jumped only 3 of 29, with a new spot to go to 5 times a second: each new
// spot makes the game plan the way again. So: one order to the spot where they landed, and then leave him alone until he is there.
bool Follow::Cross(DWORD player, const float* at, float d, float fast, DWORD now) {
    while (mirror.waiting) {
        const Mirror::Jump& j = mirror.jumps[0];
        if (Over(j, at)) {
            crossed++;
            if (crossing) Log("  over it alone after %.1f s, %s", (now - cross_at) / 1000.0, jumps != cross_jumps ? "with a jump" : "without a jump");
            else Log("  the partner is on that side already");
            roomy = true;
            roomy_at = now;
            mirror.Made(1);
        } else if (mirror.waiting > 1 && CameBack(j, mirror.jumps[1])) {
            turned++;
            Log("  they jumped back, so the partner stays on this side");
            mirror.Made(2);
        } else if (d > 20) {
            mirror.waiting = 0;                       // too far behind, that is for the rule below
        } else break;
        crossing = false;
    }
    if (!mirror.waiting) return false;
    const float* to = mirror.jumps[0].to;
    if (!crossing) {
        float way = Flat(at, to);
        crossing = true;
        again = false;
        cross_at = now;
        cross_ms = 3000 + (DWORD)(way * 350);
        cross_jumps = jumps;
        was = way > 6 || fast > 3.3f ? RUN : JOG;
        running = timing = false;
        cure.stage = 0;
        cure.stuck.Reset(at, now);
        GoTo(legs, partner, to, was);
        memcpy(sent, to, 12);
        orders++;
        return true;
    }
    int path = PathState(partner);
    DWORD t = now - cross_at;
    if ((path < 0 && t >= 600) || t > cross_ms) {
        if (Flat(to, Pos(player)) < 0.8f && t < cross_ms + 2000) return true;   // you stand there, so give you a moment
        helped++;
        Log("  not over it after %.1f s (path %d, at %.2f %.2f %.2f), so putting them over", t / 1000.0, path, at[0], at[1], at[2]);
        PutOn(game, player, partner, to);
        StopWalk(legs, partner);
        hop.Reset();
        cure.stuck.Reset(to, now);
        memcpy(before, to, 12);
        was = STAND;
        crossing = false;
        roomy = true;
        roomy_at = now;
        mirror.Made(1);
        return true;
    }
    if (!again && cure.stuck.For(at, now) >= 1200) {
        again = true;
        Log("  the partner stands in front of it (path %d), asking once more", path);
        StopWalk(legs, partner);
        GoTo(legs, partner, to, was);
        orders++;
    }
    return true;
}
void Follow::Vanished(DWORD now) {
    if (!distant) return;
    Log("  the partner is gone from your game while your friend is far away");
    if (lost_at && now - lost_at < 60000 && gone_far > 100) {
        reach = gone_far * 0.8f;
        Log("  twice in a minute, so from now on they are only moved up to %.0f m away", reach);
    }
    lost_at = now | 1;
}
bool Follow::Far(DWORD player, const float* at, DWORD now) {
    bool foot = mirror.state == ON_FOOT, car = mirror.state == IN_CAR;
    bool old = !mirror.any || mirror.Quiet(now) > 1000 || (!foot && !car);
    if (old && (!distant || !moved_at)) return distant;
    const float* spot = old ? moved_to : mirror.last;
    float away = Flat(spot, Pos(player)), off = Flat(spot, at);
    bool now_far = old || away > (distant ? kWalks - 30 : kWalks) || (car && (distant || off > kNoCar));
    if (now_far != distant) {
        distant = now_far;
        Log(distant ? "  %s %.0f m away: the partner is moved along from here on" : "  %s %.0f m away: the partner walks again", who, away);
        if (distant && was != STAND) StopWalk(legs, partner);
        was = STAND;
        climbing = running = timing = crossing = waiting = false;
        no_way = off_foot = 0;
        mirror.waiting = 0;
        hop.Reset();
        cure.stage = 0;
        cure.stuck.Reset(at, now);
        moved_at = 0;
        if (!distant) return false;
    }
    if (!distant) return false;
    bool fell = moved_at && moved_to[1] - at[1] > 1.5f;
    if (now - moved_at < 1000 || (off < 3 && !fell && fabsf(spot[1] - at[1]) < 2.5f)) return true;
    if (fell && !bare++) Log("  there is no ground under the partner %.0f m from you, so they are put back up", away);
    if (away > gone_far) gone_far = away;
    moved++;
    moved_at = now | 1;
    memmove(moved_to, spot, 12);
    PutOn(game, player, partner, moved_to);
    memcpy(before, moved_to, 12);
    return true;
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
    if (Far(player, at, now)) return 0;
    DWORD st = Read(partner + 0x18C) - partner;
    if (st == 0x16D0 || st == 0x1950 || st == 0x1860) {   // climbing, on a ledge or falling: let the game finish it, an order would break it off
        if (!climbing) { climbing = true; climb_at = now; climb_from = at[1]; }
        cure.stuck.Reset(at, now);
        hop.Reset();
        running = timing = false;
        return now - climb_at > 60000 ? "the partner is climbing for over a minute" : 0;
    }
    if (st != 0x1A60) return ++off_foot > 25 ? "the partner is not on foot" : 0;
    off_foot = 0;
    if (climbing) {
        climbing = false;
        climbs++;
        Log("  the partner climbed %.1f m in %.1f s", at[1] - climb_from, (now - climb_at) / 1000.0);
    }
    if (hop.Step(at, now) && hop.up && hop.top - hop.base > 0.7f) {
        jumps++;
        Log("  the partner jumped: %.1f m up, %.1f s, now at %.2f %.2f %.2f", hop.top - hop.base, (now - hop.since) / 1000.0, at[0], at[1], at[2]);
    }
    if (hop.on) { cure.stuck.Reset(at, now); return 0; }   // on top of a fence they hardly move. That is not stuck, and stopping them there breaks the jump
    if (Following(partner)) return 0;                 // give the game a moment to end its own behaviour
    if (!mirror.any) return 0;
    bool lost = mirror.Quiet(now) > 1000, away = mirror.state != ON_FOOT;
    const float *v = look.v, *spot = look.want;
    if (lost || away) look.v[0] = look.v[1] = 0;
    else if (mirror.Look(mirror.Time(now, kBehind), &look)) have = true;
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
        running = timing = crossing = false;
        return 0;
    }
    float d = Flat(at, spot), fast = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (hops != mirror.hops) {
        hops = mirror.hops;
        if (mirror.waiting) {
            const Mirror::Jump& j = mirror.jumps[mirror.waiting - 1];
            Log("  the other player jumped: %.1f m up, from %.2f %.2f %.2f to %.2f %.2f %.2f, partner at %.2f %.2f %.2f", j.up, j.from[0], j.from[1], j.from[2],
                j.to[0], j.to[1], j.to[2], at[0], at[1], at[2]);
        }
    }
    if (Cross(player, at, d, fast, now)) return 0;
    if (now - roomy_at > 8000) roomy = false;
    if (mirror.hop.on) {                               // they are in the air, so where they land is not known yet
        cure.stuck.Reset(at, now);
        running = timing = false;
        if (was == STAND && Flat(at, look.known) > 1.5f) {
            was = JOG;
            GoTo(legs, partner, look.known, was);
            memcpy(sent, look.known, 12);
            orders++;
        }
        return 0;                                      // no stop and no new spot: he may be about to jump after them
    }
    // In the second test the other player sank through the ground, "on foot" all the time, and the partner was put down there after them.
    // So: lower, no way there and still going down means wait up here. Three seconds at one height, and it is a real place.
    bool lower = spot[1] < at[1] - 1.5f;
    if (!lower) no_way = 0;
    if (!lower || fabsf(spot[1] - low) > 0.3f) { low = spot[1]; low_at = now; }
    bool wait = lower && no_way >= 2 && now - low_at < 3000;
    if (wait != waiting) {
        waiting = wait;
        if (wait) sunk++;
        if (sunk <= 20) Log(wait ? "  %s %.1f m lower, going down, and there is no way: the partner waits up here" : "  no longer waiting, %s %.1f m lower", who, at[1] - spot[1]);
    }
    if (wait) {
        if (was != STAND) StopWalk(legs, partner);
        was = STAND;
        cure.stuck.Reset(at, now);
        running = timing = false;
        return 0;
    }
    if (d > (roomy ? 20 : 10)) {
        Log("  %.1f m off, so putting them on the path", d);
        PutOn(game, player, partner, spot);
        StopWalk(legs, partner);
        hop.Reset();
        far_++;
        was = STAND;
        cure.stuck.Reset(spot, now);
        memcpy(before, spot, 12);
        timing = false;
        return 0;
    }
    if (now - t0 > 5000) {                            // the first seconds are for getting there
        auto& o = off[fast < 0.4f ? 0 : fast < 3 ? 1 : 2];
        o.sum += d;
        o.n++;
        if (d > o.worst) o.worst = d;
    }
    if (now - t0 > 5000) RunStart(fast, going, d, now);
    Order o = Steer(at, look, was);
    bool level = fabsf(spot[1] - at[1]) < 1.5f;
    if (!level && o.speed == STAND) {                  // right above or below them: there is still a way to go
        o.speed = JOG;
        memcpy(o.to, look.known, 12);
    }
    int path = was == STAND ? NO_PATH : PathState(partner);
    if (path == 0) slow++;
    if (path < 0 && lower) no_way++;
    else if (path > 0 && path != NO_PATH) no_way = 0;
    if (path < 0) {                                    // the game's next step is to stop them, so send them to a spot that is surely fine
        if (failed++ < 20) Log("  no way to %.2f %.2f %.2f (%d), partner at %.2f %.2f %.2f", sent[0], sent[1], sent[2], path, at[0], at[1], at[2]);
        if (o.speed != STAND) memcpy(o.to, look.known, 12);
    }
    if (o.speed != STAND && level && fast < 0.4f && Flat(at, Pos(player)) < 1.2f && Flat(spot, Pos(player)) < 1.2f) o.speed = STAND;   // not into you
    if (o.speed == STAND || (d < 1.2f && level && !cure.stage)) cure.stuck.Reset(at, now);
    if (o.speed != STAND) {
        int put = cure.put;
        cure.Run(game, legs, player, partner, at, spot, now);
        if (cure.put != put) hop.Reset();
        GoTo(legs, partner, o.to, o.speed, true, o.ratio);
        memcpy(sent, o.to, 12);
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
