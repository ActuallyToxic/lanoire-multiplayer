#include "events.h"
#include "event_table.h"
#include "place.h"
#include "watch.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static const DWORD kFull = 32 << 20, kQuiet = 5000;
static const int kKeep = 5, kAgain = 128, kEachSecond = 400;

struct Again { DWORD hash, since; int more; char text[240]; };
struct Lock {
    CRITICAL_SECTION c;
    Lock() { InitializeCriticalSection(&c); }
};
static Lock g_lock;
struct Hold_ { Hold_() { EnterCriticalSection(&g_lock.c); } ~Hold_() { LeaveCriticalSection(&g_lock.c); } };
static HANDLE g_file = INVALID_HANDLE_VALUE;
static wchar_t g_folder[MAX_PATH], g_name[64];
static DWORD g_size, g_second, g_links;
static int g_lines, g_left_out;
static Again g_again[kAgain];

static void NameFor(int i, wchar_t* out) {
    if (i) swprintf(out, MAX_PATH, L"%ls%ls-%d.log", g_folder, g_name, i);
    else swprintf(out, MAX_PATH, L"%ls%ls.log", g_folder, g_name);
}
static bool Open() {
    wchar_t a[MAX_PATH], b[MAX_PATH];
    for (int i = kKeep - 1; i > 0; i--) {
        NameFor(i - 1, a);
        NameFor(i, b);
        MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING);
    }
    NameFor(0, a);
    g_file = CreateFileW(a, FILE_APPEND_DATA, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
    g_size = 0;
    return g_file != INVALID_HANDLE_VALUE;
}
bool OpenEvents(const wchar_t* folder, const wchar_t* name) {
    Hold_ h;
    if (wcslen(folder) + wcslen(name) > MAX_PATH - 20 || wcslen(name) > 60) return false;
    wcscpy(g_folder, folder);
    wcscpy(g_name, name);
    memset(g_again, 0, sizeof g_again);
    g_lines = g_left_out = 0;
    return Open();
}
void CloseEvents() {
    Hold_ h;
    if (g_file != INVALID_HANDLE_VALUE) CloseHandle(g_file);
    g_file = INVALID_HANDLE_VALUE;
}
static void Put(const char* text, const char* more) {
    if (g_file == INVALID_HANDLE_VALUE) return;
    char line[1024];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = snprintf(line, sizeof line - 2, "%02d:%02d:%02d.%03d %s%s", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, text, more ? more : "");
    if (n > (int)sizeof line - 3) n = sizeof line - 3;
    line[n++] = '\r';
    line[n++] = '\n';
    DWORD w;
    WriteFile(g_file, line, n, &w, 0);
    g_size += n;
    if (g_size > kFull) {
        CloseHandle(g_file);
        Open();
    }
}
static void Tell(Again& a, DWORD now) {
    char more[40];
    snprintf(more, sizeof more, "  (%d more times)", a.more);
    if (a.more) Put(a.text, more);
    a.since = now;
    a.more = 0;
}
void FlushEvents(DWORD now) {
    Hold_ h;
    for (Again& a : g_again)
        if (a.hash && now - a.since >= kQuiet) {
            if (a.more) Tell(a, now);
            else a.hash = 0;
        }
    if (now - g_second >= 1000) {
        char t[60];
        snprintf(t, sizeof t, "LOG    %d lines left out, too many at once", g_left_out);
        if (g_left_out) Put(t, 0);
        g_second = now;
        g_lines = g_left_out = 0;
    }
}
void EventLine(const char* text) {
    char t[600];
    snprintf(t, sizeof t, "MOD    %s", text);
    Hold_ h;
    Put(t, 0);
}
void Event(const char* more, const char* fmt, ...) {
    char text[700];
    va_list v;
    va_start(v, fmt);
    vsnprintf(text, sizeof text, fmt, v);
    va_end(v);
    DWORD hash = 2166136261u, now = GetTickCount();
    for (const char* c = text; *c; c++) hash = (hash ^ (BYTE)*c) * 16777619u;
    if (!hash) hash = 1;
    Hold_ h;
    Again* use = &g_again[0];
    for (Again& a : g_again) {
        if (a.hash == hash) {
            if (now - a.since < kQuiet) { a.more++; return; }
            use = &a;
            break;
        }
        if (use->hash && (!a.hash || now - a.since > now - use->since)) use = &a;
    }
    if (use->hash && use->more) Tell(*use, now);
    use->hash = hash;
    use->since = now;
    use->more = 0;
    lstrcpynA(use->text, text, sizeof use->text);
    if (g_lines >= kEachSecond) { g_left_out++; return; }
    g_lines++;
    Put(text, more);
}

