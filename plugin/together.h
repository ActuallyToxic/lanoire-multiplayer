// Test D: two PCs, both walk, each sees the other as their partner. The guest looks like the partner on their own screen.
#pragma once
#include "clock.h"
#include "disguise.h"
#include "follow.h"
#include "hello.h"
#include "ride.h"
#include "street.h"

enum Role { NOBODY = 0, HOST = 1, GUEST = 2 };
enum { KEY_END = 1, KEY_LOOKS = 2, KEY_HANDS = 4, KEY_CAR = 16 };

struct Together {
    Role role;                 // NOBODY: not running
    void Start(Role r, const Link& l, const Game& g, const Legs& legs, const Looks& looks, DWORD now);
    // Once a frame. front: is the game's window in front. away: milliseconds it was not, counted by another thread.
    void Frame(DWORD now, int keys, bool front, DWORD away);

    Game game;
    Looks looks;
    Hello hello;
    Follow follow;
    Telling telling;           // your own jumps and climbs
    Disguise disguise;
    DWORD sent, count, bodies, pushed;
    const Clock* clock;        // stays the same between two starts. 0: the time of day is not shared
    Ride* ride;                // the same. 0: cars are not shared
    Street* street;            // the same. 0: traffic and people are not shared
    int clocks;                // how often this game's time was set
    DWORD body;                // the person who is your friend right now, 0: nobody
private:
    static bool GotBody(void* me, const BYTE* data, int size, DWORD now);
    const char* NotWalking(const char* no, bool there, DWORD player, DWORD partner, DWORD now);
    void Dress(const char* no, bool there, DWORD player, DWORD partner, DWORD now);
    void Time(DWORD player, DWORD now);
    void Guard(DWORD partner);
    bool Cars(bool me, bool there, DWORD player, DWORD partner, bool key, DWORD now);
    void Town(bool with, DWORD player, DWORD now);
    void Numbers(DWORD now);
    void Finish(DWORD now);
    Legs legs;
    bool hands_off, want_look, was_front, leaving, in_car, told_cars;
    DWORD car_since, car_end;
    DWORD frame, was_away, left_at, fine, ready, tried, tries, minute, near_said, start;
    DWORD quiet_ms, still_ms, stills, away_ms;   // friend silent; this game stood still, how often, and of that out of the window
    const char *told, *look_told;
    DWORD their_front;
    int their_time;            // seconds since midnight in the host's game, -1: nothing new
    DWORD time_sent, awake;
    DWORD guarded, guard_kind;
    BYTE guard_was;
    bool fell;
};
