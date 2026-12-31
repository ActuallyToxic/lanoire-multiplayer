#pragma once
#include <windows.h>

struct TagGame {
    DWORD engine, tables[2], camera, screens, subtitles, links, fonts, scenes, language, joint, sign, width, draw;
    DWORD pause, ask;
    DWORD covers[32];
    int cover_count;
};
bool FindTag(DWORD slide, TagGame* g);
bool OnScreen(const float* view, const float* lens, const float* at, float* x, float* y);

struct Tag {
    void Begin(const TagGame* g);
    void Take(DWORD person, const wchar_t* name, bool seated, DWORD now, const float* colour = 0);
    void Draw(DWORD now);
    void Result();
    bool Up() const { return up; }
private:
    const TagGame* game;
    wchar_t given[40], name[40];
    int length;
    DWORD taken, person, engine, owner, font, looked, shown, last;
    float head[3], paint[3];
    bool have, up, told_up, told_font, joints;
    bool Face(DWORD now);
};

struct Lines {
    int light;
    wchar_t name[40], text[64], more[4][64];
    float colour[3];
};
struct Badge {
    void Begin(const TagGame* g);
    void Take(const Lines& lines, DWORD now);
    void Draw(DWORD now);
    bool Paused() const;
    bool Up() const { return up; }
private:
    const TagGame* game;
    Lines lines;
    struct Row { wchar_t from[64], kept[64]; int n; DWORD font, made; float wide; } rows[6];
    void Measure(Row* r, const wchar_t* from, DWORD now);
    DWORD taken, engine, owner, font, looked;
    bool up, told;
};
