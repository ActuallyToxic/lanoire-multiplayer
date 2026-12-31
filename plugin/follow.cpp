#include "follow.h"
#include "hold.h"
#include "support.h"
#include <math.h>
#include <string.h>

// Play what they did this late. Messages come about every 60 ms, not evenly, and now and then one is lost.
static const DWORD kBehind = 300;
static const float kWalks = 300, kNoCar = 30, kPi = 3.14159265f;          // further away he is moved along, and also when they drive a car you cannot see and are this far from him
static const float kPush = 11;                         // metres a second, the most he is moved. A runner does 6
static const DWORD kAhead = 30;
static const float kSnap = 6, kRoom = 0.6f;   // further off than the first: put there in one go. Never closer to you than the second

// Two bits the partner behaviour sets when it starts and clears when it ends.
bool Following(DWORD partner) { return (Read(partner + 0x1004) >> 8 & 3) == 3; }

bool GettingOut(DWORD person) { return Read(person + 0x18C) == person + 0x1CC4 && Read(person + 0x1CE0) == 2; }

Body BodyOf(DWORD player, DWORD count, DWORD now) {
    const float *p = Pos(player), *m = p - 12;
    Body b = {count, now, {p[0], p[1], p[2]}, {m[8], m[10]}, ELSEWHERE};
    float f = sqrtf(b.face[0] * b.face[0] + b.face[1] * b.face[1]);
    if (f > 0.1f) { b.face[0] /= f; b.face[1] /= f; } else { b.face[0] = 0; b.face[1] = 1; }
    DWORD st = Read(player + 0x18C);
    b.state = st == player + 0x1A60 ? ON_FOOT : st == player + 0x1CC4 && !GettingOut(player) ? IN_CAR : ELSEWHERE;
    if (st == player + 0x1830 || (b.state != IN_CAR && *(float*)(player + 0x9DC) > 0 && *(float*)(player + 0x9E0) <= 0)) b.state = DEAD;
    else if (st == player + 0x1860) b.state = FALLEN;
    int gait = (int)Read(player + 0xB90);
    const float* way = (const float*)(player + 0xBB0);
    f = sqrtf(way[0] * way[0] + way[2] * way[2]);
    if (gait >= STAND && gait <= SPRINT && f > 0.5f && f < 2) {
        b.gait = (BYTE)(gait + 3);
        b.way[0] = way[0] / f;
        b.way[1] = way[2] / f;
    }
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
    trim[0] = trim[1] = trim[2] = 1;
}
void Follow::Begin(DWORD p, DWORD now) {
    partner = p;
    begins++;
    tries = 0;
    t0 = said = tick = frame = now;
    was = STAND;
    off_foot = 0;
    fell = 0;
    distant = jumping = endless = quiet = on_ladder = behind = have_last = with = limp = dead = have_spot = getting = hold = false;
    pace = going[0] = going[1] = 0;
    gait = STAND;
    gait_at = drift_at = aside_at = path_at = now;
    drifts = strays = false;
    lately = {};
    by_stick = led = false;
    glide_at = sent.at = asked_at = off_since = now - 5000;
    knock_at = now - 5000;
    doing.done = true;                                 // a jump from before is over
    if (!Held()) StopWalk(legs, p);
    Hold(p);
}
void Follow::End(bool touch) {
    if (partner && on_ladder && LegsOk(partner) && Read(partner + 0x18C) == partner + 0x16D0) ClimbFree(partner);
    if (partner && limp && Held() == partner && LegsOk(partner)) GetUp(legs.moves, partner);
    limp = with = false;
    if (touch && partner && Held() == partner && LegsOk(partner)) { Unhook(partner); StopWalk(legs, partner); }
    Unlead(partner);
    on_ladder = false;
    partner = 0;
    Hold(0);
}
bool Follow::TakeTrick(const BYTE* data, int size) {
    Trick a;
    if (!UnpackTrick(data, size, &a)) return false;
    doing.Take(a);
    return true;
}
void Follow::Numbers() {
    static const char* const kWhat[3] = {"standing", "walking", "running"};
    for (int i = 0; i < 3; i++)
        if (off[i].n) Log("  %s: average %.2f m off, worst %.2f m, for %.0f s", kWhat[i], off[i].sum / off[i].n, off[i].worst, off[i].n / 5.0);
    Log("  %lu messages used, %lu lost, %lu late, %d orders, no way for %d. He was moved %.0f m by us, they went %.0f m. Too far and put there %d times",
        mirror.got, mirror.lost, mirror.late, orders, failed, pushed, went, far_);
    if (mirror.hops || jumps || own || carried)
        Log("  fences: they jumped %lu times. The partner jumped with them %d times, %.2f m off on average, by himself %d times, could not and was put over %d times", mirror.hops, jumps,
            jumps ? jump_off / jumps : 0, own, carried);
    if (moved) Log("  far away: the partner was moved along %d times, up to %.0f m from you, without ground under them %d times", moved, gone_far, bare);
    if (Way() > 5) Log("  his own legs did %.0f%% of the way, over %.0f m", 100 * Own() / Way(), Way());
    static const char* const kPart[4] = {"setting off", "going on", "stopping", "by an order to walk"};
    for (int i = 0; i < 4; i++)
        if (steps[i].they > 1) Log("    %s: %.0f%% of %.0f m", kPart[i], 100 * steps[i].own / steps[i].they, steps[i].they);
    Log("  he walks %s. Faster by %.2f walking, %.2f jogging, %.2f running. They sprinted %d times, moved without pushing %d times, went another way than they pushed %d times, the pace was a guess in %d frames", no_stick ? "by orders" : "by their stick", trim[0], trim[1], trim[2],
        sprints, odd, aside, guessed);
    char d[200] = "nobody";
    if (partner && Held() == partner && LegsOk(partner)) Describe(partner, d);
    Log("  he walked although he should stand, stopped again %d times. Now: %s", walked_on, d);
    if (partner && Held() == partner && LegsOk(partner)) {
        const float* wish = (const float*)(partner + 0xE80);
        Log("  the game wants him to look %.2f %.2f, at something %08lx, turn %ld %ld %08lx. They look %.2f %.2f, he is %.0f degrees off", wish[0], wish[2], Read(partner + 0xFE4),
            (long)Read(partner + 0xB90), (long)Read(partner + 0xB94), Read(partner + 0xBC0), face[0], face[1], LooksOff(partner, face) * 180 / kPi);
    }
    if (acts) Log("  small scenes of his that were stopped because they walked on: %d", acts);
    if (turns) Log("  he looked %.0f degrees away from where they look, on average. The game was asked to turn him %d times, %.1f s we did it ourselves", turned / turns * 180 / kPi, asked, by_hand / 5.0);
    if (knocked) Log("  he was knocked down or fell %d times", knocked);
    if (falls || deaths || raised) Log("  they fell %d times and died %d times. He had to be put on his feet %d times", falls, deaths, raised);
    if (climbs || unclimbed) Log("  ladders: climbed with them %d times, %.2f m off on average, could not get on %d times", climbs, climbs ? climb_off / climbs : 0, unclimbed);
}
void Follow::Stop(DWORD now) {
    bool ours = was != STAND;
    was = STAND;
    if (!ours) {
        if (now - stopped < 300 || Read(partner + 0x18C) != partner + 0x1A60 || InJump(partner) || !Going(partner)) return;
        if (walked_on++ < 20) {
            char d[200];
            Describe(partner, d);
            Log("  he walks although he should stand, so he is stopped again: %s", d);
        }
    }
    StopWalk(legs, partner);
    stopped = now;
}
static float Away(const float* a, const float* b) {
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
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
    bool foot = mirror.state == ON_FOOT || Lies(mirror.state), car = mirror.state == IN_CAR;
    bool old = !mirror.any || mirror.Quiet(now) > 1000 || (!foot && !car);
    if (old && (!distant || !moved_at)) return distant;
    const float* spot = old ? moved_to : mirror.last;
    float away = Flat(spot, Pos(player)), off_ = Flat(spot, at);
    bool now_far = old || away > (distant ? kWalks - 30 : kWalks) || (car && (distant || off_ > kNoCar));
    if (now_far != distant) {
        distant = now_far;
        Log(distant ? "  %s %.0f m away: the partner is moved along from here on" : "  %s %.0f m away: the partner walks again", who, away);
        if (on_ladder && Read(partner + 0x18C) == partner + 0x16D0) ClimbOff(legs.moves, partner);
        if (distant) Stop(now);
        was = STAND;
        on_ladder = jumping = behind = have_last = false;
        off_foot = 0;
        fell = 0;
        doing.done = true;
        moved_at = 0;
        if (!distant) return false;
    }
    if (!distant) return false;
    bool sank = moved_at && moved_to[1] - at[1] > 1.5f;
    if (now - moved_at < 1000 || (off_ < 3 && !sank && fabsf(spot[1] - at[1]) < 2.5f)) return true;
    if (sank && !bare++) Log("  there is no ground under the partner %.0f m from you, so they are put back up", away);
    if (away > gone_far) gone_far = away;
    moved++;
    moved_at = now | 1;
    memmove(moved_to, spot, 12);
    PutOn(game, player, partner, moved_to);
    return true;
}