void EventLinks(DWORD links) { g_links = links; }
DWORD EventLinked(DWORD link) {
    link &= 0xFFFF;
    DWORD m = link == 0xFFFF ? 0 : Read(g_links), table = m ? Read(m + 8) : 0;
    return table ? Read(table + link * 8 + 4) : 0;
}
static bool Text(DWORD at, char* out, int size) {
    char t[160] = "";
    SIZE_T n = 0;
    if (at < 0x10000) return false;
    if (!ReadProcessMemory(GetCurrentProcess(), (void*)at, t, sizeof t - 1, &n)) {
        DWORD room = 0x1000 - (at & 0xFFF);
        if (room >= sizeof t || !ReadProcessMemory(GetCurrentProcess(), (void*)at, t, room, &n)) return false;
    }
    int k = 0;
    while (t[k] >= 32 && t[k] < 127) k++;
    if (k < 2 || (t[k] && k < (int)sizeof t - 1)) return false;
    lstrcpynA(out, t, size);
    return true;
}
void ClassOf(DWORD object, char* out, int size) {
    char t[160];
    DWORD table = object ? Read(object) : 0, info = table ? Read(table - 4) : 0, type = info ? Read(info + 12) : 0;
    lstrcpynA(out, "?", size);
    if (!type || !Text(type + 8, t, sizeof t) || strncmp(t, ".?A", 3)) return;
    if (char* end = strstr(t + 4, "@@")) *end = 0;
    lstrcpynA(out, t + 4, size);
}
void What(DWORD object, char* out, int size) {
    char kind[60], name[120];
    ClassOf(object, kind, sizeof kind);
    if (!object) { lstrcpynA(out, "nothing", size); return; }
    if (!strcmp(kind, "ActorInstance")) object = Read(object + 0xC8);
    if (!strcmp(kind, "VehicleInstance") && Text(Read(Read(object + 0xB0) + 0xC), name, sizeof name)) { lstrcpynA(out, name, size); return; }
    if (object && kind[0] != '?' && Text(Read(object + 0xC), name, sizeof name)) lstrcpynA(out, name, size);
    else snprintf(out, size, "a %s", kind[0] == '?' ? "thing without a name" : kind);
}

