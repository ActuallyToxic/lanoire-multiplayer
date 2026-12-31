#include "together.h"
#include "events.h"
#include "hold.h"
#include "support.h"
#include <string.h>

bool Together::GotBody(void* me, const BYTE* data, int size, DWORD now) {
    Together& t = *(Together*)me;
    Body b;
    if (!Unpack(data, size, &b)) {
        int time = UnpackClock(data, size);
        if (time < 0) return t.follow.TakeTrick(data, size) || (t.ride && t.ride->game && t.ride->Take(data, size)) || (t.street && t.street->game && t.role == GUEST && t.street->Take(data, size));
        if (t.role == GUEST) t.their_time = time;
        return true;
    }
    t.bodies++;
    t.follow.mirror.Take(b, now);
    return true;
}
void Together::Start(Role r, const Link& l, const Game& g, const Legs& le, const Looks& lo, DWORD now) {
    const Clock* keep = clock;
    Ride* cars = ride;
    Street* town = street;
    memset(this, 0, sizeof *this);
    clock = keep;
    ride = cars;
    street = town;
    if (street) street->Start();
    if (ride) ride->Start(g);
    their_time = -1;
    awake = time_sent = now;
    role = r;
    game = g;
    legs = le;
    looks = lo;
    follow.Clear(g, le, "your friend is", 5000);
    Log(r == HOST ? "You are the host, the main officer" : "You are the guest, the partner. You will look like the partner once your friend is there");
    hello.Start(l, now, Log);
    hello.plain = true;
    hello.every = 1000;
    hello.role = r;
    hello.other = GotBody;
    hello.me = this;
    want_look = r == GUEST;
    was_front = true;
    frame = fine = ready = minute = near_said = start = now;
    tried = now - 5000;
    their_front = 1;
}

// Why the partner is not (or no longer) your friend. 0: go ahead.
const char* Together::NotWalking(const char* no, bool there, DWORD player, DWORD partner, DWORD now) {
    const Mirror& m = follow.mirror;
    if (!hello.heard) return "waiting for your friend";
    if (hello.their_front == 2) return "your friend ended it";
    if (hello.their_role == NOBODY) return "your friend has an older plugin. Both need the same one";
    if (hello.their_role == (DWORD)role) return role == HOST ? "you both pressed F3. One of you has to press F4" : "you both pressed F4. One of you has to press F3";
    if (hands_off) return "by F9";
    if (!m.any) return "your friend is not in the city yet";
    if (follow.partner) {
        if (!there || partner != follow.partner) return "the partner changed or is gone";
        if (m.Quiet(now) > 60000) return "nothing from your friend for a minute";
        return m.state != ELSEWHERE && Flat(m.last, Pos(player)) > follow.reach ? "your friend is too far away" : 0;
    }
    bool driving = there && Read(player + 0x18C) == player + 0x1CC4 && Read(partner + 0x18C) == partner + 0x1A60;
    if (no && !driving) return no;
    if (!LegsOk(partner)) return "the partner's movement part does not look right";
    if (m.Quiet(now) > 1000) return "nothing from your friend right now";
    if (m.state != ON_FOOT && m.state != IN_CAR) return "your friend is not on foot";
    return Flat(m.last, Pos(player)) > follow.reach ? "your friend is too far away" : 0;
}

void Together::Dress(const char* no, bool there, DWORD player, DWORD partner, DWORD now) {
    bool want = want_look && hello.heard && hello.their_front != 2 && hello.their_role && hello.their_role != (DWORD)role;
    if (disguise.On()) {
        if (!want) disguise.Off(looks, want_look ? "your friend ended it" : "by F5", there, player, partner);
        else disguise.Watch(looks, there, player, partner, now);
        return;
    }
    if (!want || no || now - ready < 3000 || now - tried < 5000 || tries >= 20) return;
    tried = now;
    tries++;
    const char* why = disguise.Put(looks, player, partner, now);
    if (why && why != look_told) Log("Looks not swapped, %s", why);
    look_told = why;
}