// The other player is on a ladder or pipe, or the partner still is.
bool Follow::Ladder(DWORD player, DWORD t, DWORD st, const float* want, bool lost, DWORD ms, DWORD now) {
    static const DWORD kClimb = 0x16D0, kOnFoot = 0x1A60;
    Doing::Step s;
    bool they = !lost && doing.Climbing(t, &s);
    const float* at = Pos(partner);
    // Getting on takes them a second. From the top that swings them out over the hole, and he has nothing to hold on to yet: he would fall.
    // So he waits where they stood. From below they go up over 2 m meanwhile (the ladder's spot is that high), and there he goes along.
    bool on = they && (s.what < STILL || s.what > OFF_BOTTOM);
    if (on && (!getting || ledge_n != s.n)) { ledge_n = s.n; memcpy(ledge, want, 12); }
    getting = on;
    hold = on && !(doing.climb.n == s.n && ledge[1] < doing.climb.spot[1] - 1.5f && want[1] > ledge[1] + 0.3f);
    if (st == kClimb) {
        if (!on_ladder) return true;                   // the game sent him up by itself: let it finish
        if (they && s.n == climb_n) {
            ClimbGo(partner, s, ms);
            step = s;
            climb_seen = now;
            worst = fmaxf(worst, Away(at, want));
            return true;
        }
        // They are off it. At an end he gets off by himself, that takes a moment. Half way up they let go, and so does he.
        bool leaving = Read(partner + kClimb + 0x20) > SLIDE, end = step.what > SLIDE;
        if (!leaving && !end) { step.what = STILL; ClimbGo(partner, step, ms); }
        if (now - climb_seen > (leaving || end ? 2500u : 300u)) {
            Log("  they are off the ladder and he is not, so he is put next to it");
            ClimbOff(legs.moves, partner);
            PutOn(game, player, partner, want);
        }
        return true;
    }
    if (on_ladder) {
        on_ladder = false;
        climbs++;
        climb_off += worst;
        was = STAND;
        Log("  the partner climbed %.1f m in %.1f s, at most %.2f m off", at[1] - climb_from, (now - climb_at) / 1000.0, worst);
    }
    if (!they || s.what < STILL || s.what > SLIDE) return false;   // still getting on, or already getting off
    if (s.n != climb_n) { climb_n = s.n; tries = 0; }
    if (tries > 5 || (tries && now - tried_at < 500) || st != kOnFoot || jumping || !legs.moves.set) return false;
    tries++;
    tried_at = now;
    StopWalk(legs, partner);
    was = STAND;
    climb_from = at[1];
    const char* no = doing.climb.n == s.n ? ClimbOn(legs.moves, partner, doing.climb, s) : "it is not known which ladder";
    if (no) {
        if (tries > 1) return Read(partner + 0x18C) == partner + kClimb;
        unclimbed++;
        Log("  they climb %.2f m up at %.2f %.2f %.2f, he cannot: %s", s.up, doing.climb.spot[0], doing.climb.spot[1], doing.climb.spot[2], no);
        return Read(partner + 0x18C) == partner + kClimb;
    }
    if (tries > 1) { unclimbed--; Log("  he can now, on try %d", tries); }
    Log("  on the ladder with them, %.2f m up, doing %d", s.up, s.what);
    on_ladder = true;
    tries = 99;                                        // it worked: once for every climb of theirs
    behind = false;
    climb_at = climb_seen = now;
    step = s;
    worst = 0;
    return true;
}