static void Choice(const char* list, DWORD v, bool many, char* out, int size) {
    int n = 0;
    out[0] = 0;
    for (const char* c = list; *c;) {
        const char* end = strchr(c, '|');
        int len = end ? (int)(end - c) : (int)strlen(c), used = 0, given = 0;
        if (sscanf(c, "%d=%n", &given, &used) == 1 && used) { n = given; c += used; len -= used; }
        if (many ? n < 32 && (v >> n & 1) : (int)v == n) {
            int k = (int)strlen(out);
            snprintf(out + k, size - k, "%s%.*s", k ? "+" : "", len, c);
            if (!many) return;
        }
        n++;
        if (!end) break;
        c += len + 1;
    }
    if (!out[0]) snprintf(out, size, "%d", (int)v);
}
static void Fields(const EventKind& k, DWORD self, char* out, int size) {
    int n = 0;
    out[0] = 0;
    for (int i = 0; i < k.fields && n < size - 40; i++) {
        const EventField& f = kEventFields[k.first + i];
        DWORD at = self + f.at, v = Read(at);
        float x;
        char t[200] = "";
        memcpy(&x, &v, 4);
        if (f.type == 4) { if (v & 0xFF) n += snprintf(out + n, size - n, ", %s", f.name); }
        else {
            if (f.type == 40) What(EventLinked(v), t, sizeof t);
            else if (f.type == 30) What(v, t, sizeof t);
            else if (f.type == 3) snprintf(t, sizeof t, "%.4g", x);
            else if (f.type == 1 || f.type == 50) f.choices ? Choice(f.choices, v, f.type == 50, t, sizeof t) : (void)snprintf(t, sizeof t, "%d", (int)v);
            else if (f.type == 2) snprintf(t, sizeof t, "%d", (int)v);
            else if (f.type == 8) { if (!Text(v, t, sizeof t)) continue; }
            else if (f.type == 5 || f.type == 7) {
                DWORD p[3] = {Read(at + (f.type == 7 ? 48 : 0)), Read(at + (f.type == 7 ? 52 : 4)), Read(at + (f.type == 7 ? 56 : 8))};
                float q[3];
                memcpy(q, p, 12);
                snprintf(t, sizeof t, "%.1f %.1f %.1f", q[0], q[1], q[2]);
            } else continue;
            if (strcmp(t, "nothing")) n += snprintf(out + n, size - n, ", %s %s", f.name, t);
        }
        if (n > size - 1) n = size - 1;
    }
}

static const int kStubs = 512;
struct Hooked { DWORD real; WORD kind; BYTE what; };
static Hooked g_hooked[kStubs];
extern "C" {
extern BYTE EventStubs[];
__attribute__((force_align_arg_pointer)) DWORD __cdecl OnEvent(DWORD i, DWORD self, const DWORD* args) {
    const Hooked& h = g_hooked[i];
    const EventKind& k = kEventKinds[h.kind];
    DWORD error = GetLastError();
    char t[500];
    if (h.what == 0) {
        Fields(k, self, t, sizeof t);
        Event(0, "ACTION %s%s%s", k.name, t[0] ? ": " : "", t[0] ? t + 2 : "");
    } else {
        What(args[0], t, sizeof t);
        Event(0, "MIND   %s %s %s", t, h.what == 1 ? "begins" : "ends", k.name);
    }
    SetLastError(error);
    return h.real;
}
}
__asm__(".intel_syntax noprefix\n"
        ".globl _EventStubs\n_EventStubs:\n"
        ".set stub_i, 0\n"
        ".rept 512\n"
        ".byte 0x68\n .long stub_i\n"
        ".byte 0xE9\n .long EventStub_all - . - 4\n"
        ".set stub_i, stub_i + 1\n"
        ".endr\n"
        "EventStub_all:\n"
        "pushfd\n pushad\n cld\n"
        "lea edx, [esp+44]\n"
        "push edx\n push ecx\n push dword ptr [esp+44]\n"
        "call _OnEvent\n"
        "add esp, 12\n"
        "mov [esp+36], eax\n"
        "popad\n popfd\n ret\n"
        ".att_syntax prefix\n");

int HookEvents(DWORD slide) {
    HMODULE self = 0;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(kEventKinds[0].table + slide), &self);
    int n = 0;
    for (int k = 0; k < (int)(sizeof kEventKinds / sizeof *kEventKinds); k++) {
        DWORD table = kEventKinds[k].table + slide;
        char name[80];
        ClassOf((DWORD)&table, name, sizeof name);
        if (strcmp(name, kEventKinds[k].name)) continue;
        for (int w = kEventKinds[k].behaviour ? 1 : 0; w <= (kEventKinds[k].behaviour ? 2 : 0) && n < kStubs; w++) {
            void** slot = (void**)(table + (w == 0 ? 8 : w == 1 ? 0x24 : 0x28));
            HMODULE there = 0;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)*slot, &there);
            if (!there || there != self) continue;
            g_hooked[n] = {(DWORD)*slot, (WORD)k, (BYTE)w};
            if (SwapOne(slot, EventStubs + 10 * n)) n++;
        }
    }
    return n;
}
