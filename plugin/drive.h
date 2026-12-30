#pragma once
#include <windows.h>

struct DriveGame {
    DWORD place, speed, tell;
    DWORD cars_ptr;
};
bool FindDrive(DWORD slide, DriveGame* g);

struct Spot { float t, m[16]; };
struct Want { float at[3], speed[3], heading, turn; };
struct Route {
    static const int kMost = 1240;
    Spot s[kMost];
    int n;
    void Clear() { n = 0; }
    bool Add(float t, const float* matrix);
    float Length() const { return n ? s[n - 1].t : 0; }
    Want At(float t) const;
};
struct Push { float speed[3], spin[3], off, side, turn_off; };
Push Toward(const Want& w, const float* matrix, const float* speed, const float* spin, float sign);

struct Drive {
    enum { NOTHING, RECORD, SETTLE, PLAY } doing;
    Route route;
    void Frame(const DriveGame& g, DWORD player, bool key, double ms);
private:
    void Begin(DWORD car);
    void Finish(const char* why);
    void Play(const DriveGame& g, double ms);
    void End(const char* why);
    DWORD car, last_car;
    double start, last, settle;
    float before[3], heading_before, sign, gone[3], turned, since;
    double fit_top, fit_low, turn_top, turn_low, sum, sum_side, sum_turn;
    float worst, worst_side, worst_turn, fastest;
    int frames, late, placed, asleep;
    bool good;
};