// They jumped. He makes the same jump at the same moment, from the same spot.
bool Follow::Jump(DWORD t, DWORD st, const float* want, DWORD now) {
    bool air = st == 0x1A60 && InJump(partner);
    if (jumping) {
        if (air && now - jump_at < 4000) { worst = fmaxf(worst, Away(Pos(partner), want)); return true; }
        jumping = false;
        was = STAND;
        if (told) { jumps++; jump_off += worst; } else own++;
        Log("  %s: %.1f s, at most %.2f m off", told ? "jumped with them" : "he jumped by himself", (now - jump_at) / 1000.0, worst);
        endless = air;
    }
    if (!air) endless = false;
    if (endless) return false;
    if (doing.any && !doing.done && (int)(t - doing.jump.clock) >= 0) {
        const Trick& a = doing.jump;
        DWORD late = t - a.clock;
        const char* no = 0;
        doing.done = true;
        if (air) no = "he is in the air already";
        else if (!legs.moves.set) no = "the game's functions were not found";
        else if (st != 0x1A60) no = "he is not on foot";
        else if (late > 600) no = "it came too late";
        else if (Away(Pos(partner), a.spot) > 2.5f) no = "he is not there";
        else {
            StopWalk(legs, partner);
            was = STAND;
            SetSpot(legs.moves, partner, a.spot);
            no = JumpNow(legs.moves, partner, a);
        }
        behind = no && legs.moves.set;
        over = a;
        memcpy(stand, Away(Pos(partner), a.spot) < 1 ? a.spot : Pos(partner), 12);   // where they jumped, or where he is
        if (no) carried++;
        Log("  they jumped from %.2f %.2f %.2f to %.2f %.2f %.2f, animation %08lx. %s", a.spot[0], a.spot[1], a.spot[2], a.to[0], a.to[1], a.to[2], a.anim,
            no ? no : "So does he");
        if (!no) { jumping = told = true; jump_at = now; worst = 0; return true; }
    }
    if (air) { jumping = true; told = false; jump_at = now; worst = 0; }
    return air;
}

