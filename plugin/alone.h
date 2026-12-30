#pragma once
#include "ride.h"

struct Alone {
    bool on;
    Ride ride;
    void Start(const RideGame& g, const Game& people, const Route& road, const char* type);
    bool Frame(DWORD player, DWORD partner, bool key, bool stop);
private:
    void Send(const float* matrix, double at);
    void Finish(const char* why);
    const Route* road;
    char type[24];
    enum { WAIT, GO, STAND, OUT_ } doing;
    double since, sat, run, sent;
    int next;
    DWORD count;
    bool rode_along, told;
    float spot[3];
};
