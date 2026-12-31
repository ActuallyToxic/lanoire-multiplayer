// Stand-ins for the game functions in puppet.h, for the tests. They work on the made-up people and check what they are given.
#pragma once
#include "puppet.h"
#include <math.h>
#include <string.h>

static int m_sets, m_finds, m_jumps, m_climbs, m_changes, m_wrong, m_falls, m_limps;   // m_wrong: something was called with values the game would not like
static bool m_no_jump, m_other_jump, m_refuse, m_no_getup;
static float m_farthest;                                             // the longest single step by SetSpot
alignas(16) static BYTE m_found[0x180], m_section[0x100];
// Two ladders like the game keeps them: each has its lower end at +0x80 and its upper end at +0x110, and an end has its spot at +0x70.
alignas(16) static BYTE m_climbable[2][0x300];
static BYTE* const m_ladder = m_climbable[1] + 0x80;                  // the lower end of the one that is climbed in the tests
static DWORD m_two[2], m_list[2], m_list_at, m_jumper;
static void Ladders(bool there) { m_list[0] = (DWORD)m_two; m_list[1] = (DWORD)(m_two + (there ? 2 : 1)); }   // false: only the other one, 40 m away
static float m_anchor;                                               // the ladder's spot is this far above the ground, 2.2 m in the game
static float m_from[3], m_to[3], m_part;                             // the jump that is going on
extern "C" {
void __cdecl GotSet(const float* p, DWORD who) {
    m_sets++;
    if ((DWORD)p & 15) m_wrong++;
    float* at = (float*)(who + 0x1D0);
    float x = p[0] - at[0], y = p[1] - at[1], z = p[2] - at[2];
    m_farthest = fmaxf(m_farthest, sqrtf(x * x + y * y + z * z));
    memcpy(at, p, 12);
    if (*(DWORD*)(who + 0x18C) == who + 0x1860) *(float*)(who + 0x1870) = 0;   // pulled at, he does not get up
}
static float m_mind[2];
static DWORD m_who, m_faces;
void __cdecl GotFace(const float* way, DWORD mover) {
    m_faces++;
    if ((DWORD)way & 15 || fabsf(way[0] * way[0] + way[2] * way[2] - 1) > 0.01f || way[1]) m_wrong++;
    m_who = mover - 0xE40;
    m_mind[0] = way[0]; m_mind[1] = way[2];
}
void MoveFace(); void MoveNudge();
void __cdecl GotLimp(DWORD fall) {
    m_limps++;
    if (*(float*)(fall - 0x1860 + 0x9E0) > 0) m_wrong++;
    *(DWORD*)(fall + 0x14) = 1;
}
void MoveLimp();
DWORD __cdecl GotFind(DWORD kinds, const float* way, const float* spot, DWORD) {
    m_finds++;
    if (((DWORD)way | (DWORD)spot) & 15 || (kinds != 0x28 && kinds != 0x3C) || fabsf(way[0] * way[0] + way[2] * way[2] - 1) > 0.01f) m_wrong++;
    if (m_no_jump) return 0;
    memset(m_found, 0, sizeof m_found);
    float* f = (float*)m_found;
    for (int i = 0; i < 4; i++) for (int k = 0; k < 3; k++) f[12 * i + k] = way[k] * (m_other_jump ? 3 : 1) * i;   // so many metres from the spot, not places. 3 m further on
    memcpy(m_from, spot, 12);
    m_found[0x120] = 4;
    m_found[0x121] = 1;
    *(DWORD*)(m_found + 0x12C) = (DWORD)m_section;
    return (DWORD)m_found;
}
void __cdecl GotClimb(DWORD end, DWORD c, float up, int, int, int entering) {
    m_climbs++;
    if (end != (DWORD)m_ladder || entering) m_wrong++;
    *(DWORD*)(c + 0x28) = end;
    *(float*)(c + 0x34) = up;
    *(DWORD*)(c + 0x20) = *(DWORD*)(c + 0x24) = 3;
    *(DWORD*)(c - 0x16D0 + 0x18C) = c;
}
void __cdecl GotChange(DWORD who, DWORD type) { m_changes++; if (type != 7 && (type || *(DWORD*)(who + 0x18C) != who + 0x1B18)) m_wrong++; *(DWORD*)(who + 0x18C) = type ? who + 0x1A60 : 0; }
void MoveSet(); void MoveFind(); void MoveClimb(); void MoveChange();
}
__asm__(".intel_syntax noprefix\n"
        ".globl _MoveSet\n_MoveSet:\n push dword ptr [esp+4]\n push eax\n call _GotSet\n add esp, 8\n ret 4\n"
        ".globl _MoveNudge\n_MoveNudge:\n cmp dword ptr [esp+8], 1\n jne 1f\n cmp dword ptr [esp+12], 0\n jne 1f\n push dword ptr [esp+4]\n push eax\n call _GotSet\n add esp, 8\n 1: ret 12\n"
        ".globl _MoveFace\n_MoveFace:\n push esi\n push dword ptr [esp+8]\n call _GotFace\n add esp, 8\n ret 4\n"
        ".globl _MoveFind\n_MoveFind:\n push dword ptr [esp+8]\n push dword ptr [esp+8]\n push ecx\n push eax\n call _GotFind\n add esp, 16\n ret\n"
        ".globl _MoveClimb\n_MoveClimb:\n push dword ptr [esp+20]\n push dword ptr [esp+20]\n push dword ptr [esp+20]\n push dword ptr [esp+20]\n push dword ptr [esp+20]\n"
        " push eax\n call _GotClimb\n add esp, 24\n ret 20\n"
        ".globl _MoveChange\n_MoveChange:\n push dword ptr [esp+4]\n push esi\n call _GotChange\n add esp, 8\n ret 8\n"
        ".globl _MoveLimp\n_MoveLimp:\n push eax\n call _GotLimp\n add esp, 4\n mov ecx, 0x55555555\n mov edx, ecx\n ret\n"
        ".att_syntax prefix\n");