// They are over a fence and he could not jump with them. Pulled along their path he would go through it, and sent after them he would jump it later,
// all alone. So he stands still until they are down on the other side, and is put there in one go.
bool Follow::Behind(DWORD player, const float* want, DWORD t) {
    float x = over.to[0] - over.spot[0], z = over.to[2] - over.spot[2], n = x * x + z * z;
    auto part = [&](const float* p) { return n < 0.01f ? 1 : ((p[0] - over.spot[0]) * x + (p[2] - over.spot[2]) * z) / n; };   // 0: where they jumped, 1: where they landed
    bool down = part(want) > 0.9f && fabsf(want[1] - over.to[1]) < 0.4f;
    if (!down && t - over.clock < 3000) return true;
    behind = false;
    if (part(want) > 0.5f && part(Pos(partner)) < 0.5f) {
        Log("  they are on the other side, so he is put there too");
        PutOn(game, player, partner, want);
    }
    return false;
}

void Follow::Force(DWORD player, const float* want, BYTE state, DWORD ms, DWORD now) {
    const float *at = Pos(partner), *me = Pos(player);
    float to[3] = {want[0], want[1], want[2]}, d = Flat(to, me);
    if (d < kRoom && fabsf(to[1] - me[1]) < 1.5f) {    // they stand where you are: next to you is as close as he gets
        const float* from = d > 0.05f ? to : at;
        float x = from[0] - me[0], z = from[2] - me[2], n = sqrtf(x * x + z * z);
        if (n < 0.01f) { x = n = 1; z = 0; }
        to[0] = me[0] + x / n * kRoom;
        to[2] = me[2] + z / n * kRoom;
    }
    float off_ = Away(at, to);
    if (off_ > kSnap) {
        if (state == ELSEWHERE) return;                // a scene, or a load: he waits
        if (far_++ < 20) Log("  %.1f m off, so put there at once", off_);
        PutOn(game, player, partner, to);
        Stop(now);
        return;
    }
    if (!legs.moves.set) return;
    if (now - glide_at > 100 || Away(at, put) > 1)
        for (int i = 0; i < 3; i++) lag[i] = at[i] - to[i];
    glide_at = now;
    float far_off = sqrtf(lag[0] * lag[0] + lag[1] * lag[1] + lag[2] * lag[2]), k = expf(-(float)ms / 100), most = kPush * ms / 1000;
    if (far_off * (1 - k) > most) k = 1 - most / far_off;
    for (int i = 0; i < 3; i++) put[i] = to[i] + (lag[i] *= k);
    float step = Away(at, put);
    if (step < 0.005f) return;
    pushed += step;
    Nudge(legs.moves, partner, put);
}

