#include "alone.h"
#include "support.h"
#include <string.h>

void Alone::Start(const RideGame& g, const Game& people, const Route& r, const char* t) {
    memset(this, 0, sizeof *this);
    ride.game = &g;
    ride.Start(people);
    road = &r;
    lstrcpynA(type, t, sizeof type);
    since = g.clock();
    on = true;
    Log("---- rehearsal alone: your own drive of %.0f seconds plays the friend. The partner takes a car at the start of it and waits 20 seconds for you", r.Length());
    Log("  F6 within 8 m of the car: ride along. F6 again when it stands: get out. F9 ends it");
}

void Alone::Send(const float* m, double at) {
    CarWord c = {++count, (DWORD)(unsigned long long)(at * 10), 0, {}, {}, {}, false, 0};
    memcpy(c.m, m, 64);
    memcpy(c.type, type, sizeof c.type);
    BYTE b[kCarSize];
    PackCar(c, b);
    if (!ride.Take(b, kCarSize) && count < 3) Log("  a spot of the drive does not look right");
}

void Alone::Finish(const char* why) {
    on = false;
    ride.Numbers();
    bool good = doing == OUT_ && ride.steered > road->Length() * 0.9 && !ride.placed && ride.wide < 30;
    Log("RESULT ALONE: %s, %s%s", good ? "PASS" : "NOT PASSED", why, rode_along ? ", you rode along" : ", you did not ride along");
}

bool Alone::Frame(DWORD player, DWORD partner, bool key, bool stop) {
    if (!on) return false;
    double now = ride.game->clock();
    if (stop) {
        ride.Drop(player, partner, "you ended it");
        Finish("you ended it");
        return false;
    }
    DWORD in = player ? CarOf(player) : 0;
    bool inside = in && in == ride.car && ride.who;
    rode_along |= inside;
    const float* foot = 0;
    if (doing == GO) {
        while (next < road->n && road->s[next].t * 1000 <= now - run) {
            Send(road->s[next].m, run + road->s[next].t * 1000);
            next++;
        }
        if (next == road->n) { doing = STAND; since = now; }
    } else if (doing != OUT_ && now - sent >= 50) {
        sent = now;
        Send(road->s[doing == WAIT ? 0 : road->n - 1].m, now);
    }
    if (doing == WAIT) {
        if (!ride.who) sat = now;
        else if (now - sat > (inside ? 3000 : 20000)) {
            doing = GO;
            run = now;
            Log("  now it drives%s", inside ? ", with you" : " without you");
        }
        if (!ride.who && now - since > 60000) {
            ride.Drop(player, partner, "no car");
            Finish("the partner did not get a car within a minute");
            return false;
        }
    }
    if (doing == STAND && now - since > 3000) {
        if (inside) {
            if (!told) Log("  the end of the road. F6 gets you out");
            told = true;
        } else {
            const float* m = road->s[road->n - 1].m;
            for (int i = 0; i < 3; i++) spot[i] = m[12 + i] + 2.2f * m[i];
            spot[1] = m[13] + 0.2f;
            doing = OUT_;
        }
    }
    if (doing == OUT_) foot = spot;
    bool ours = ride.Frame(player, partner, true, true, foot, key);
    if (doing == OUT_ && !ride.who) {
        ride.Drop(player, partner, "the end");
        Finish("the end of the road");
        return false;
    }
    return ours;
}
