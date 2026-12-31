#pragma once
#include <windows.h>

struct DriveGame {
    DWORD place, speed, tell;
    DWORD cars_ptr;
    DWORD lock, wake;
};
bool FindDrive(DWORD slide, DriveGame* g);

struct Spot { float t, m[16]; };
struct Want { float at[3], speed[3], heading, turn, up[3]; };
struct Route {
    static const int kMost = 1240;
    Spot s[kMost];
    int n;
    void Clear() { n = 0; }
    bool Add(float t, const float* matrix);
    float Length() const { return n ? s[n - 1].t : 0; }
    Want At(float t) const;
};
struct Fit {
    float before[3], heading, gone[3], turned, since, fastest;
    double top, low, turn_top, turn_low;
    void Step(const float* matrix, DWORD body, float dt);
    double Speed() const { return low > 1 ? top / low : 0; }
    double Turn() const { return turn_low > 0.02 ? turn_top / turn_low : 0; }
};
struct Push { float speed[3], spin[3], off, side, turn_off; };
Push Toward(const Want& w, const float* matrix, const float* speed, const float* spin, float sign);

float Turned(float angle);
float Heading(const float* matrix);
const float* CarMatrix(DWORD car);
DWORD BodyOfCar(DWORD car);
const float* CarSpeed(DWORD body);
DWORD CarOf(DWORD person);
bool IsCar(DWORD object);
bool InWorld(const DriveGame& g, DWORD car);
void PlaceCar(const DriveGame& g, DWORD car, const float* where);
bool Floats(DWORD body);
Want Stay(const float* matrix);
Push Steer(const DriveGame& g, DWORD car, DWORD body, const Want& w, float sign, bool* moved);
void Halt(const DriveGame& g, DWORD car);
bool OnRails(DWORD car);
void Rails(const DriveGame& g, DWORD car, bool on);

struct Drive {
    enum { NOTHING, RECORD, SETTLE, PLAY } doing;
    Route route;
    void Frame(const DriveGame& g, DWORD player, bool key, double ms);
    bool Good() const { return !doing && good && route.n; }
    char type[24];
private:
    void Begin(DWORD car);
    void Finish(const char* why);
    void Play(const DriveGame& g, double ms);
    void End(const char* why);
    DWORD car, last_car;
    double start, last, settle;
    float sign;
    Fit fit;
    double sum, sum_side, sum_turn;
    float worst, worst_side, worst_turn;
    int frames, late, placed, asleep;
    bool good;
};
