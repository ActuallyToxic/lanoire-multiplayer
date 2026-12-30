#pragma once
#include "place.h"

struct Cars {
    DWORD traffic_ptr;
    DWORD weak_ptr;
    DWORD stream_ptr;
    DWORD stream_vtable;
    DWORD car_vtable;
    DWORD ground;
    DWORD spawn;
    DWORD despawn;
};

const int kSaveSize = 65;
typedef void (*LogFn)(const char* fmt, ...);

DWORD PlayerOnFoot(const Game& g);
DWORD PickCar(const Cars& c, char* name, int size);
bool StillThere(const Cars& c, DWORD car);
DWORD LiveVehicle(const Cars& c, DWORD car);
bool SaveCar(const Cars& c, DWORD car, BYTE* bytes);
bool LoadCar(const Cars& c, DWORD car, const BYTE* bytes);
const char* ApplyCar(const Cars& c, DWORD car);

const char* StartCarTest(const Cars& c, DWORD player, LogFn log);
bool CarTestRunning();
void StepCarTest(const Cars& c, DWORD ms, LogFn log);
