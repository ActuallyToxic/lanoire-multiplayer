#include "notes.h"
#include "notes_file.h"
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

static const int kEntries = 8;
static BYTE bank[2][kEntries][0x80], lists[2][0x80];
static BYTE (*entry)[0x80] = bank[0];
static BYTE* list_body = lists[0];
static const DWORD kAll = sizeof bank[0];
static BYTE group_body[0x40], case_body[0x120], other_case[0x120];
static DWORD table[80], weak[8], cases[0x20], children[8], inner[4];
static WORD clue_links[8], objective_links[8];
static DWORD weak_ptr, stream_ptr, case_ptr, notebook = 0x1234, notebook_ptr, popup_ptr;
static DWORD stream_vt[16], list_vt[8], group_vt[4], clue_vt[4], place_vt[4], person_vt[4], objective_vt[4];
static int refreshes, popups, adds, first_link;
static bool full, forgets, wrong_shape, raw_links;
static DWORD last_notebook, last_popup[8];
static const char* const names[kEntries] = {"clue_shoe", "clue_wallet", "clue_glasses", "objective_scene", "objective_hotel", "clue_asks", "place", "person"};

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

static void MoveLink(int method, WORD* link) {
    if (raw_links) return Move(method, link, 2);
    DWORD hash = method == 2 ? *(DWORD*)(table[*link * 2 + 1] + 0x14) : 0;
    Move(method, &hash, 4);
    if (method == 2) return;
    *link = 0xFFFF;
    for (int i = 0; i < kEntries; i++)
        if (*(DWORD*)(entry[i] + 0x14) == hash) *link = *(WORD*)(entry[i] + 6);
}

