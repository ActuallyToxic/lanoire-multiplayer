#include "notes.h"
#include <initializer_list>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>

static std::string g_log;
static void Log(const char* fmt, ...) {
    char line[400];
    va_list a;
    va_start(a, fmt);
    vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    g_log += line;
    g_log += "\n";
}
static int bad;
static void Check(const char* n, bool ok) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }
static bool Says(const char* t) { return g_log.find(t) != std::string::npos; }

static const int kEntries = 7;
static BYTE entry[kEntries][0x80], list_body[0x80], group_body[0x40], case_body[0x120], other_case[0x120];
static DWORD table[64], weak[8], cases[0x20], children[8], inner[4];
static WORD clue_links[8], objective_links[8];
static DWORD weak_ptr, stream_ptr, case_ptr, notebook = 0x1234, notebook_ptr, popup_ptr;
static DWORD stream_vt[16], list_vt[8], group_vt[4], clue_vt[4], objective_vt[4];
static int refreshes, popups, adds;
static bool full, forgets, wrong_shape;
static DWORD last_notebook, last_popup[8];
static const char* const names[kEntries] = {"clue_shoe", "clue_wallet", "clue_glasses", "objective_scene", "objective_hotel", "clue_asks", "place"};

struct S { DWORD vt, a; BYTE* data; DWORD size, at, b; };
static DWORD __attribute__((thiscall)) StreamRead(S* s, void* to, DWORD n) {
    if (s->at > s->size) return 0;
    DWORD k = s->size - s->at < n ? s->size - s->at : n;
    memcpy(to, s->data + s->at, k);
    s->at = k == n ? s->at + k : s->size + 1;
    return k;
}
static DWORD __attribute__((thiscall)) StreamWrite(S* s, const void* from, DWORD n) {
    memcpy(s->data + s->at, from, n);
    s->at += n;
    return n;
}
typedef DWORD(__attribute__((thiscall)) * StreamFn)(DWORD, void*, DWORD);
static void Move(int method, void* p, DWORD n) { ((StreamFn)(*(DWORD**)stream_ptr)[method])(stream_ptr, p, n); }

static DWORD& Count(bool clue) { return *(DWORD*)(list_body + (clue ? 0x40 : 0x70)); }
static WORD* Links(bool clue) { return clue ? clue_links : objective_links; }
static int Added(bool clue) { return (int)(Count(clue) - (DWORD)Links(clue)) / 2; }

static void Everything(int method) {
    for (bool clue : {true, false}) {
        DWORD n = Added(clue);
        Move(method, &n, 4);
        Count(clue) = (DWORD)(Links(clue) + n);
        for (DWORD i = 0; i < n; i++) Move(method, &Links(clue)[i], 2);
    }
    DWORD shape = wrong_shape && method == 1 ? 99 : 7, got = shape;
    Move(method, &got, 4);
    if (got != shape) {
        S* s = (S*)stream_ptr;
        s->at = s->size;
        return;
    }
    for (int i = 0; i < kEntries; i++) {
        if (forgets && method == 1 && i == 1) {
            BYTE skip[10];
            Move(method, skip, 10);
            continue;
        }
        Move(method, entry[i] + 0x50, 1);
        Move(method, entry[i] + 0x51, 1);
        Move(method, entry[i] + 0x54, 4);
        Move(method, entry[i] + 0x58, 4);
    }
}
static void __attribute__((thiscall)) ListSave(DWORD) { Everything(2); }
static void __attribute__((thiscall)) ListLoad(DWORD) { Everything(1); }

static int __attribute__((thiscall)) FakeAdd(DWORD e, DWORD conceal, DWORD conceal_question, DWORD expired) {
    adds++;
    if (conceal != 1 || conceal_question != 1 || expired) return 0;
    bool clue = *(DWORD*)e == (DWORD)clue_vt;
    if (full) return 0;
    int i = (int)(e - (DWORD)entry) / (int)sizeof entry[0];
    *(BYTE*)(e + 0x51) = (BYTE)Added(clue);
    Links(clue)[Added(clue)] = (WORD)(10 + i);
    Count(clue) += 2;
    return 0;
}
extern "C" void __cdecl RefreshC(DWORD book, DWORD zero) {
    refreshes++;
    last_notebook = zero ? 0 : book;
}
__attribute__((naked)) static void FakeRefresh() {
    __asm__("pushl 4(%esp)\n pushl %esi\n call _RefreshC\n addl $8, %esp\n xorl %eax, %eax\n xorl %ecx, %ecx\n xorl %edx, %edx\n ret $4");
}
static void __stdcall FakePopup(DWORD ui, DWORD e, DWORD flag) {
    if (ui == 0x77 && !flag && popups < 8) last_popup[popups++] = e;
}

