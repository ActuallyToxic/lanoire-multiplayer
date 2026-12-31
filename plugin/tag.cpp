#include "tag.h"
#include "place.h"
#include "support.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

static const DWORD kDraw = 0x2CC, kSkeleton = 0x1668, kReady = 0x1EC, kState = 0xB0;
static const DWORD kFontLoaded = 0x79, kFont = 0x7C, kFontAlways = 0x78, kSpacing = 0x70, kSpacingJ = 0x74, kFontFile = 0x24;
static const int kHead = 61, kUnderHints = 999;

struct alignas(16) Words {
    DWORD hold[4];
    float colour[4], box_light[4], box[4];
    DWORD font;
    float x, y, w, h;
    int extra;
    BYTE listed, align, vertical, spare;
    const wchar_t* text;
    WORD length, room;
    float fade, scale, slant, more[4];
};
static_assert(sizeof(Words) == 0x80 && offsetof(Words, font) == 0x40 && offsetof(Words, listed) == 0x58 && offsetof(Words, text) == 0x5C && offsetof(Words, scale) == 0x68, "");

extern "C" void __cdecl TagJoint(DWORD fn, float* out, DWORD joint, DWORD person);
extern "C" float __cdecl TagWidth(DWORD fn, const wchar_t* from, const wchar_t* to, DWORD font);
__asm__(".intel_syntax noprefix\n"
        ".globl _TagJoint\n_TagJoint:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push dword ptr [ebp+20]\n mov eax, [ebp+12]\n mov edx, [ebp+16]\n call dword ptr [ebp+8]\n"
        "lea esp, [ebp-12]\n pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".globl _TagWidth\n_TagWidth:\n"
        "push ebp\n mov ebp, esp\n push ebx\n push esi\n push edi\n"
        "push dword ptr [ebp+20]\n push dword ptr [ebp+16]\n push dword ptr [ebp+12]\n call dword ptr [ebp+8]\n"
        "lea esp, [ebp-16]\n movss dword ptr [esp], xmm0\n fld dword ptr [esp]\n add esp, 4\n"
        "pop edi\n pop esi\n pop ebx\n pop ebp\n ret\n"
        ".att_syntax prefix\n");

static Tag* g_tag;
extern "C" __attribute__((force_align_arg_pointer)) void __cdecl DrawTag() {
    if (g_tag) g_tag->Draw(GetTickCount());
}

static BYTE Byte(DWORD at) { return (BYTE)Read(at); }
static bool Same(DWORD at, const BYTE* want, int n) { return !memcmp((const void*)at, want, n); }
static bool Names(DWORD at, BYTE a, BYTE b, DWORD what) {
    const BYTE want[2] = {a, b};
    return Same(at, want, 2) && Read(at + 2) == what;
}
static DWORD Linked(DWORD links, DWORD link) {
    link &= 0xFFFF;
    DWORD all = link == 0xFFFF ? 0 : Read(links), table = all ? Read(all + 8) : 0;
    return table ? Read(table + link * 8 + 4) : 0;
}

bool FindTag(DWORD slide, TagGame* g) {
    static const DWORD kCovers[] = {0x152691C, 0x1526758, 0x1526820, 0x1526880, 0x1526958, 0x152775C, 0x1527770, 0x1526824, 0x15268B8, 0x152779C, 0x1526964,
                                    0x1526884, 0x1526920, 0x1526978, 0x1526924, 0x1527774, 0x15277A8, 0x15267D4, 0x152776C, 0x1527768, 0x152777C, 0x1527788,
                                    0x1527764, 0x1527780, 0x1527784, 0x152670C, 0x152694C, 0x1526850, 0x15268D0, 0x1526A00, 0x1526B24};
    static const BYTE kSign[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x6A, 0xFF}, kText[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x6A, 0xFF};
    static const BYTE kWidth[] = {0x83, 0xEC, 0x30, 0x0F, 0x57, 0xC0, 0x53, 0x8B, 0x5C, 0x24, 0x38, 0x57, 0x33, 0xFF};
    static const BYTE kAsksJoint[] = {0x57, 0x8D, 0x44, 0x24, 0x14, 0xBA, 0x01, 0x00, 0x00, 0x00, 0xE8, 0x3F, 0x32, 0xEC, 0xFF};
    memset(g, 0, sizeof *g);
    g->engine = 0x15264E0 + slide;
    g->tables[0] = 0x124F7DC + slide;
    g->tables[1] = 0x124CC54 + slide;
    g->camera = 0x1526504 + slide;
    g->screens = 0x1526684 + slide;
    g->subtitles = 0x1526618 + slide;
    g->links = 0x15264D4 + slide;
    g->fonts = 0x1526830 + slide;
    g->scenes = 0x1526664 + slide;
    g->language = 0x13F12AC + slide;
    g->sign = 0xD4CF80 + slide;
    g->width = 0xD51680 + slide;
    g->draw = 0xD65E00 + slide;
    for (DWORD at : kCovers) g->covers[g->cover_count++] = at + slide;
    if (Same(0x543AF2 + slide, kAsksJoint, sizeof kAsksJoint)) g->joint = 0x406D40 + slide;
    return Same(g->sign, kSign, sizeof kSign) && Same(g->draw, kText, sizeof kText) && Same(g->width, kWidth, sizeof kWidth) &&
           Read(g->tables[0] + kDraw) == g->draw && Read(g->tables[1] + kDraw) == g->draw && Names(0xC6A743 + slide, 0x8B, 0x0D, g->engine) &&
           Names(0xDC2778 + slide, 0x8B, 0x35, g->camera) && Names(0xC6B0A1 + slide, 0x8B, 0x35, g->screens);
}

