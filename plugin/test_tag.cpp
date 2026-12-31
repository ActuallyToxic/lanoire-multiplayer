#include "tag.h"
#include "place.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include <string>
#include <vector>

static int bad;
static std::string lines;
static void Check(const char* what, bool good) { printf("%s %s\n", good ? "ok  " : "FAIL", what); bad += !good; }
void Log(const char* fmt, ...) {
    char t[600];
    va_list a;
    va_start(a, fmt);
    vsnprintf(t, sizeof t, fmt, a);
    va_end(a);
    lines += t;
    lines += '\n';
}
static bool Says(const char* t) { return lines.find(t) != std::string::npos; }
static bool Near(float a, float b, float by) { return fabsf(a - b) <= by; }

static BYTE* pool;
static DWORD used;
static DWORD New(int n) { DWORD a = ((DWORD)pool + 31 & ~31) + used; used += (n + 31) & ~31; return a; }
static DWORD& D(DWORD a) { return *(DWORD*)a; }
static WORD& W(DWORD a) { return *(WORD*)a; }
static BYTE& B(DWORD a) { return *(BYTE*)a; }
static float* F(DWORD a) { return (float*)a; }

struct Seen { float colour[4], box, tint[3], x, y, w, h, scale; DWORD font, spacing; std::wstring text; BYTE align, listed; bool on16; };
static std::vector<Seen> drawn;
static std::vector<std::pair<void(__cdecl*)(), DWORD>> signs;
static DWORD engine, engine_at, sign_engine, joint_asked;
static float joint_spot[3];

static void __attribute__((thiscall)) FakeSign(DWORD self, void(__cdecl* fn)(), DWORD order) { sign_engine = self; signs.push_back({fn, order}); }
static void __attribute__((thiscall)) FakeDraw(DWORD self, DWORD t) {
    Seen s = {};
    memcpy(s.colour, F(t + 0x10), 16);
    s.box = F(t + 0x3C)[0]; memcpy(s.tint, F(t + 0x30), 12); s.font = D(t + 0x40); s.x = F(t + 0x44)[0]; s.y = F(t + 0x48)[0]; s.w = F(t + 0x4C)[0]; s.h = F(t + 0x50)[0];
    s.listed = B(t + 0x58); s.align = B(t + 0x59); s.text.assign((const wchar_t*)D(t + 0x5C), W(t + 0x60)); s.scale = F(t + 0x68)[0];
    s.on16 = !(t & 15) && self == engine && D(t) == 0xFFFFFFFF && D(t + 4) == 0xFFFFFFFF && W(t + 0x62) == W(t + 0x60) + 1 && !D(t + 0x54) && !D(t + 0x6C);
    s.spacing = D(s.font + 0x28);
    drawn.push_back(s);
}
extern "C" {
void __cdecl DoJoint(float* out, DWORD joint, DWORD) {
    joint_asked = joint;
    memset(out, 0, 64);
    memcpy(out + 12, joint_spot, 12);
}
void FakeJoint(); void FakeWidth(); void RealTan(); DWORD __cdecl CallsTag(void(__cdecl* fn)());
extern const float kTen;
const float kTen = 10;
}
__asm__(".intel_syntax noprefix\n"
        ".globl _FakeJoint\n_FakeJoint:\n push dword ptr [esp+4]\n push edx\n push eax\n call _DoJoint\n add esp, 12\n mov ecx, 0x11\n mov edx, 0x22\n ret 4\n"
        ".globl _FakeWidth\n_FakeWidth:\n mov eax, [esp+8]\n sub eax, [esp+4]\n shr eax, 1\n cvtsi2ss xmm0, eax\n mulss xmm0, dword ptr [_kTen]\n ret 12\n"
        ".globl _RealTan\n_RealTan:\n fptan\n fstp st(0)\n ret\n"
        ".globl _CallsTag\n_CallsTag:\n push ebx\n push esi\n push edi\n push ebp\n mov ebx, 0x101\n mov esi, 0x202\n mov edi, 0x303\n mov ebp, 0x404\n"
        "call dword ptr [esp+20]\n xor eax, eax\n cmp ebx, 0x101\n jne 1f\n cmp esi, 0x202\n jne 1f\n cmp edi, 0x303\n jne 1f\n cmp ebp, 0x404\n jne 1f\n mov eax, 1\n"
        "1: pop ebp\n pop edi\n pop esi\n pop ebx\n ret\n.att_syntax prefix\n");

