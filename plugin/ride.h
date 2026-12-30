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
void PackCar(const CarWord& c, BYTE* out);
bool UnpackCar(const BYTE* in, int size, CarWord* c);

struct RideGame {
    DriveGame cars;
    DWORD seat, stand;
    DWORD traffic_ptr, case_car, spawn, despawn;
    double (*clock)();
};
bool FindRide(DWORD slide, RideGame* g);

struct Ride {
    const RideGame* game;
    DWORD who;
    void Start(const Game& people);
    bool Take(const BYTE* data, int size);
    void Say(const Link& l, DWORD player);
    bool Frame(DWORD player, DWORD partner, bool can, bool free, const float* on_foot, bool key);
    void Drop(DWORD player, DWORD partner, const char* why);
    void Numbers();
    void Result();

    DWORD car, mine, count, got, lost, late, wide;
    int seat, placed, seated;
    float sign;
    double steered, rode, along;
private:
    DWORD Pick(DWORD in, const float* at, float* score);
    const char* Ready(DWORD player, DWORD in, int my_seat);
    void Fetch(double now);
    void Return();
    void Follow(DWORD player, bool inside, double now, float dt);
    void Key(DWORD player, DWORD in, int my_seat);
    void Out(DWORD person, const float* spot);
    void Beside(DWORD of, float side, float height, float* spot);
    void Free(DWORD partner, const float* spot, const char* why);
    Game people;
    CarWord last;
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
    bool fetch_said;
    struct { int all, people, game, body, side; } near_;
};