bool OnScreen(const float* v, const float* p, const float* at, float* x, float* y) {
    float eye[4], c[4];
    for (int k = 0; k < 4; k++) eye[k] = at[0] * v[k] + at[1] * v[4 + k] + at[2] * v[8 + k] + v[12 + k];
    for (int k = 0; k < 4; k++) c[k] = eye[0] * p[k] + eye[1] * p[4 + k] + eye[2] * p[8 + k] + eye[3] * p[12 + k];
    if (!(c[3] > 0.1f)) return false;
    *x = c[0] / c[3];
    *y = c[1] / c[3];
    return *x > -1 && *x < 1 && *y > -1 && *y < 1.2f;
}

void Tag::Begin(const TagGame* g) {
    memset(this, 0, sizeof *this);
    game = g;
    g_tag = this;
}

bool Tag::Sign() {
    DWORD now = Read(game->engine);
    if (!now || now == engine) return now != 0;
    DWORD table = Read(now);
    if (table != game->tables[0] && table != game->tables[1]) return false;
    ((void(__attribute__((thiscall))*)(DWORD, void(__cdecl*)(), DWORD))game->sign)(now, DrawTag, kUnderHints);
    engine = now;
    return true;
}

void Tag::Take(DWORD who, const wchar_t* text, bool seated, DWORD now) {
    have = false;
    if (!game || !who || !text || !*text || !Sign()) { person = 0; return; }
    if (wcsncmp(given, text, 39)) {
        wcsncpy(given, text, 39);
        wcscpy(name, given);
        length = (int)wcslen(name);
        font = owner = looked = 0;
    }
    const float* foot = Pos(who);
    alignas(16) float m[16] = {};
    DWORD bones = Read(who + kSkeleton);
    joints = false;
    if (game->joint && bones && (Byte(bones + kReady) & 8)) {
        TagJoint(game->joint, m, kHead, who);
        float a = m[12] - foot[0], b = m[13] - foot[1], c = m[14] - foot[2];
        joints = a * a + b * b + c * c < 9;
    }
    for (int k = 0; k < 3; k++) head[k] = joints ? m[12 + k] : foot[k];
    if (!joints) head[1] += seated ? 1.2f : 1.65f;
    head[1] += seated ? 0.75f : 0.42f;
    person = who;
    taken = now;
    have = isfinite(head[0]) && isfinite(head[1]) && isfinite(head[2]);
}

bool Tag::Hidden() const {
    for (int i = 0; i < game->cover_count; i++) {
        DWORD o = Read(game->covers[i]);
        if (o && Read(o + kState)) return true;
    }
    DWORD s = Read(game->scenes);
    return s && Linked(game->links, Read(s + 8));
}

static int Tall(DWORD font) {
    int n = (int)(Read(Read(font + 0x14)) & 0xFFFF);
    return n >= 4 && n <= 512 ? n : 0;
}
static bool Fits(DWORD font, const wchar_t* text) {
    DWORD map = Read(font + 0x1C), first = map ? Read(map) : 0, end = map ? Read(map + 4) : 0;
    if (!first || end <= first || (end - first) % 20 || end - first > 20 * 70000 || !Tall(font)) return false;
    for (; *text; text++) {
        if (*text == L' ') continue;
        DWORD low = 0, high = (end - first) / 20;
        while (low < high) {
            DWORD mid = (low + high) / 2, is = Read(first + 20 * mid);
            if (is < *text) low = mid + 1;
            else high = mid;
        }
        if (Read(first + 20 * low) != *text || low >= (end - first) / 20) return false;
    }
    return true;
}
static DWORD FontOf(DWORD owner) { return owner && Byte(owner + kFontLoaded) == 1 ? Read(owner + kFont) : 0; }

