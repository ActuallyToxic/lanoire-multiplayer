#pragma once
#include "drive.h"
#include "link.h"
#include "place.h"

struct CarWord {
    DWORD count, clock;
    BYTE seat;
    float m[16];
    char type[24];
};
const int kCarSize = 64;
const BYTE kParked = 4;
void PackCar(const CarWord& c, BYTE* out);
bool UnpackCar(const BYTE* in, int size, CarWord* c);

struct RideGame {
    DriveGame cars;
    DWORD seat, stand;
    DWORD traffic_ptr, case_car, spawn, despawn;
    DWORD drivers_ptr, no_driver, remove, may_go;
    double (*clock)();
};
bool FindRide(DWORD slide, RideGame* g);

struct Ride {
    const RideGame* game;
    DWORD who;
    void Start(const Game& people);
    bool Take(const BYTE* data, int size);
    void Say(const Link& l, DWORD player);
    bool Frame(DWORD player, DWORD partner, bool can, bool free, const float* on_foot, bool key, bool left_car = false);
    void Drop(DWORD player, DWORD partner, const char* why);
    void Numbers();
    void Result();

    DWORD car, mine, count, got, lost, late, wide;
    int seat, placed, seated, parked, drivers, walked_out, cleared, passed;
    float sign;
    double steered, rode, along;
private:
    DWORD Pick(const float* me, DWORD in, const float* at, const char* type, bool same, float* score);
    bool Story(DWORD v);
    bool Usable(DWORD v);
    void Settle(double now, float dt);
    bool GetOut(DWORD partner);
    bool Leaving(DWORD partner, double now);
    void Unblock(DWORD player, float off, double now);
    bool Clear(const float* at, DWORD but);
    bool Sweep(DWORD player, const float* at, float most, DWORD but);
    void Park(DWORD player, DWORD in, double now);
    const char* Ready(DWORD player, DWORD in, int my_seat);
    void Fetch(double now);
    void Return();
    void Follow(DWORD player, bool inside, double now, float dt);
    void Key(DWORD player, DWORD in, int my_seat);
    void Out(DWORD person, const float* spot);
    void Beside(DWORD of, float side, float height, float* spot);
    void Free(DWORD partner, const float* spot, const char* why);
    Game people;
    CarWord last, left;
    Route road;
    Fit own, theirs;
    bool any, far_away, changed;
    DWORD base;
    double shift, heard, sent, before, tried, told_at, said, put_at, body_at, seat_at;
    float came, height, worst;
    double sum;
    DWORD frames, asleep;
    const char* told;
    DWORD fetched;
    BYTE fetched_was[65];
    double fetch_at;
    bool fetch_said, fetch_seen, park_said;
    double leave_at, block_at, unblock_at, left_heard, there_at, settle, out_at, park_at, park_sent, park_wait;
    float mine_at[3], rest[16];
    char car_type[24], mine_type[24];
    struct { int all, people, game, body, side, yours; } near_;
};