static DWORD links, camera, person, bones, manager, list, subtitles, label, scenes, language, plain, fonts;
static TagGame g;
static Tag tag;
static DWORD now_ = 1000;
static const wchar_t* who = L"Some Pal_9";

static WORD Link(DWORD object) {
    static WORD n = 5;
    D(links + 8 * ++n + 4) = object;
    return n;
}
static DWORD Font(const wchar_t* letters, int tall) {
    DWORD f = New(0x2C), map = New(8), at = New(20 * 300), line = New(8), info = New(0x20);
    int n = 0;
    for (int c = 1; c < 256; c++)
        if (wcschr(letters, (wchar_t)c)) { D(at + 20 * n) = c; W(at + 20 * n + 8) = 9; W(at + 20 * n + 10) = 20; W(at + 20 * n + 16) = (WORD)(5 + c % 7); n++; }
    D(map) = at; D(map + 4) = at + 20 * n;
    D(f + 0x1C) = map; D(f + 0x14) = line; W(line) = (WORD)tall; D(f + 0x10) = info; B(info + 0x14) = 1;
    return f;
}
static DWORD Owner(DWORD font, bool always, bool loaded, const char* file, int spacing) {
    DWORD o = New(0x80), t = New(80);
    strcpy((char*)t, file);
    D(o + 0x24) = t; W(o + 0x28) = (WORD)strlen(file);
    D(o + 0x70) = spacing; D(o + 0x74) = spacing + 50;
    B(o + 0x78) = always; B(o + 0x79) = loaded; D(o + 0x7C) = font;
    return o;
}
static const wchar_t kAll[] = L" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-.,%'\u00E9";
static DWORD icons, small_, sub_font;

static void Look(const float* from, float turn, float tilt, float fov, float aspect) {
    float fwd[3] = {sinf(turn) * cosf(tilt), sinf(tilt), cosf(turn) * cosf(tilt)}, side[3] = {cosf(turn), 0, -sinf(turn)};
    float up[3] = {fwd[1] * side[2] - fwd[2] * side[1], fwd[2] * side[0] - fwd[0] * side[2], fwd[0] * side[1] - fwd[1] * side[0]};
    float* v = F(camera + 0x10);
    for (int k = 0; k < 3; k++) { v[4 * k] = -side[k]; v[4 * k + 1] = up[k]; v[4 * k + 2] = -fwd[k]; v[4 * k + 3] = 0; }
    auto dot = [&](const float* a) { return a[0] * from[0] + a[1] * from[1] + a[2] * from[2]; };
    v[12] = dot(side); v[13] = -dot(up); v[14] = dot(fwd); v[15] = 1;
    memcpy(F(camera + 0x90), side, 12); memcpy(F(camera + 0xA0), up, 12); memcpy(F(camera + 0xB0), fwd, 12); memcpy(F(camera + 0xC0), from, 12);
    float t = 1 / tanf(fov / 2), n = 0.1f, f = 4000;
    float* p = F(camera + 0x50);
    memset(p, 0, 64);
    p[0] = t / aspect; p[5] = t; p[10] = (f + n) / (n - f); p[11] = -1; p[14] = 2 * f * n / (n - f);
    F(camera + 0xE0)[0] = fov * aspect; F(camera + 0xE4)[0] = aspect; F(camera + 0xE8)[0] = n; F(camera + 0xEC)[0] = f;
}
static void Screen(int w, int h) {
    D(engine + 0x1A40) = D(engine + 0x1D4) = w;
    D(engine + 0x1A44) = D(engine + 0x1D8) = h;
    B(engine + 0xBA8) = 0;
    if (h > w * 9 / 16 + 1) { B(engine + 0xBA8) = 1; D(engine + 0x1D8) = w * 9 / 16; }
}
static int Show(bool seated = false) {
    drawn.clear();
    now_ += 16;
    tag.Take(person, who, seated, now_);
    tag.Draw(now_);
    return (int)drawn.size();
}
static void Stand(float x, float y, float z) {
    float* p = F(person + 0x1D0);
    p[0] = x; p[1] = y; p[2] = z;
    joint_spot[0] = x; joint_spot[1] = y + 1.6f; joint_spot[2] = z;
}
static float Middle(const Seen& s) { return s.x + 10 * s.text.size() * s.scale / 2; }