void Follow::Face(BYTE state, DWORD ms, DWORD now, bool often) {
    float off_ = fabsf(LooksOff(partner, face));
    if (often) { turned += off_; turns++; }
    bool walks = (was != STAND || gait != STAND) && state == ON_FOOT, near_ = off_ < (walks ? 0.6f : 0.2f);
    bool other = face[0] * asked_face[0] + face[1] * asked_face[1] < 0.9995f;
    if (!walks && !by_stick && legs.moves.face && now - asked_at > (other ? 200u : near_ ? 0xFFFFFFFFu : 2000u)) {
        memcpy(asked_face, face, 8);
        asked_at = now;
        asked++;
        FaceWay(legs.moves, partner, face);
    }
    if (near_) { off_since = now; return; }
    if (legs.moves.face && now - off_since < (walks ? 800u : 1500u)) return;
    if (often) by_hand++;
    TurnTo(partner, face, ms);
}

// The legs: an order to walk the way they go, at their speed. Where he is does not depend on it any more.
void Follow::Legwork(DWORD ms) {
    const float *at = Pos(partner), *v = going;
    float x = at[0] - spot[0], z = at[2] - spot[2], fast = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (have_spot && fast > 0.5f && x * x + z * z < 0.25f) {
        float own_ = (x * v[0] + z * v[1]) / fast, they = fast * ms / 1000;
        DWORD since = frame - gait_at;
        int part = !led ? 3 : gait == STAND ? 2 : since < 700 ? 0 : 1;
        steps[part].own += own_;
        steps[part].they += they;
        if (part == 1) { lately.own += own_; lately.they += they; }
    }
    have_spot = false;
}