static void Fresh() {
    g_log.clear();
    refreshes = popups = adds = 0;
    full = forgets = wrong_shape = false;
    stream_ptr = 0;
    memset(entry, 0, sizeof entry);
    memset(case_body, 0, sizeof case_body);
    memset(table, 0, sizeof table);
    const DWORD vt[kEntries] = {(DWORD)clue_vt, (DWORD)clue_vt, (DWORD)clue_vt, (DWORD)objective_vt, (DWORD)objective_vt, (DWORD)clue_vt, 0x5555};
    for (int i = 0; i < kEntries; i++) {
        *(DWORD*)entry[i] = vt[i];
        *(DWORD*)(entry[i] + 0xC) = (DWORD)names[i];
        *(WORD*)(entry[i] + 0x4C) = 1;
        entry[i][0x51] = 0xFF;
        *(DWORD*)(entry[i] + 0x54) = 1000 + i;
        table[(10 + i) * 2 + 1] = (DWORD)entry[i];
    }
    *(DWORD*)(entry[5] + 0x3C) = 0x1000;
    *(DWORD*)(entry[5] + 0x40) = 0x100C;
    entry[0][0x51] = 0;
    clue_links[0] = 10;
    *(DWORD*)list_body = (DWORD)list_vt;
    *(DWORD*)group_body = (DWORD)group_vt;
    children[0] = (DWORD)entry[5];
    children[1] = (DWORD)entry[0];
    children[2] = (DWORD)group_body;
    children[3] = (DWORD)entry[6];
    inner[0] = (DWORD)entry[1];
    inner[1] = (DWORD)entry[2];
    inner[2] = (DWORD)entry[3];
    inner[3] = (DWORD)entry[4];
    *(DWORD*)(list_body + 0x24) = (DWORD)children;
    *(DWORD*)(list_body + 0x28) = (DWORD)(children + 4);
    *(DWORD*)(group_body + 0x24) = (DWORD)inner;
    *(DWORD*)(group_body + 0x28) = (DWORD)(inner + 4);
    Count(true) = (DWORD)(clue_links + 1);
    Count(false) = (DWORD)objective_links;
    *(DWORD*)(case_body + 0xC) = (DWORD) "TheTestCase";
    *(WORD*)(case_body + 0x100) = 2;
    *(WORD*)(other_case + 0x100) = 0xFFFF;
    table[1 * 2 + 1] = (DWORD)case_body;
    table[2 * 2 + 1] = (DWORD)list_body;
    table[3 * 2 + 1] = (DWORD)other_case;
    weak[2] = (DWORD)table;
    weak_ptr = (DWORD)weak;
    *(WORD*)((BYTE*)cases + 0x5C) = 1;
    case_ptr = (DWORD)cases;
    notebook_ptr = notebook;
    popup_ptr = 0x77;
}

int main() {
    stream_vt[1] = (DWORD)StreamRead;
    stream_vt[2] = (DWORD)StreamWrite;
    list_vt[4] = (DWORD)ListSave;
    list_vt[5] = (DWORD)ListLoad;
    Notes n = {{(DWORD)&weak_ptr, (DWORD)&stream_ptr, (DWORD)stream_vt}, (DWORD)&case_ptr, (DWORD)&notebook_ptr, (DWORD)&popup_ptr,
               (DWORD)list_vt, (DWORD)group_vt, (DWORD)clue_vt, (DWORD)objective_vt, (DWORD)FakeAdd, (DWORD)FakeRefresh, (DWORD)FakePopup};
    static BYTE before[sizeof entry];

    Fresh();
    memcpy(before, entry, sizeof entry);
    Check("first press runs", !PressNotes(n, 1, Log) && NotesShown());
    Check("the clue and objective are there, numbered as the host has them", entry[1][0x51] == 1 && entry[3][0x51] == 0);
    Check("both lists hold them", Added(true) == 2 && clue_links[1] == 11 && Added(false) == 1 && objective_links[0] == 13);
    Check("a clue that adds questions is not picked", entry[5][0x51] == 0xFF);
    Check("one refresh of the notebook, two pop-ups", refreshes == 1 && last_notebook == notebook && popups == 2 &&
          last_popup[0] == (DWORD)entry[1] && last_popup[1] == (DWORD)entry[3]);
    Check("stream is free", !stream_ptr);
    Check("second press puts it back", !PressNotes(n, 1, Log) && !NotesShown() && !memcmp(before, entry, sizeof entry) &&
          Added(true) == 1 && Added(false) == 0);
    printf("%s", g_log.c_str());
    Check("normal run passes", Says("RESULT: PASS") && !Says("NOT PASSED"));
    g_log.clear();
    Check("a second round passes too", !PressNotes(n, 1, Log) && !PressNotes(n, 1, Log) && Says("RESULT: PASS") && !memcmp(before, entry, sizeof entry));

    Fresh();
    PressNotes(n, 1, Log);
    *(WORD*)((BYTE*)cases + 0x5C) = 3;
    BYTE now[sizeof entry];
    memcpy(now, entry, sizeof entry);
    Check("another case in between: stops and touches nothing", !PressNotes(n, 1, Log) && Says("RESULT: STOPPED") && !memcmp(now, entry, sizeof entry));
    Check("free roam is refused with a clear reason", PressNotes(n, 1, Log) && !NotesShown());

    Fresh();
    Check("refused when not on foot", PressNotes(n, 0, Log) && !adds);
    stream_ptr = 5;
    Check("refused while the game saves", PressNotes(n, 1, Log) && !adds && stream_ptr == 5);

    Fresh();
    full = true;
    PressNotes(n, 1, Log);
    Check("the game does not add it: not passed, as before", Says("RESULT: NOT PASSED") && !NotesShown() && !memcmp(before, entry, sizeof entry));

    Fresh();
    forgets = true;
    PressNotes(n, 1, Log);
    Check("a load that skips an entry is noticed", Says("RESULT: NOT PASSED") && !Says("PASS: TEST 5"));

    Fresh();
    wrong_shape = true;
    PressNotes(n, 1, Log);
    Check("a load the game refuses is noticed", Says("RESULT: NOT PASSED") && !Says("PASS: TEST 5"));

    Fresh();
    for (int i = 0; i < kEntries; i++) entry[i][0x51] = (BYTE)i;
    Check("everything found already: refused", PressNotes(n, 1, Log) && !adds && !NotesShown());
    printf("%d failed\n", bad);
    return bad;
}
