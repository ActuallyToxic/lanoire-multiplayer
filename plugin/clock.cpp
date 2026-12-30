#include "clock.h"
#include <string.h>

static const DWORD kTime = 0x288;
static const BYTE kHead[8] = {'L', 'N', 'M', 'P', 1, 5, 0, 0};

bool FindClock(DWORD slide, Clock* c) {
    static const BYTE kStart[4] = {0x8B, 0x11, 0x8B, 0x0D}, kNext[9] = {0x83, 0xEC, 0x10, 0x05, 0x88, 0x02, 0x00, 0x00, 0x56};
    *c = {0x1526570 + slide, 0x94FC60 + slide};
    return !memcmp((void*)c->set, kStart, sizeof kStart) && !memcmp((void*)(c->set + 8), kNext, sizeof kNext);
}
int DaySecond(const Clock& c) {
    DWORD cases = Read(c.cases_ptr);
    return cases && Read(cases) ? (int)(Read(cases + kTime) % kDay) : -1;
}
int ClockOff(int mine, int theirs) {
    int off = (theirs - mine) % kDay;
    return off > kDay / 2 ? off - kDay : off < -kDay / 2 ? off + kDay : off;
}
bool SetDaySecond(const Clock& c, int second) {
    int mine = DaySecond(c);
    if (mine < 0 || second < 0 || second >= kDay) return false;
    DWORD cases = Read(c.cases_ptr), now = Read(cases + kTime), fn = c.set;
    int off = ClockOff(mine, second);
    if (off < 0 && now < (DWORD)-off) off += kDay;
    alignas(4) DWORD to = now + off;
    DWORD* at = &to;
    __asm__ volatile("call *%%edx" : "+a"(cases), "+c"(at), "+d"(fn) : : "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7",
                     "st", "st(1)", "st(2)", "st(3)", "st(4)", "st(5)", "st(6)", "st(7)");
    return DaySecond(c) == second;
}
void PackClock(int second, BYTE* out) {
    memcpy(out, kHead, 8);
    memcpy(out + 8, &second, 4);
}
int UnpackClock(const BYTE* in, int size) {
    int second;
    if (size != kClockSize || memcmp(in, kHead, 8)) return -1;
    memcpy(&second, in + 8, 4);
    return second >= 0 && second < kDay ? second : -1;
}