// The host says what time of day it is, the guest's game follows. Each keeps its own date.
void Together::Time(DWORD player, DWORD now) {
    DWORD st = player ? Read(player + 0x18C) : 0;
    if (!player || (st != player + 0x1A60 && st != player + 0x1CC4 && st != player + 0x16D0 && st != player + 0x1860)) awake = now;   // a load, a scene or a menu: leave the time alone
    int mine = clock && now - awake >= 3000 ? DaySecond(*clock) : -1;
    if (mine < 0 || !hello.heard || !hello.open || hello.their_front == 2) return;
    if (role == HOST) {
        if (now - time_sent < 2000) return;
        time_sent = now;
        BYTE b[kClockSize];
        PackClock(mine, b);
        Send(hello.link, b, kClockSize, false);
    } else if (their_time >= 0) {
        int want = their_time, off = ClockOff(mine, want);
        their_time = -1;
        if (off > -120 && off < 120) return;
        bool did = SetDaySecond(*clock, want);
        clocks++;
        if (off < -900 || off > 900 || !did) Log(did ? "Your friend's time of day: %02d:%02d, yours was %02d:%02d" : "The time of day could not be set to %02d:%02d, it is %02d:%02d",
                                                  want / 3600, want / 60 % 60, mine / 3600, mine / 60 % 60);
    }
}

void Together::Guard(DWORD partner) {
    const DWORD kUnkillable = 0x1D9, kHealth = 0x9E0;
    DWORD actor = partner ? Read(partner + 0xC8) : 0;
    if (guarded && guarded != actor) {
        if (Read(guarded) == guard_kind) *(BYTE*)(guarded + kUnkillable) = guard_was;
        guarded = 0;
    }
    if (!actor) return;
    if (!guarded) {
        char kind[60];
        ClassOf(actor, kind, sizeof kind);
        if (strcmp(kind, "Actor")) return;
        guarded = actor;
        guard_kind = Read(actor);
        guard_was = *(BYTE*)(actor + kUnkillable);
        fell = false;
        Log("The partner cannot die in your game now. Only your friend's own game decides that");
    }
    *(BYTE*)(actor + kUnkillable) = 1;
    bool dead = *(float*)(partner + kHealth) <= 0;
    if (dead && !fell) Log("The partner died in your game all the same");
    fell = dead;
}

bool Together::Cars(bool me, bool there, DWORD player, DWORD partner, bool key, DWORD now) {
    if (!ride || !ride->game) return false;
    bool on = hello.heard && hello.their_front != 2 && hello.their_role && hello.their_role != (DWORD)role && !hands_off;
    if (!on) {
        if (key) Log("F6: %s", hands_off ? "not while F9 has let go" : "your friend is not there");
        ride->Drop(me ? player : 0, there ? partner : 0, hands_off ? "by F9" : "your friend is gone");
        return false;
    }
    const Mirror& m = follow.mirror;
    const float* foot = m.any && (m.state == ON_FOOT || Lies(m.state)) && m.Quiet(now) < 1000 ? m.last : 0;
    if (me && hello.open) ride->Say(hello.link, player);
    if (!m.any || m.state != IN_CAR || ride->got) car_since = now;
    else if (now - car_since > 5000 && !told_cars) {
        told_cars = true;
        Log("Your friend is in a car, but nothing comes about it. Do both have the newest version?");
    }
    bool left = m.any && m.state == ELSEWHERE && m.Quiet(now) < 1000;
    return ride->Frame(me ? player : 0, there ? partner : 0, now - awake >= 3000, !follow.partner, foot, key, left);
}

void Together::Town(bool with, DWORD player, DWORD now) {
    if (!street || !street->game) return;
    const Mirror& m = follow.mirror;
    const float* them = m.any && m.Quiet(now) < 3000 ? m.last : 0;
    if (!with) { street->Drop(hands_off ? "by F9" : "your friend is gone"); return; }
    if (role == HOST) {
        if (player && hello.open && now - awake >= 1000) street->Say(hello.link, player, them, ride);
    } else {
        street->Show(player, them, ride, now - awake >= 3000);
    }
}