static void World() {
    memset(&g, 0, sizeof g);
    links = New(8 * 400);
    DWORD wm = New(0x10), links_at = New(4);
    D(wm + 8) = links; D(links_at) = wm;
    engine = New(0x1B00); engine_at = New(4); D(engine_at) = engine;
    DWORD table = New(0x400), table2 = New(0x400);
    D(table + 0x2CC) = D(table2 + 0x2CC) = (DWORD)FakeDraw;
    D(engine) = table;
    camera = New(0x120); DWORD camera_at = New(4); D(camera_at) = camera;
    person = New(0x1E00); bones = New(0x200); D(person + 0x1668) = bones; B(bones + 0x1EC) = 8;
    icons = Font(L"!#$", 40); small_ = Font(kAll, 20); sub_font = Font(kAll, 32); plain = Font(kAll, 16);
    fonts = New(8); D(fonts + 4) = plain; DWORD fonts_at = New(4); D(fonts_at) = fonts;
    manager = New(0x80); list = New(64); DWORD manager_at = New(4); D(manager_at) = manager;
    DWORD o1 = Owner(icons, true, true, "out/fonts/icons.fnt", 1), o2 = Owner(small_, true, true, "out/fonts/small.fnt", 2), o3 = Owner(sub_font, true, true, "out/fonts/sub.fnt", 3);
    D(list) = o1; D(list + 4) = o2; D(list + 8) = o3;
    D(manager + 0x28) = list; D(manager + 0x2C) = list + 12;
    subtitles = New(0x100); label = New(0x100); DWORD subs_at = New(4); D(subs_at) = subtitles;
    W(subtitles + 0xD0) = Link(label); W(label + 0xB4) = Link(o3);
    scenes = New(0x10); W(scenes + 8) = 0xFFFF; DWORD scenes_at = New(4); D(scenes_at) = scenes;
    language = New(4);
    g.engine = engine_at; g.tables[0] = table; g.tables[1] = table2; g.camera = camera_at; g.screens = manager_at; g.subtitles = subs_at; g.links = links_at;
    g.fonts = fonts_at; g.scenes = scenes_at; g.language = language; g.joint = (DWORD)FakeJoint; g.sign = (DWORD)FakeSign; g.width = (DWORD)FakeWidth; g.draw = (DWORD)FakeDraw;
    for (int i = 0; i < 31; i++) g.covers[g.cover_count++] = New(4);
    g.pause = g.covers[3]; g.ask = g.covers[7];
    tag.Begin(&g);
}