static void Everything(int method) {
    for (bool clue : {true, false}) {
        DWORD n = Added(clue);
        Move(method, &n, 4);
        Count(clue) = (DWORD)(Links(clue) + n);
        for (DWORD i = 0; i < n; i++) MoveLink(method, &Links(clue)[i]);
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
    if (conceal != 1 || conceal_question != 1 || expired || full) return 0;
    bool clue = *(DWORD*)e == (DWORD)clue_vt;
    *(BYTE*)(e + 0x51) = (BYTE)Added(clue);
    Links(clue)[Added(clue)] = *(WORD*)(e + 6);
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

static void StartGame(int which) {
    g_log.clear();
    refreshes = popups = adds = 0;
    full = forgets = wrong_shape = raw_links = false;
    stream_ptr = 0;
    entry = bank[which];
    list_body = lists[which];
    first_link = which ? 21 : 10;
    memset(bank, 0, sizeof bank);
    memset(lists, 0, sizeof lists);
    memset(case_body, 0, sizeof case_body);
    memset(table, 0, sizeof table);
    const DWORD vt[kEntries] = {(DWORD)clue_vt, (DWORD)clue_vt, (DWORD)clue_vt, (DWORD)objective_vt, (DWORD)objective_vt, (DWORD)clue_vt, (DWORD)place_vt, (DWORD)person_vt};
    for (int i = 0; i < kEntries; i++) {
        *(DWORD*)entry[i] = vt[i];
        *(WORD*)(entry[i] + 6) = (WORD)(first_link + i);
        *(DWORD*)(entry[i] + 0xC) = (DWORD)names[i];
        *(DWORD*)(entry[i] + 0x14) = 0xABC000 + i;
        *(WORD*)(entry[i] + 0x4C) = 1;
        entry[i][0x51] = 0xFF;
        *(DWORD*)(entry[i] + 0x54) = 1000 + i;
        table[(first_link + i) * 2 + 1] = (DWORD)entry[i];
    }
    *(DWORD*)(entry[5] + 0x3C) = 0x1000;
    *(DWORD*)(entry[5] + 0x40) = 0x100C;
    entry[0][0x51] = 0;
    clue_links[0] = (WORD)first_link;
    *(DWORD*)list_body = (DWORD)list_vt;
    *(DWORD*)group_body = (DWORD)group_vt;
    children[0] = (DWORD)entry[5];
    children[1] = (DWORD)entry[0];
    children[2] = (DWORD)group_body;
    children[3] = (DWORD)entry[6];
    children[4] = (DWORD)entry[7];
    for (int i = 0; i < 4; i++) inner[i] = (DWORD)entry[1 + i];
    *(DWORD*)(list_body + 0x24) = (DWORD)children;
    *(DWORD*)(list_body + 0x28) = (DWORD)(children + 5);
    *(DWORD*)(group_body + 0x24) = (DWORD)inner;
    *(DWORD*)(group_body + 0x28) = (DWORD)(inner + 4);
    *(DWORD*)(list_body + 0x3C) = (DWORD)clue_links;
    *(DWORD*)(list_body + 0x6C) = (DWORD)objective_links;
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

static const wchar_t kFile[] = L"build\\test_notebook.bin", kOld[] = L"build\\test_notebook.bin.old";
static bool There(const wchar_t* p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; }
static void Clean() {
    DeleteFileW(kFile);
    DeleteFileW(kOld);
}
static bool Damage() {
    HANDLE f = CreateFileW(kFile, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    BYTE b = 0;
    SetFilePointer(f, -3, 0, FILE_END);
    ReadFile(f, &b, 1, &n, 0);
    b ^= 0x40;
    SetFilePointer(f, -3, 0, FILE_END);
    WriteFile(f, &b, 1, &n, 0);
    CloseHandle(f);
    return n == 1;
}

int main() {
    stream_vt[1] = (DWORD)StreamRead;
    stream_vt[2] = (DWORD)StreamWrite;
    list_vt[4] = (DWORD)ListSave;
    list_vt[5] = (DWORD)ListLoad;
    Notes n = {{(DWORD)&weak_ptr, (DWORD)&stream_ptr, (DWORD)stream_vt}, (DWORD)&case_ptr, (DWORD)&notebook_ptr, (DWORD)&popup_ptr,
               (DWORD)list_vt, (DWORD)group_vt, (DWORD)clue_vt, (DWORD)place_vt, (DWORD)person_vt, (DWORD)objective_vt,
               (DWORD)FakeAdd, (DWORD)FakeRefresh, (DWORD)FakePopup};
    Run first = {100, 5, 6, 0x400000}, second = {200, 7, 6, 0x900000};
    static BYTE before[kAll];
    auto Press = [&](const Run& r) { return PressNotes(n, 1, r, kFile, Log); };
    auto Same = [&] { return !memcmp(before, entry, kAll); };
    auto Half1 = [&] {
        Clean();
        StartGame(0);
        Press(first);
        Press(first);
        return Says("RESULT: HALF 1 PASSED") && There(kFile);
    };
    auto Half2 = [&] {
        StartGame(1);
        memcpy(before, entry, kAll);
    };

    Clean();
    StartGame(0);
    memcpy(before, entry, kAll);
    Check("half 1, first press runs", !Press(first) && NotesShown());
    Check("the clue and objective are there, numbered as the host has them", entry[1][0x51] == 1 && entry[3][0x51] == 0);
    Check("both lists hold them", Added(true) == 2 && clue_links[1] == 11 && Added(false) == 1 && objective_links[0] == 13);
    Check("a clue that adds questions is not picked", entry[5][0x51] == 0xFF);
    Check("one refresh of the notebook, two pop-ups", refreshes == 1 && last_notebook == notebook && popups == 2 &&
          last_popup[0] == (DWORD)entry[1] && last_popup[1] == (DWORD)entry[3]);
    Check("stream is free and the file is there", !stream_ptr && There(kFile));
    Check("second press puts it back", !Press(first) && !NotesShown() && Same() && Added(true) == 1 && Added(false) == 0);
    Check("half 1 passes and keeps the file", Says("RESULT: HALF 1 PASSED") && !Says("NOT PASSED") && There(kFile));
    printf("%s", g_log.c_str());
    g_log.clear();
    Check("half 1 can be done again in the same run", !Press(first) && !Press(first) && Says("RESULT: HALF 1 PASSED") && Same());

    Half2();
    Check("half 2, after a restart at other addresses", !Press(second) && NotesShown());
    Check("nothing was added by the game, it came from the file", !adds && entry[1][0x51] == 1 && entry[3][0x51] == 0);
    Check("the lists hold this run's link numbers", Added(true) == 2 && clue_links[1] == 22 && Added(false) == 1 && objective_links[0] == 24);
    Check("pop-ups for this run's entries", popups == 2 && last_popup[0] == (DWORD)entry[1] && last_popup[1] == (DWORD)entry[3]);
    Check("second press puts it back", !Press(second) && Same() && Added(true) == 1 && Added(false) == 0);
    printf("%s", g_log.c_str());
    Check("half 2 passes with 8 of 8 moved", Says("RESULT: PASS. A notebook from a file works after a restart, with 8 of 8") && !Says("NOT PASSED"));
    Check("the file is put aside after the test", !There(kFile) && There(kOld));

    Check("half 1 for the next checks", Half1());
    StartGame(0);
    Press(second);
    Press(second);
    Check("same addresses after the restart: it says so", Says("RESULT: PASS, BUT every address was the same"));

    Half1();
    StartGame(1);
    entry[2][0x51] = 1;
    clue_links[1] = (WORD)(first_link + 2);
    Count(true) += 2;
    memcpy(before, entry, kAll);
    Check("a guest who found something else gets the host's notebook", !Press(second) && entry[1][0x51] == 1 && entry[2][0x51] == 0xFF && Says("not the same as in"));
    Check("and gets their own back", !Press(second) && Same() && Added(true) == 2 && clue_links[1] == 23 && Says("RESULT: PASS."));

    Check("half 1 with link numbers instead of names", ([&] { Clean(); StartGame(0); raw_links = true; Press(first); Press(first); return There(kFile); })());
    Half2();
    raw_links = true;
    Press(second);
    Check("numbers that only fit the first run are noticed", Says("RESULT: NOT PASSED") && !NotesShown() && Same());

    Half1();
    Half2();
    entry[1][0x51] = 1;
    Check("the guest already has it: refused, file put aside", Press(second) && !NotesShown() && !There(kFile) && There(kOld));

    Half1();
    Half2();
    *(DWORD*)(case_body + 0xC) = (DWORD) "AnotherCase";
    const char* why = Press(second);
    Check("another case: refused by name, file kept", why && strstr(why, "TheTestCase") && Same() && There(kFile));

    Half1();
    Half2();
    *(DWORD*)(entry[7] + 0x14) = 0x999;
    memcpy(before, entry, kAll);
    Check("other entries than in the file: refused before loading", Press(second) && Same() && !NotesShown());

    Half1();
    Check("the file could be damaged for the check", Damage());
    Half2();
    Press(second);
    Check("a damaged file is not loaded, it starts over", Says("could not be used") && Says("half 1") && !Says("half 2"));
    Press(second);

    Half1();
    Half2();
    forgets = true;
    Press(second);
    Check("a load that skips an entry is noticed", Says("RESULT: NOT PASSED") && !NotesShown());

    Half1();
    Half2();
    wrong_shape = true;
    Press(second);
    Check("a load the game refuses is noticed", Says("RESULT: NOT PASSED") && !NotesShown());

    Clean();
    StartGame(0);
    Press(first);
    *(WORD*)((BYTE*)cases + 0x5C) = 3;
    memcpy(before, entry, kAll);
    Check("another case in between: stops and touches nothing", !Press(first) && Says("RESULT: STOPPED") && Same());
    Check("free roam is refused with a clear reason", Press(first) && !NotesShown());

    StartGame(0);
    Check("refused when not on foot", PressNotes(n, 0, first, kFile, Log) && !adds);
    stream_ptr = 5;
    Check("refused while the game saves", Press(first) && !adds && stream_ptr == 5);

    Clean();
    StartGame(0);
    memcpy(before, entry, kAll);
    full = true;
    Press(first);
    Check("the game does not add it: not passed, as before, no file", Says("RESULT: NOT PASSED") && !NotesShown() && Same() && !There(kFile));

    Clean();
    StartGame(0);
    memcpy(before, entry, kAll);
    PressNotes(n, 1, first, L"build\\no such folder\\x.bin", Log);
    Check("the file cannot be written: not passed, as before", Says("RESULT: NOT PASSED") && !NotesShown() && Same());

    StartGame(0);
    for (int i = 0; i < kEntries; i++) entry[i][0x51] = (BYTE)i;
    Check("everything found already: refused", Press(first) && !adds && !NotesShown());
    Clean();
    printf("%d failed\n", bad);
    return bad;
}