void Together::Numbers(DWORD now) {
    double all = (now - start) / 1000.0;
    Log("  %.0f s: friend silent for %.1f s in all, this game stood still %lu times, %.1f s in all, %.1f s of that out of its window", all, quiet_ms / 1000.0,
        stills, still_ms / 1000.0, away_ms / 1000.0);
    if (hello.trips) Log("  there and back: average %.0f ms, best %lu", hello.trip_sum / hello.trips, hello.best);
    if (hello.bad || hello.link.strangers) Log("  not understood %lu, from strangers %lu", hello.bad, hello.link.strangers);
    follow.Numbers();
    if (ride) ride->Numbers();
    if (street && street->game) street->Numbers();
}

void Together::Finish(DWORD now) {
    hello.Stop(now);
    const Mirror& m = follow.mirror;
    double lost = m.got ? 100.0 * m.lost / (m.got + m.lost) : 100, walked = follow.off[1].n / 5.0, with = (follow.off[0].n + follow.off[1].n + follow.off[2].n) / 5.0;
    DWORD all = now - start;
    Log("Ended");
    Numbers(now);
    Log("  your friend walked with you for %.0f s, begun %d times. Lost %.2f%%", with, follow.begins, lost);
    // The marks from the plan, test D. The distance only counts after a minute of walking. Running is only told, the user said it is good enough as it is.
    if (!m.got) Log("RESULT: NOT PASSED, your friend was never seen");
    else if (lost >= 2) Log("RESULT: NOT PASSED, %.2f%% lost, the mark is under 2%%", lost);
    else if (quiet_ms > 5000) Log("RESULT: NOT PASSED, your friend was silent for %.1f s, the mark is under 5", quiet_ms / 1000.0);
    else if (still_ms > 5000) Log("RESULT: NOT PASSED, this game stood still for %.1f s, the mark is under 5", still_ms / 1000.0);
    else if (walked >= 60 && follow.off[1].sum / follow.off[1].n >= 1.5) Log("RESULT: NOT PASSED, %.2f m off while walking, the mark is under 1.5", follow.off[1].sum / follow.off[1].n);
    else if (all < 595000 || with < 300 || walked < 60) Log("RESULT: NOT FINISHED, it needs 10 minutes, 5 of them together, 1 of them walking");
    else Log("RESULT: PASS on this PC. The other PC has its own log");
    if (ride) ride->Result();
    role = NOBODY;
}