static void TestTag() {
    signs.clear();
    World();
    Screen(1920, 1080);
    float eye[3] = {100, 12, 200};
    Look(eye, 0, 0, 1, 16 / 9.0f);
    Stand(100, 10, 210);
    const float paint[3] = {0.4f, 0.85f, 0.95f};
    drawn.clear(); now_ += 16; tag.Take(person, who, false, now_, paint); tag.Draw(now_);
    Check("the name in the colour that was picked, its shadow black", drawn.size() == 2 && !memcmp(drawn[1].colour, paint, 12) && !drawn[0].colour[0] && !drawn[0].colour[2]);
    int n = Show();
    Check("the name is drawn, with a shadow under it", n == 2 && drawn[0].text == who && drawn[1].text == who && drawn[0].colour[0] == 0 && drawn[1].colour[0] == 1);
    Check("signed up once, just under the hints", signs.size() == 1 && signs[0].second == 999 && sign_engine == engine);
    if (n != 2) { printf("%s", lines.c_str()); return; }
    Seen s = drawn[1];
    Check("in the middle when the friend is straight ahead", Near(Middle(s), 960, 0.6f));
    float t = 1 / tanf(0.5f), y = 540 - (10 + 1.6f + 0.42f - 12) / 10 * t * 540;
    Check("the bottom of the name is just above the head", Near(s.y + s.scale * 32, y, 0.6f) && joint_asked == 61);
    Check("the text is made the way the game wants it", s.on16 && drawn[0].on16 && !s.box && !s.align && !s.listed && s.w == 1920 && s.h > 32 * s.scale);
    Check("letters 30 dots high up close on a 1080 screen", Near(s.scale * 32, 30.2f, 0.2f));
    Check("the subtitles' font, with its own spacing", s.font == sub_font && s.spacing == 3);
    D(language) = 4; Show();
    Check("Japanese has its own spacing", drawn.size() == 2 && drawn[1].spacing == 53);
    D(language) = 0;

    Stand(100 - 3, 10, 210); Show();
    Check("a friend to the right is on the right", drawn.size() == 2 && Middle(drawn[1]) > 1100);
    Stand(100 + 3, 10, 210); Show();
    Check("a friend to the left is on the left", drawn.size() == 2 && Middle(drawn[1]) < 820);
    Stand(100, 14, 210); Show();
    Check("a friend higher up is higher on the screen", drawn.size() == 2 && drawn[1].y < s.y - 100);
    Stand(100, 10, 190); Check("nothing for a friend behind you", !Show());
    Stand(100 - 60, 10, 210); Check("nothing for a friend out of the picture", !Show());
    Stand(100, 10, 290); Show();
    Check("a bit smaller and fainter far away, but there", drawn.size() == 2 && drawn[1].scale * 32 < 23 && drawn[1].scale * 32 > 20 && drawn[1].colour[3] > 0.65f && drawn[1].colour[3] < 1);
    Stand(100, 10, 1000); Check("still there at 800 m", Show() == 2);

    srand(5);
    bool all = true;
    int seen = 0, hidden = 0;
    static const int kSizes[][2] = {{1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {1280, 1024}, {1024, 768}, {3840, 2160}};
    for (int i = 0; i < 20000; i++) {
        auto r = [](float a, float b) { return a + (b - a) * rand() / RAND_MAX; };
        const int* z = kSizes[i % 7];
        Screen(z[0], z[1]);
        float wide = (float)z[0], high = (float)D(engine + 0x1D8), top = (float)((z[1] - (int)high) / 2), from[3] = {r(-900, 900), r(0, 60), r(-900, 900)}, turn = r(-3.1f, 3.1f), tilt = r(-1.2f, 1.2f), fov = r(0.5f, 1.4f);
        Look(from, turn, tilt, fov, wide / high);
        Stand(from[0] + r(-60, 60), from[1] + r(-20, 20), from[2] + r(-60, 60));
        float h[3] = {joint_spot[0] - from[0], joint_spot[1] + 0.42f - from[1], joint_spot[2] - from[2]};
        const float *side = F(camera + 0x90), *up = F(camera + 0xA0), *fwd = F(camera + 0xB0);
        auto dot = [&](const float* a) { return a[0] * h[0] + a[1] * h[1] + a[2] * h[2]; };
        float deep = dot(fwd), k = high / 2 / tanf(fov / 2), px = wide / 2 - dot(side) / deep * k, py = top + high / 2 - dot(up) / deep * k;
        bool in = deep > 0.2f && px > 1 && px < wide - 1 && py > top + 1 && py < top + high - 1, out = deep < 0 || px < -1 || px > wide + 1 || py > top + high + 1;
        int d = Show();
        if (in) {
            seen++;
            float line = d == 2 ? drawn[1].scale * 32 : 0, want = py - line < top + 2 ? top + 2 : py - line;
            if (d != 2 || !Near(Middle(drawn[1]), px, 0.02f + 0.0004f * wide) || !Near(drawn[1].y, want, 0.02f + 0.0004f * high)) all = false;
        }
        if (out) { hidden++; if (d) all = false; }
    }
    printf("     %d places in the picture and %d outside it, on 7 screen sizes\n", seen, hidden);
    Check("right above the head from everywhere, on every screen", all && seen > 2000 && hidden > 5000);

    Screen(1920, 1080);
    Look(eye, 0, 0, 1, 16 / 9.0f);
    Stand(100, 10, 210);
    float with = (Show(), drawn[1].y), car = (Show(true), drawn[1].y);
    Check("higher in a car, above the roof", car < with - 15);
    B(bones + 0x1EC) = 0; Show();
    Check("without the skeleton it takes the height of a person", drawn.size() == 2 && Near(drawn[1].y, with, 6));
    B(bones + 0x1EC) = 8; joint_spot[1] = 900; Show();
    Check("a head far from the body is not believed", drawn.size() == 2 && Near(drawn[1].y, with, 6));
    joint_spot[1] = NAN; Show();
    Check("nor one that is no number", drawn.size() == 2 && Near(drawn[1].y, with, 6));
    Stand(100, 10, 210);

    int covered = 0;
    DWORD box = New(0x100);
    for (int i = 0; i < g.cover_count; i++) {
        D(g.covers[i]) = box;
        D(box + 0xB0) = 0; bool shut = Show() == 2;
        D(box + 0xB0) = 2; bool open = Show() == 0;
        covered += shut && open;
        D(g.covers[i]) = 0;
    }
    Check("gone while any menu is open, back when it shuts", covered == g.cover_count && Show() == 2);
    W(scenes + 8) = Link(box); bool quiet = !Show(); W(scenes + 8) = 0xFFFF;
    Check("gone during a cutscene", quiet && Show() == 2);
    drawn.clear(); tag.Take(0, who, false, now_ += 16); tag.Draw(now_);
    Check("gone when the friend is not there", drawn.empty());
    drawn.clear(); tag.Take(person, who, false, now_ += 16); tag.Draw(now_ + 300);
    Check("gone when the game stopped telling where he is", drawn.empty());
    D(engine_at) = 0; bool none = !Show(); D(engine_at) = engine;
    Check("no picture engine, nothing happens", none && Show() == 2 && signs.size() == 1);
    DWORD second = New(0x1B00), first = engine;
    memcpy((void*)second, (void*)engine, 0x1B00);
    D(second) = g.tables[1]; engine = second; D(engine_at) = second;
    bool again = Show() == 2 && signs.size() == 2 && sign_engine == second;
    D(engine) = 0x1234; tag.Take(0, 0, false, now_);
    DWORD third = New(0x1B00); memcpy((void*)third, (void*)first, 0x1B00); D(third) = links; engine = third; D(engine_at) = third;
    Check("a new picture engine gets its own sign-up, a strange one gets none", again && !Show() && signs.size() == 2);
    engine = first; D(engine_at) = first; Show();
    D(g.camera) = 0; bool blind = !Show(); D(g.camera) = camera;
    Check("no camera, nothing happens", blind && Show() == 2);

    B(D(list + 8) + 0x79) = 0;
    Check("its font is unloaded: another one with letters at once", Show() == 2 && drawn[1].font == small_ && drawn[1].spacing == 2);
    B(D(list + 8) + 0x79) = 1; now_ += 5000;
    Check("and it stays with that one", Show() == 2 && drawn[1].font == small_);
    D(manager + 0x2C) = list + 4;
    Check("a font that is gone from the list is not touched, the plain one is there", Show() == 2 && drawn[1].font == plain && drawn[1].spacing == 0);
    now_ += 1100; D(manager + 0x2C) = list + 12;
    Check("a better one is taken when it comes", Show() == 2 && drawn[1].font == sub_font);
    D(manager + 0x2C) = list + 4; D(fonts + 4) = 0;
    Check("only icons loaded: no name instead of signs", !Show() && Show() == 0 && Says("no font with letters is loaded yet"));
    D(manager + 0x2C) = list + 12; D(fonts + 4) = plain; now_ += 1100;
    Check("and it comes back", Show() == 2);
    who = L"Caf\u00E9 Pal"; Check("a letter with an accent", Show() == 2 && drawn[1].text == who);
    who = L"\u00D8rn"; Show(); now_ += 1100; Check("a letter no font has is left out", Show() == 2 && drawn[1].text == L"rn");
    who = L"\u00D8\u00D8"; Show(); now_ += 1100; Check("no letter left: Friend", Show() == 2 && drawn[1].text == L"Friend");
    who = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ012345678901234567890123"; Check("a very long name is cut", Show() == 2 && drawn[1].text.size() == 39);
    who = L"Some Pal_9"; Show();
    drawn.clear(); now_ = GetTickCount(); tag.Take(person, who, false, now_);
    Check("called the way the game calls it, nothing is lost", CallsTag(signs[0].first) == 1 && drawn.size() == 2);
    tag.Result();
    Check("the log says it was there and never the name", Says("it is on the screen, 10 m away, height from the head") && Says("font out/fonts/sub.fnt, 32 high") && Says("the name tag was on the screen for") && !Says("Pal") && !Says("Friend"));
    LARGE_INTEGER a, b, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 2000; i++) Show();
    QueryPerformanceCounter(&b);
    double ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart / 2000;
    printf("     one picture costs %.3f ms\n", ms);
    Check("it costs under 0.3 ms a picture", ms < 0.3);
}

