#pragma once
#include <windows.h>

struct TagGame {
    DWORD engine, tables[2], camera, screens, subtitles, links, fonts, scenes, language, joint, sign, width, draw;
    DWORD covers[32];
    int cover_count;
};
bool FindTag(DWORD slide, TagGame* g);
bool OnScreen(const float* view, const float* lens, const float* at, float* x, float* y);

struct Tag {
    void Begin(const TagGame* g);
    void Take(DWORD person, const wchar_t* name, bool seated, DWORD now);
    void Draw(DWORD now);
    void Result();
    bool Up() const { return up; }
private:
    const TagGame* game;
    wchar_t given[40], name[40];
    int length;
    DWORD taken, person, engine, owner, font, looked, shown, last;
    float head[3];
    bool have, up, told_up, told_font, joints;
    bool Sign();
    bool Hidden() const;
    bool Face(DWORD now);
};
