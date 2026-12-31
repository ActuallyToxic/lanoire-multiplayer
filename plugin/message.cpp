#include "message.h"
#include <math.h>
#include <string.h>

// 0 mark, 4 version, 5 kind, 6 state, 7 pace, 8 count, 12 clock, 16 position, 28 facing, 36 direction
static const BYTE kHead[6] = {'L', 'N', 'M', 'P', 2, 1};

void Pack(const Body& b, BYTE* out) {
    memcpy(out, kHead, 6);
    out[6] = b.state;
    out[7] = b.gait;
    memcpy(out + 8, &b.count, 4);
    memcpy(out + 12, &b.clock, 4);
    memcpy(out + 16, b.p, 12);
    memcpy(out + 28, b.face, 8);
    memcpy(out + 36, b.way, 8);
}
bool Unpack(const BYTE* in, int size, Body* b) {
    if (size != kBodySize || memcmp(in, kHead, 6) || in[6] > DEAD || in[7] > 6) return false;
    Body r;
    r.state = in[6];
    r.gait = in[7];
    memcpy(&r.count, in + 8, 4);
    memcpy(&r.clock, in + 12, 4);
    memcpy(r.p, in + 16, 12);
    memcpy(r.face, in + 28, 8);
    memcpy(r.way, in + 36, 8);
    for (float v : r.p) if (!(fabsf(v) < 20000)) return false;
    float n = r.face[0] * r.face[0] + r.face[1] * r.face[1];
    if (!(n > 0.8f && n < 1.2f)) return false;
    n = r.way[0] * r.way[0] + r.way[1] * r.way[1];
    if (r.gait && !(n > 0.8f && n < 1.2f)) return false;
    *b = r;
    return true;
}