static Badge badge;
static Lines say;
static int ShowBox(DWORD late = 0) {
    drawn.clear();
    now_ += 16;
    badge.Take(say, now_);
    badge.Draw(now_ + late);
    return (int)drawn.size();
}
static float Right(const Seen& s) { return s.box ? s.x + s.w : s.x + 10 * s.text.size() * s.scale; }
static bool Inside() {
    const Seen& b = drawn[0];
    bool good = b.box > 0 && b.on16;
    for (size_t i = 1; i < drawn.size(); i++) {
        const Seen& s = drawn[i];
        float low = s.box ? s.y + s.h : s.y + 32 * s.scale;
        good &= s.on16 && s.x > b.x && s.y >= b.y && Right(s) < b.x + b.w && low < b.y + b.h;
        if (i > 1 && s.y == drawn[i - 1].y && !drawn[i - 1].box) good &= s.x > Right(drawn[i - 1]);
    }
    return good;
}
static void TestBox() {
    World();
    size_t before = signs.size();
    Screen(1920, 1080);
    badge.Begin(&g);
    say = {};
    Check("BOX: nothing to say, nothing drawn", !ShowBox());
    say.light = 2; wcscpy(say.name, L"Some Pal_9"); wcscpy(say.text, L"42 ms"); say.colour[0] = 0.5f; say.colour[1] = 0.76f; say.colour[2] = 1;
    wcscpy(say.more[0], L"Connected for 5 min"); wcscpy(say.more[1], L"42 ms, 0.1% lost");
    int n = ShowBox();
    Check("a dark box, a light, the name and the time", n == 4 && drawn[0].box > 0.3f && drawn[0].box < 0.6f && !drawn[0].tint[0] && drawn[1].box > 0.9f && drawn[2].text == say.name && drawn[3].text == L"42 ms");
    if (n != 4) { printf("     %d drawn\n%s", n, lines.c_str()); return; }
    Check("signed up once, over the menus", signs.size() == before + 1 && signs.back().second == 1001);
    Check("green light, the name in the friend's colour", drawn[1].tint[1] > 0.8f && drawn[1].tint[0] < 0.4f && drawn[2].colour[0] == 0.5f && drawn[2].colour[2] == 1);
    Check("everything is inside the box and nothing overlaps", Inside());
    Seen b = drawn[0];
    printf("     %.0f by %.0f dots at %.0f, %.0f on 1920 by 1080, letters %.0f high\n", b.w, b.h, b.x, b.y, 32 * drawn[2].scale);
    Check("small: under a half percent of the picture, in the top right corner", b.w * b.h < 0.005f * 1920 * 1080 && b.x + b.w > 1880 && b.x + b.w < 1920 && b.y > 10 && b.y < 40);
    say.light = 4; ShowBox(); bool red = drawn[1].tint[0] > 0.8f && drawn[1].tint[1] < 0.4f;
    say.light = 3; ShowBox(); bool yellow = drawn[1].tint[0] > 0.8f && drawn[1].tint[1] > 0.6f && drawn[1].tint[2] < 0.4f;
    Check("yellow and red too", red && yellow);
    say.light = 9; bool odd = !ShowBox(); say.light = 2;
    Check("a light that does not exist: nothing", odd);
    bool fits = true, corner = true;
    static const int kSizes[][2] = {{640, 480}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3440, 1440}, {1280, 1024}, {1024, 768}, {3840, 2160}};
    for (auto& z : kSizes) for (int paused = 0; paused < 2; paused++) {
        Screen(z[0], z[1]);
        DWORD menu = New(0x100); D(menu + 0xB0) = 2; D(g.pause) = paused ? menu : 0;
        int k = ShowBox();
        float top = (float)((z[1] - (int)D(engine + 0x1D8)) / 2);
        fits &= k == (paused ? 6 : 4) && Inside();
        corner &= k && drawn[0].x >= 0 && drawn[0].x + drawn[0].w <= z[0] && drawn[0].y >= top;
        D(g.pause) = 0;
    }
    Check("on 8 screen sizes, in the game and in the pause menu with more lines", fits && corner);
    Screen(1920, 1080);
    int covered = 0, others = 0;
    DWORD box = New(0x100);
    for (int i = 0; i < g.cover_count; i++) {
        if (g.covers[i] == g.pause || g.covers[i] == g.ask) continue;
        others++;
        D(g.covers[i]) = box; D(box + 0xB0) = 2; bool gone = !ShowBox(); D(g.covers[i]) = 0; covered += gone;
    }
    Check("gone while any other menu is open", covered == others && others == 29 && ShowBox() == 4);
    D(box + 0xB0) = 2; D(g.pause) = box; bool in_pause = badge.Paused() && ShowBox() == 6; D(g.ask) = box; bool asked = ShowBox() == 6; D(g.pause) = D(g.ask) = 0;
    Check("there in the pause menu and beside its question", in_pause && asked && !badge.Paused());
    W(scenes + 8) = Link(box); bool quiet = !ShowBox(); W(scenes + 8) = 0xFFFF;
    Check("gone during a cutscene", quiet && ShowBox() == 4);
    Check("gone when the game stopped telling", !ShowBox(1500));
    D(engine_at) = 0; bool none = !ShowBox(); D(engine_at) = engine;
    Check("no picture engine, nothing happens", none && ShowBox() == 4);
    wcscpy(say.name, L"\u00D8rn\u00D8"); ShowBox();
    Check("letters the font does not have are left out", drawn.size() == 4 && drawn[2].text == L"rn" && Inside());
    say.name[0] = 0; wcscpy(say.text, L"Open, waiting for a friend");
    Check("without a name: only the text", ShowBox() == 3 && drawn[2].text == say.text && Inside());
    wcscpy(say.name, L"ABCDEFGHIJKLMNOPQRSTUVWXYZ012345"); wcscpy(say.text, L"no answer 12345 s"); ShowBox();
    Check("the longest name still fits", drawn.size() == 4 && Inside() && drawn[0].x > 1920 / 2);
    DWORD fonts_end = D(manager + 0x2C); D(manager + 0x2C) = D(manager + 0x28) + 4; D(fonts + 4) = 0;
    Check("only icons loaded: no box", !ShowBox());
    D(manager + 0x2C) = fonts_end; D(fonts + 4) = plain; now_ += 1100;
    Check("and it comes back", ShowBox() == 4);
    drawn.clear(); now_ = GetTickCount(); badge.Take(say, now_);
    Check("called the way the game calls it, nothing is lost", CallsTag(signs.back().first) == 1 && drawn.size() == 4);
    Check("the log says it once, without the name", Says("Status box: it is on the screen") && lines.find("Status box") == lines.rfind("Status box") && !Says("Pal") && !Says("ABCDEF"));
    LARGE_INTEGER a, e, f;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    for (int i = 0; i < 2000; i++) ShowBox();
    QueryPerformanceCounter(&e);
    double ms = (e.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart / 2000;
    printf("     one box costs %.3f ms\n", ms);
    Check("it costs under 0.3 ms a picture", ms < 0.3);
}