void Together::Frame(DWORD now, int keys, bool front, DWORD away) {
    body = 0;
    if (!role) return;
    DWORD gap = now - frame, out = away - was_away;
    frame = now;
    was_away = away;
    if (gap > 1000) {
        awake = now;
        stills++;
        still_ms += gap;
        away_ms += out < gap ? out : gap;
        Log("This game stood still for %.1f s. %.1f s of that you were out of its window", gap / 1000.0, (out < gap ? out : gap) / 1000.0);
    } else if (hello.heard && hello.their_front != 2 && follow.mirror.any && follow.mirror.Quiet(now) > 1000) {
        quiet_ms += gap;
    }
    if (front != was_front) Log(front ? "You are back in the game" : "You left the game's window");
    was_front = front;

    if (leaving) {                                     // say goodbye a few times, then close
        hello.Frame(now);
        if (now - left_at >= 500) Finish(now);
        return;
    }
    DWORD player, partner;
    const char* no = WhyNot(game, &player, &partner, 1e9f);
    bool me = player && Read(player) == game.actor_vtable, there = me && partner && Read(partner) == game.actor_vtable;
    if (!there || no) ready = now;

    if (keys & KEY_END) {
        if (follow.partner) follow.End(there && partner == follow.partner);
        if (ride) ride->Drop(me ? player : 0, there ? partner : 0, "it ended");
        if (street && street->game) street->Drop("it ended");
        if (in_car) Hold(0);
        in_car = false;
        Guard(0);
        if (disguise.On()) disguise.Off(looks, "it ended", there, player, partner);
        leaving = true;
        left_at = now;
        hello.front = 2;
        hello.every = 100;
        MessageBeep(MB_ICONEXCLAMATION);
        return;
    }
    if (keys & KEY_LOOKS) { want_look = !want_look; tries = 0; tried = now - 5000; Log(want_look ? "F5: swap the looks" : "F5: own looks"); }
    if (keys & KEY_HANDS) { hands_off = !hands_off; Log(hands_off ? "F9: the partner is let go, F9 again goes on" : "F9: going on"); }

    hello.front = front;
    hello.Frame(now);
    if (hello.heard && hello.their_front != their_front) {
        their_front = hello.their_front;
        Log(their_front == 2 ? "Your friend ended it" : their_front ? "Your friend is back in the game" : "Your friend left the game's window");
    }
    bool move = me && telling.Look(player, now);       // every frame, so the start of a jump is not missed
    DWORD pushes = me ? Read(player + 0xB90) : 0;
    if (me && hello.open && hello.heard && (now - sent >= 50 || (pushes != pushed && now - sent >= 10))) {
        sent = now;
        pushed = pushes;
        BYTE b[kBodySize], a[kTrickSize];
        Pack(BodyOf(player, ++count, now), b);
        Send(hello.link, b, kBodySize, false);
        if (move) {
            telling.act.count = count;
            PackTrick(telling.act, a);
            Send(hello.link, a, kTrickSize, false);
        }
    }

    Time(me ? player : 0, now);
    bool with = hello.heard && hello.their_front != 2 && hello.their_role && hello.their_role != (DWORD)role && !hands_off;
    Guard(there && with ? partner : 0);

    bool cars = Cars(me, there, player, partner, keys & KEY_CAR, now);
    Town(with, me ? player : 0, now);
    if (cars) {
        if (follow.partner) follow.End(there && partner == follow.partner);
        Hold(partner);
        in_car = true;
        told = 0;
        fine = now - 3000;
        near_said = now;
    } else if (in_car) {
        in_car = false;
        car_end = now;
        Hold(0);
    }

    const char* why = cars ? 0 : NotWalking(no, there, player, partner, now);
    if (cars) {
    } else if (follow.partner) {
        bool same = there && partner == follow.partner;
        if (!why) why = follow.Step(player, now);
        if (why) {
            if (!same) follow.Vanished(now);
            follow.End(same && Read(partner + 0x18C) == partner + 0x1A60);
            Log("The partner is let go: %s", why);
            told = why;
            fine = now;
        }
    } else if (why && car_end && now - car_end < 500) {
    } else if (why) {
        fine = now;
        bool far_away = me && follow.mirror.any && Flat(follow.mirror.last, Pos(player)) > follow.reach;
        if (why != told && !(told && !strcmp(why, told))) { Log("Not walking together: %s", why); near_said = now - 10000; }
        told = why;
        if (far_away && hello.their_front != 2 && now - near_said >= 10000) {
            near_said = now;
            const float *a = Pos(player), *b = follow.mirror.last;
            Log("  %.0f m apart. You %.0f %.0f %.0f, your friend %.0f %.0f %.0f", Flat(a, b), a[0], a[1], a[2], b[0], b[1], b[2]);
        }
    } else if (now - fine >= 3000) {                   // all good for 3 seconds, so not in the middle of a load
        follow.Begin(partner, now);
        told = 0;
        Log("The partner is your friend now, %.0f m from you", Flat(follow.mirror.last, Pos(player)));
        MessageBeep(MB_OK);
    }
    body = cars ? partner : follow.partner;
    Dress(no, there, player, partner, now);
    if (now - minute >= 60000) { minute = now; Numbers(now); }
}
