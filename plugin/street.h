#pragma once
#include "ride.h"
#include "walk.h"

struct Face { DWORD type, head; BYTE body, extra; };
struct StreetCar { WORD id; DWORD type; BYTE colour; Face seat[4]; };
struct StreetMan { WORD id; Face face; };
struct StreetSpot { WORD id; float at[3], heading, up[3], speed[3]; BYTE how; };
enum { GOES = 1, LIES = 2, SITS = 4 };
enum { CARS_AT = 8, CARS_ARE = 9, PEOPLE_AT = 10, PEOPLE_ARE = 11 };

const int kStreetMost = 1180, kSpots = 90;
struct StreetWord {
    BYTE b[kStreetMost];
    int size;
    void Begin(BYTE kind, DWORD clock);
    int Count() const { return b[6]; }
    bool Add(const StreetSpot& s);
    bool Add(const StreetCar& c);
    bool Add(const StreetMan& m);
};
int StreetKind(const BYTE* in, int size, DWORD* clock);
int ReadSpots(const BYTE* in, int size, StreetSpot* out);
int ReadCars(const BYTE* in, int size, StreetCar* out);
int ReadPeople(const BYTE* in, int size, StreetMan* out);
DWORD NameHash(const char* name);

struct StreetGame {
    const RideGame* ride;
    Legs legs;
    DWORD traffic_ptr, people_ptr, buses_ptr, queue_ptr, heads_ptr, links_ptr, actor, generic;
    DWORD cars_off, parked_off, buses_off, room, make, busy, paint, place, wake, doors, fresh, load, seats, person, remove, look, look_off, empty, keep, leave;
    DWORD near_ptr = 0;                                    // the car the game itself picks, only read for the log
};
bool FindStreet(DWORD slide, const RideGame* ride, const Legs& legs, StreetGame* g);
bool TakeCalm(DWORD slide);

struct Street {
    const StreetGame* game;
    void Start();
    bool Take(const BYTE* data, int size);
    void Say(const Link& l, DWORD player, const float* them, const Ride* ride);
    void Show(DWORD player, const float* them, const Ride* ride, bool can);
    void Drop(const char* why);
    WORD NumberOf(DWORD car) const;
    DWORD Give(WORD id);
    void Clear(DWORD car);
    void Numbers();

    bool on;
    int cars_now, people_now, waiting, made_cars, made_people, given_cars, given_people, placed_cars, placed_people, no_type, no_look, asked, full, adopted, painted, gave, falls;
    DWORD sent, bytes, got;
    double car_off, man_off, car_time, man_time;
    float car_worst, man_worst;
private:
    static const int kCars = 128, kPeople = 128, kList = 1024;
    struct List {
        DWORD a[kList];
        int n;
        void Read(DWORD from, DWORD to);
        bool Has(DWORD x) const;
    };
    struct Known { DWORD it, type; WORD id; float at[3], told[3], turn, v[3]; double seen, moved, named, spoke; bool went; };
    struct Car { WORD id; bool used, named, rests, sat, lent, loose; StreetCar is; StreetSpot s; float turn; double t, heard, tried, put, since, wait; DWORD it; };
    struct Man { WORD id; bool used, named, walks, lies; StreetMan is; StreetSpot s; double t, heard, tried, told, put, fell, since; DWORD it; float to[3]; };
    struct Name { DWORD hash, it; };
    Known* Knows(Known* k, int most, DWORD it, DWORD type, const float* at, double now);
    void SayCars(const Link& l, DWORD player, const float* them, const Ride* ride, double now);
    void SayPeople(const Link& l, const float* them, double now);
    void Post(const Link& l, StreetWord& w);
    DWORD Hash(DWORD object);
    void EmptyOut(DWORD car);
    void FaceOf(const void* look, Face* f);
    DWORD Find(DWORD hash, int kind, double now);
    void Names(double now);
    bool SetLook(void* look, const Face& f, double now);
    void Quiet();
    void Loud();
    bool Ours(const Car& c) const;
    bool Ours(const Man& m) const;
    bool Busy(DWORD car, DWORD player, const Ride* ride) const;
    DWORD Same(const Car& c);
    bool MakeCar(Car& c, double now);
    void Seat(Car& c, double now);
    void MoveCar(Car& c, DWORD player, double now, float dt);
    bool Loosen(Car& c, DWORD player, bool goes, float away, double now);
    void Tell(const Car& c, const char* what);
    DWORD Picks() const;
    void AtDoor(DWORD player, double now);
    int loosened, got_in, pushed, still, picks;
    DWORD sits, door, picked;
    double door_at;
    bool door_told, door_in, picked_loose;
    void Unseat(DWORD car);
    void GiveCar(Car& c);
    bool MakeMan(Man& m, double now);
    void MoveMan(Man& m, double now, float dt);
    void GiveMan(Man& m);
    Known cars_[160], people_[160];
    Car car[kCars];
    Man man[kPeople];
    Name names[3][1024];
    int named[3];
    struct { DWORD it, hash; double at; } hashes[256];
    List all, folk;
    WORD next;
    double said_cars, said_people, before, shift, heard, looked, asked_at, tried;
    DWORD base, last_ask;
    bool any, was[5], told_full, told[6];
    void Once(int what, const char* text);
    DWORD player_;
    const Ride* ride_;
    float sign_;
};
