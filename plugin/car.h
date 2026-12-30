#pragma once
#include "world.h"

struct Cars {
    Shared shared;
    DWORD traffic_ptr;
    DWORD car_vtable;
    DWORD ground;
    DWORD spawn;
    DWORD despawn;
};

const int kSaveSize = 65;

DWORD PickCar(const Cars& c, char* name, int size);
bool StillThere(const Cars& c, DWORD car);
DWORD LiveVehicle(const Cars& c, DWORD car);
bool SaveCar(const Cars& c, DWORD car, BYTE* bytes);
bool LoadCar(const Cars& c, DWORD car, const BYTE* bytes);
const char* ApplyCar(const Cars& c, DWORD car);

const char* StartCarTest(const Cars& c, DWORD player, LogFn log);
bool CarTestRunning();
void StepCarTest(const Cars& c, DWORD ms, LogFn log);
