// The message one PC sends about its player. Only numbers. Everything is checked before it is used.
#pragma once
#include <windows.h>

enum { ON_FOOT = 0, IN_CAR = 1, ELSEWHERE = 2, FALLEN = 3, DEAD = 4 };
struct Body {
    DWORD count, clock;    // counts up by one a message; the sender's milliseconds
    float p[3], face[2];   // x, height, z; and which way they look, x and z
    BYTE state;
    BYTE gait = 0;
    float way[2] = {0, 0};
};
const int kBodySize = 44;
void Pack(const Body& b, BYTE* out);                 // writes kBodySize bytes
bool Unpack(const BYTE* in, int size, Body* b);      // false: not ours, or a number is not sane