bool Tag::Face(DWORD now) {
    DWORD m = Read(game->screens), first = m ? Read(m + 0x28) : 0, end = m ? Read(m + 0x2C) : 0, f = Read(game->fonts), plain = f ? Read(f + 4) : 0;
    bool still = false;
    if (end - first > 4 * 256) end = first;
    for (DWORD a = first; owner && a < end; a += 4) still |= Read(a) == owner && FontOf(owner) == font;
    if (still) return true;
    if (looked && now - looked < 1000 && (!font || (!owner && font == plain))) return font != 0;
    looked = now ? now : 1;
    DWORD layer = Read(game->subtitles), label = layer ? Linked(game->links, Read(layer + 0xD0)) : 0, liked = label ? Linked(game->links, Read(label + 0xB4)) : 0;
    DWORD had = font;
    int best = 0;
    bool any = plain && Fits(plain, L"aenot");
    font = owner = 0;
    for (DWORD a = first; a < end; a += 4) {
        DWORD o = Read(a), is = FontOf(o);
        int score = 1 + (Byte(o + kFontAlways) == 1 ? 2 : 0) + (o == liked ? 4 : 0);
        if (is && is != plain && score > best && Fits(is, name)) { best = score; owner = o; font = is; }
        any |= is && Fits(is, L"aenot");
    }
    if (!font && plain && Fits(plain, name)) font = plain;
    if (font && font != had) {
        char file[80] = "the game's plain one";
        DWORD t = owner ? Read(owner + kFontFile) : 0, n = owner ? Read(owner + kFontFile + 4) & 0xFFFF : 0;
        if (owner) lstrcpynA(file, t && n && n < sizeof file ? (const char*)t : "no file name", sizeof file);
        Log("Name tag: font %s, %d high", file, Tall(font));
    } else if (!font && any) {
        int n = 0;
        for (const wchar_t* c = given; *c; c++)
            if ((*c >= L'a' && *c <= L'z') || (*c >= L'A' && *c <= L'Z') || (*c >= L'0' && *c <= L'9') || (*c == L' ' && n)) name[n++] = *c;
        name[n] = 0;
        if (!n) wcscpy(name, L"Friend");
        length = (int)wcslen(name);
    } else if (!font && !told_font) {
        told_font = true;
        Log("Name tag: no font with letters is loaded yet");
    }
    return font != 0;
}

void Tag::Draw(DWORD now) {
    bool was = up;
    up = false;
    if (!have || now - taken > 250 || !engine || Read(game->engine) != engine) return;
    if (Hidden() || !Face(now)) return;
    DWORD eye = Read(game->camera);
    float x, y;
    if (!eye || !Read(eye + 0xEC) || !OnScreen((const float*)(eye + 0x10), (const float*)(eye + 0x50), head, &x, &y)) return;
    float wide = (float)(int)Read(engine + 0x1D4), high = (float)(int)Read(engine + 0x1D8), all = (float)(int)Read(engine + 0x1A44);
    if (wide < 320 || high < 200 || wide > 20000 || high > 20000) return;
    float top = Byte(engine + 0xBA8) && all > high ? floorf((all - high) / 2) : 0;
    const float* from = (const float*)(eye + 0xC0);
    float far_ = sqrtf((from[0] - head[0]) * (from[0] - head[0]) + (from[1] - head[1]) * (from[1] - head[1]) + (from[2] - head[2]) * (from[2] - head[2]));
    float away = far_ < 10 ? 0 : far_ > 90 ? 1 : (far_ - 10) / 80, line = high * (0.028f - 0.008f * away);
    if (owner) *(DWORD*)(font + 0x28) = Read(owner + (Read(game->language) == 4 ? kSpacingJ : kSpacing));

    Words t = {};
    t.hold[0] = t.hold[1] = 0xFFFFFFFF;
    t.font = font;
    t.text = name;
    t.length = (WORD)length;
    t.room = (WORD)(length + 1);
    t.fade = 1;
    t.scale = line / Tall(font);
    t.w = wide;
    t.h = 2 * line;
    float size = TagWidth(game->width, name, name + length, font) * t.scale;
    if (!(size > 0 && size < wide)) return;
    float left = (x * 0.5f + 0.5f) * wide - size / 2, up_ = top + (0.5f - y * 0.5f) * high - line;
    if (up_ < top + 2) up_ = top + 2;
    auto draw = (void(__attribute__((thiscall))*)(DWORD, Words*))game->draw;
    float edge = line / 16 < 1 ? 1 : line / 16;
    t.colour[3] = 0.85f - 0.3f * away;
    t.x = left + edge;
    t.y = up_ + edge;
    draw(engine, &t);
    t.colour[0] = 1;
    t.colour[1] = 0.93f;
    t.colour[2] = 0.76f;
    t.colour[3] = 1 - 0.3f * away;
    t.x = left;
    t.y = up_;
    draw(engine, &t);
    up = true;
    if (was) shown += now - last;
    last = now;
    if (!told_up) {
        told_up = true;
        Log("Name tag: it is on the screen, %.0f m away, height from %s", far_, joints ? "the head" : "the feet");
    }
}

void Tag::Result() {
    if (game && told_up) Log("  the name tag was on the screen for %.0f s", shown / 1000.0);
    shown = 0;
    told_up = told_font = false;
}