static BYTE __attribute__((thiscall)) MoveJump(DWORD foot, int a1, int a2, int a3, int a4, int a5) {
    DWORD who = foot - 0x1A60, path = *(DWORD*)(who + 0xFE0);
    if (a1 != 1 || a2 != 1 || a3 != 1 || a4 || a5) m_wrong++;
    if (*(DWORD*)(who + 0x6FC) != (DWORD)m_found || !path || *(int*)(path + 0xEC) != 2 || !(*(BYTE*)(foot + 0x1E) & 0x10)) { m_wrong++; return 0; }
    if (m_refuse) return 0;
    *(BYTE*)(foot + 0x1C) = 1;
    m_jumps++;
    m_jumper = who;
    m_part = 0;
    for (int k = 0; k < 3; k++) m_to[k] = m_from[k] + ((float*)(m_found + 0x90))[k];
    return 1;
}
static void __stdcall MoveClean(DWORD, DWORD) {}
static BYTE __cdecl MoveFall(DWORD who, DWORD other) {
    if (other || *(DWORD*)(who + 0x18C) != who + 0x1A60) { m_wrong++; return 0; }
    m_falls++;
    *(DWORD*)(who + 0x18C) = who + 0x1860;
    *(float*)(who + 0x1870) = 0;
    *(DWORD*)(who + 0x1874) = 0;
    return 1;
}
static Moves FakeMoves() {
    m_sets = m_finds = m_jumps = m_climbs = m_changes = m_wrong = m_falls = m_limps = 0;
    m_no_jump = m_other_jump = m_refuse = m_no_getup = false;
    m_farthest = m_anchor = 0;
    m_jumper = m_who = m_faces = 0;
    memset(m_climbable, 0, sizeof m_climbable);
    for (int i = 0; i < 2; i++) {
        m_two[i] = (DWORD)m_climbable[i];
        for (int k = 0; k < 2; k++) {
            float* e = (float*)(m_climbable[i] + 0xF0 + 0x90 * k);
            e[0] = 40; e[1] = 5 + 5.0f * k; e[2] = 0;
            *(DWORD*)(m_climbable[i] + 0x100 + 0x90 * k) = m_two[i];
        }
    }
    Ladders(true);
    m_list_at = (DWORD)m_list;
    return {(DWORD)MoveSet, (DWORD)MoveFind, (DWORD)&MoveJump, (DWORD)&m_list_at, (DWORD)&MoveClean, (DWORD)MoveClimb, (DWORD)MoveChange, (DWORD)&MoveFall, (DWORD)MoveLimp, (DWORD)MoveNudge, (DWORD)MoveFace, 0};
}
// The made-up game's own part of a frame: a jump takes 1.2 s and goes 2 m up, a climb goes 1.2 m a second.
static void MoveFrame(DWORD who, float dt, float height) {
    float* p = (float*)(who + 0x1D0);
    if (m_jumper == who) {
        m_part += dt / 1.2f;
        float k = fminf(m_part, 1);
        for (int i = 0; i < 3; i++) p[i] = m_from[i] + (m_to[i] - m_from[i]) * k;
        p[1] += 8 * k * (1 - k);
        if (m_part >= 1) { m_jumper = 0; *(BYTE*)(who + 0x1A7C) = 0; }
    }
    if (*(DWORD*)(who + 0x18C) == who + 0x1860 && !m_no_getup && !*(DWORD*)(who + 0x1874) && (*(float*)(who + 0x1870) += dt) > 4.5f) *(DWORD*)(who + 0x18C) = who + 0x1A60;
    if (*(DWORD*)(who + 0x18C) == who + 0x16D0) {
        BYTE* c = (BYTE*)(who + 0x16D0);
        DWORD *does = (DWORD*)(c + 0x20), *next = (DWORD*)(c + 0x24);
        float* up = (float*)(c + 0x34);
        if (!(c[0x8A] & 4) && *does <= 5) *next = 3;                  // left alone, the game sends them up
        if (*does <= 5) *does = *next;
        if (*does == 3) *up += 1.2f * dt; else if (*does == 4) *up -= 1.2f * dt;
        if (*up >= height || *up <= 0) { *up = 0; *(DWORD*)(who + 0x18C) = who + 0x1A60; p[1] = *(float*)(m_ladder + 0x74) + (*does == 3 ? height : -m_anchor); *does = 0; return; }
        memcpy(p, m_ladder + 0x70, 12);
        p[1] += *up;
    }
}