static float Real(DWORD fn, const wchar_t* t, DWORD font) {
    float out;
    const wchar_t* end = t + wcslen(t);
    __asm__ volatile("pushl %[f]\n\tpushl %[e]\n\tpushl %[t]\n\tcall *%[fn]\n\tmovd %%xmm0, %%eax" : "=a"(*(DWORD*)&out) : [f] "S"(font), [e] "D"(end), [t] "c"(t), [fn] "a"(fn) : "edx", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7");
    return out;
}
static void TestReal(const wchar_t* exe) {
    HMODULE m = LoadLibraryExW(exe, 0, DONT_RESOLVE_DLL_REFERENCES);
    Check("the game's file is mapped", m != 0);
    if (!m) return;
    DWORD slide = (DWORD)m - 0x400000;
    TagGame r;
    Check("everything is found in the real game", FindTag(slide, &r) && r.joint == 0x406D40 + slide && r.cover_count == 31);
    int known = 0;
    for (int i = 0; i < r.cover_count; i++) known += r.covers[i] == r.pause || r.covers[i] == r.ask;
    Check("the pause menu and its question are two of the covers", known == 2);
    Check("not found with one byte moved", !FindTag(slide + 1, &r));
    FindTag(slide, &r);

    DWORD font = Font(kAll, 32);
    D(font) = D(font + 4) = 0;
    D(font + 0x28) = 2;
    float want = 0;
    for (const wchar_t* c = who; *c; c++) want += 5 + *c % 7 + 2 + 2;
    float got = Real(r.width, who, font);
    printf("     the game's own code: the name is %.0f wide, by hand %.0f\n", got, want);
    Check("the game's own width code runs on our font and agrees", got == want);
    TagGame mixed = g;
    mixed.width = r.width;
    D(D(list + 8) + 0x7C) = font; D(D(list + 8) + 0x70) = 2;
    tag.Begin(&mixed);
    engine = D(engine_at);
    Stand(100, 10, 210);
    now_ += 2000;
    Show();
    Check("in the middle with the game's own width code", drawn.size() == 2 && drawn[1].font == font && Near(drawn[1].x + want * drawn[1].scale / 2, 960, 0.6f));

    DWORD old;
    void** tangent = (void**)(0x10BD1C0 + slide);
    VirtualProtect(tangent, 4, PAGE_READWRITE, &old);
    *tangent = (void*)RealTan;
    bool lens = true;
    for (int i = 0; i < 200; i++) {
        float eye[3] = {i * 3.0f, 5, i * -2.0f}, fov = 0.5f + i * 0.004f, ours[16];
        Look(eye, 0.1f, 0.05f, fov, 16 / 9.0f);
        memcpy(ours, F(camera + 0x50), 64);
        memset(F(camera + 0x50), 0, 64);
        F(camera + 0x104)[0] = 1;
        B(camera + 0xF0) = B(camera + 0xF8) = 0;
        __asm__ volatile("call *%%eax" : : "a"(0xD4E320 + slide), "S"(camera) : "ecx", "edx", "edi", "memory", "cc", "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7", "st", "st(1)", "st(2)", "st(3)");
        const float* p = F(camera + 0x50);
        if (i == 50) printf("     the game's lens: %.3f %.3f, %.3f %.3f %.3f, ours %.3f %.3f\n", p[0], p[5], p[10], p[11], p[14], ours[0], ours[5]);
        for (int k = 0; k < 16; k++) lens &= Near(p[k], ours[k], 0.0002f);
    }
    Check("the game's own lens code gives the very same lens as in this test", lens);
}

int wmain(int n, wchar_t** a) {
    pool = (BYTE*)VirtualAlloc(0, 4 << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    TestBox();
    lines.clear();
    TestTag();
    if (n > 1) TestReal(a[1]);
    else printf("     give the path of LANoire.exe for the rest\n");
    printf("%d failed\n", bad);
    return bad;
}