bool Follow::ByStick(BYTE state, bool lost, DWORD t, DWORD now) {
    static const float kPace[3] = {1.7f, 2.8f, 5.9f};
    if (no_stick || !legs.moves.steps) return false;
    int g = STAND;
    float way[2] = {face[0], face[1]}, fast = sqrtf(going[0] * going[0] + going[1] * going[1]);
    if (!lost && state == ON_FOOT && !hold) {
        bool known = mirror.Stick(t + kAhead, &g, way) && odd < 3;
        if (!known || g != STAND || fast < 1) drift_at = now;
        bool drift = now - drift_at > 400;
        if (drift && !drifts) odd++;
        drifts = drift;
        if (!known || drift) {
            g = SpeedName(fast);
            if (g != STAND) { way[0] = going[0] / fast; way[1] = going[1] / fast; guessed++; }
        }
        if (g == STAND || fast < 1 || way[0] * going[0] + way[1] * going[1] > 0.5f * fast) aside_at = now;
        bool stray = now - aside_at > 400;
        if (stray && !strays) aside++;
        strays = stray;
        if (stray) { way[0] = going[0] / fast; way[1] = going[1] / fast; }
        if (g == SPRINT) { if (gait != RUN) sprints++; g = RUN; }
        if (g == STAND) memcpy(way, face, 8);
    }
    if (g != gait) {
        gait = g;
        gait_at = now;
        lately = {};
    }
    float ratio = 1;
    if (g != STAND) {
        if (lately.they > 4) {
            if (lately.own < lately.they * 0.25f) {
                if (++fails >= 2) {
                    char d[200];
                    Describe(partner, d);
                    Log("  their stick does not move him: his legs did %.1f of %.1f m, pace %d, his %d. From here on he gets orders: %s", lately.own, lately.they, g, GaitNow(partner), d);
                    no_stick = true;
                    gait = STAND;
                    Unhook(partner);
                    return false;
                }
            } else {
                fails = 0;
                trim[g] = fminf(1.3f, fmaxf(0.75f, trim[g] * sqrtf(fminf(1.3f, fmaxf(0.75f, lately.they / lately.own)))));
            }
            lately = {};
        }
        ratio = trim[g];
        if (now - gait_at > 700 && fast > 0.6f) ratio *= fminf(1.2f, fmaxf(0.7f, fast / kPace[g]));
        ratio = fminf(1.35f, fmaxf(0.6f, ratio));
    }
    const char* no = Lead(legs.moves, partner, g, way, ratio);
    if (!no) { path_at = now; return true; }
    if (now - path_at > 3000) {
        Log("  he does not walk by their stick: %s. So he gets orders", no);
        no_stick = true;
        gait = STAND;
        return false;
    }
    if (was != STAND || Going(partner)) Stop(now);
    else if (now - stopped >= 300) { StopWalk(legs, partner); stopped = now; }
    return true;
}
void Follow::Walk(DWORD player, const float* want, BYTE state, bool lost, DWORD t, DWORD now) {
    const float* at = Pos(partner);
    bool stay = lost || state != ON_FOOT || !mirror.Look(t, &look);
    if (stay != quiet) {
        quiet = stay;
        if (!stay) Log("  going on");
        else if (lost) Log("  no message for a second, the partner stands still");
        else Log("  %s not on foot, the partner stands still", who);
    }
    pace = 0;
    if (stay || by_stick) Stop(now);
    if (stay) return;
    memcpy(look.want, want, 12);
    float d = Away(at, want), fast = sqrtf(look.v[0] * look.v[0] + look.v[1] * look.v[1]);
    pace = fast;
    if (now - t0 > 3000) {
        auto& o = off[fast < 0.4f ? 0 : fast < 3 ? 1 : 2];
        o.sum += d;
        o.n++;
        if (d > o.worst) o.worst = d;
    }
    if (by_stick) {
        if (now - said >= say) {
            said = now;
            Log("  %5.1f s: %.2f m off, their speed %.1f, their stick %d, his legs %d, partner %.2f %.2f %.2f", (now - t0) / 1000.0, d, fast, gait, GaitNow(partner), at[0], at[1], at[2]);
        }
        return;
    }
    Order o = Steer(at, look, was);
    if (doing.any && !doing.done) {                    // a jump is coming: up to the fence and no further, or he would plan his own way over it
        memcpy(o.to, doing.jump.spot, 12);
        if (Flat(at, o.to) < 0.4f) o.speed = STAND;
    }
    int path = was == STAND ? NO_PATH : PathState(partner);
    if (path < 0) {                                    // the game's next step is to stop him, so send him to a spot that is surely fine
        failed++;
        if (o.speed != STAND) memcpy(o.to, look.known, 12);
    } else if (o.speed != STAND && fast >= 0.4f && !(doing.any && !doing.done)) {
        float x = o.to[0] - want[0], z = o.to[2] - want[2], n = sqrtf(x * x + z * z), more = fminf(n, fmaxf(0, 8 - n));
        if (n > 0.3f) { o.to[0] += x / n * more; o.to[2] += z / n * more; }
    }
    if (o.speed != STAND && fast < 0.4f && Flat(want, Pos(player)) < 1.2f) o.speed = STAND;   // not into you
    if (o.speed == STAND) Stop(now);
    else {
        float way[2] = {o.to[0] - at[0], o.to[2] - at[2]}, n = sqrtf(way[0] * way[0] + way[1] * way[1]);
        if (n > 0.1f) { way[0] /= n; way[1] /= n; }
        float same = way[0] * sent.way[0] + way[1] * sent.way[1], left = Flat(sent.to, at);
        bool fresh = was == STAND || path < 0 || !Going(partner) || same < 0.94f || left < fmaxf(0.5f, fast * 0.6f);
        if (was == STAND || (fresh && now - sent.at >= (same < 0.5f ? 200u : 500u))) {
            GoTo(legs, partner, o.to, o.speed, true, o.ratio);
            orders++;
            memcpy(sent.to, o.to, 12);
            memcpy(sent.way, way, 8);
            sent.at = now;
            sent.ratio = o.ratio;
        } else if (o.speed != was || fabsf(o.ratio - sent.ratio) > 0.07f) {
            SetPace(legs, partner, o.speed, o.ratio);
            sent.ratio = o.ratio;
        }
    }
    was = o.speed;
    if (now - said >= say) {
        said = now;
        Log("  %5.1f s: %.2f m off, their speed %.1f, order %d x %.2f, partner %.2f %.2f %.2f", (now - t0) / 1000.0, d, fast, o.speed, o.ratio, at[0], at[1], at[2]);
    }
}
bool Follow::Lying(const float* want, BYTE state, bool lost, DWORD player, DWORD ms, DWORD now) {
    const Moves& m = legs.moves;
    bool down = Down(partner), lie = Lies(state);
    float d = Away(Pos(partner), want);
    bool fresh = lie && !with;
    if (fresh) {
        with = true;
        (state == DEAD ? deaths : falls)++;
        Log(state == DEAD ? "  %s dead, so the partner goes down" : "  %s down, so is the partner", who);
        if (!down && d <= kSnap) { KnockDown(m, partner); knock_at = now; }
        if (was != STAND) Stop(now);
    }
    if (state == DEAD && !dead) {
        dead = true;
        if (with && !fresh) { falls--; deaths++; Log("  %s dead now", who); }   // it began as a fall
    }
    if (!lie) with = dead = false;
    if (!down) {
        if (fell && !lie) { Log("  he is on his feet again after %.1f s", (now - fell) / 1000.0); fell = 0; }
        if (state == DEAD && d <= kSnap && now - knock_at > 1500) { KnockDown(m, partner); knock_at = now; }
        limp = false;
        return lie && now - knock_at < 500;
    }
    if (!fell) {
        fell = now ? now : 1;
        same_fall = false;
        if (state == ON_FOOT) knocked++;
    }
    was = STAND;
    if (DWORD s = Read(partner + 0x1360); s != fall_step && fall_lines < 60) {
        fall_step = s;
        fall_lines++;
        Log("  his fall: step %ld", (long)s);
    }
    if (state == DEAD) {
        if (!limp) { limp = true; StayDown(m, partner); }
        if (d > kSnap && !lost) { limp = false; raised++; GetUp(m, partner); return true; }
    }
    if (lie) {
        if (d > 0.3f && d <= kSnap && !lost) Force(player, want, state, ms, now);
        fell = now ? now : 1;
        same_fall = true;
        return true;
    }
    if (!limp && now - fell < (same_fall ? 1500u : 6000u)) return true;
    raised++;
    if (raised < 20) Log(limp ? "  they live again, so he is put on his feet" : "  he is still down although they stand, so he is put on his feet");
    limp = false;
    GetUp(m, partner);
    return true;
}
const char* Follow::Step(DWORD player, DWORD now) {
    if (Held() != partner) return "the partner was let go";
    if (!LegsOk(partner)) return "the movement part does not look right";
    DWORD ms = now - frame;
    if (!ms) return 0;
    frame = now;
    by_stick = false;
    const char* no = Frame(player, ms > 100 ? 100 : ms, now);
    if (!by_stick) { Unlead(partner); gait = STAND; }
    led = by_stick;
    return no;
}
const char* Follow::Frame(DWORD player, DWORD ms, DWORD now) {
    bool often = now - tick >= 200;
    if (often) tick = now;
    if (Following(partner)) return 0;                  // give the game a moment to end its own behaviour
    if (Far(player, Pos(partner), now)) return 0;
    float want[3];
    BYTE state;
    DWORD t = mirror.Time(now, kBehind), st = Read(partner + 0x18C) - partner;
    bool lost = mirror.Quiet(now) > 1000;
    if (!mirror.any || !mirror.Raw(t, want, &state, face)) {  // nothing yet, or they are in a car
        if (st == 0x1A60 && !InJump(partner)) {
            if (mirror.any && !quiet) { quiet = true; Log("  %s not on foot, the partner stands still", who); }
            Stop(now);
        }
        have_last = behind = false;
        return 0;
    }
    if (have_last && Flat(last, want) < 2) went += Flat(last, want);
    memcpy(last, want, 12);
    have_last = true;
    if (Ladder(player, t, st, want, lost, ms, now)) {
        off_foot = 0;
        return !on_ladder ? 0 : now - climb_at > 120000 ? "the partner is on a ladder for over two minutes" : 0;
    }
    if (Jump(t, st, want, now)) { off_foot = 0; return 0; }
    Legwork(ms);
    if (Acting(partner) && state == ON_FOOT && !lost) {
        float v[2], d = Flat(want, Pos(partner));
        mirror.Speed(v);
        if (d > 0.7f && d < 20 && v[0] * v[0] + v[1] * v[1] > 0.25f) {
            acts++;
            StopActing(legs.moves, partner);
            was = STAND;
        }
    }
    st = Read(partner + 0x18C) - partner;
    if (st != 0x1A60 && !Down(partner)) {              // not on foot and not falling: the game does something with him
        if (often) off_foot++;
        return off_foot > 25 ? "the partner is not on foot" : 0;
    }
    off_foot = 0;
    // A car hit him, or he fell. The game lets him fall and get up, that takes 4 to 6 seconds. Pulling at him then keeps him down.
    if (Lying(want, state, lost, player, ms, now)) return 0;
    if (behind && Behind(player, want, t)) {
        Stop(now);
        Force(player, stand, state, ms, now);          // his legs run out slowly, that would take him into it
        Face(state, ms, now, often);
        return 0;                                      // Legwork is off for this frame, there is no spot from before
    }
    if (!mirror.Pace(t, going) || lost) going[0] = going[1] = 0;
    if (st == 0x1A60) by_stick = ByStick(state, lost, t, now);
    if (!lost) {
        Force(player, hold ? ledge : want, state, ms, now);
        Face(state, ms, now, often);
    }
    if (often && st == 0x1A60) Walk(player, want, state, lost, t, now);
    memcpy(spot, Pos(partner), 12);
    have_spot = !lost;
    return 0;
}
