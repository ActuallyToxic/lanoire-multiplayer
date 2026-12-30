#include "notes.h"
#include <initializer_list>
#include <string.h>

static const DWORD kCase = 0x5C, kCaseList = 0x100, kChildren = 0x24;
static const DWORD kName = 0xC, kQuestions = 0x3C, kEntryCase = 0x4C, kExpired = 0x50, kSlot = 0x51;
static const int kMost = 131072;
static BYTE g_before[kMost], g_host[kMost], g_check[kMost];
static int g_before_size, g_host_size, g_failed, g_count, g_picked;
static DWORD g_entries[1024], g_pick[2], g_case, g_list;
static BYTE g_host_slot[2];
static bool g_shown;

static BYTE Slot(DWORD entry) { return ByteAt(entry + kSlot); }

static void Collect(const Notes& n, DWORD group, int depth) {
    DWORD first = Read(group + kChildren), end = Read(group + kChildren + 4);
    if (!first || end < first || end - first > 4096 * 4) return;
    for (DWORD a = first; a < end; a += 4) {
        DWORD child = Read(a), table = child ? Read(child) : 0;
        if ((table == n.clue_vtable || table == n.objective_vtable) && g_count < 1024) g_entries[g_count++] = child;
        if ((table == n.group_vtable || table == n.list_vtable) && depth < 4) Collect(n, child, depth + 1);
    }
}

static DWORD CaseNow(const Notes& n, DWORD* list) {
    DWORD m = Read(n.case_manager_ptr), c = m ? Linked(n.shared, m + kCase) : 0;
    *list = c ? Linked(n.shared, c + kCaseList) : 0;
    if (*list && Read(*list) != n.list_vtable) *list = 0;
    return c;
}

static int Save(const Notes& n, BYTE* to) { return RunStream(n.shared, g_list, kSaveMethod, to, kMost); }

static void Check(LogFn log, const char* what, bool ok) {
    log("  %s: %s", ok ? "PASS" : "NOT PASSED", what);
    g_failed += !ok;
}

static bool Put(const Notes& n, BYTE* bytes, int size, const char* what, LogFn log) {
    bool ok = RunStream(n.shared, g_list, kLoadMethod, bytes, size) == size && Save(n, g_check) == size && !memcmp(g_check, bytes, size);
    Check(log, what, ok);
    return ok;
}

static __attribute__((noinline)) void Refresh(const Notes& n) {
    DWORD notebook = Read(n.notebook_ptr), fn = n.refresh, zero = 0;
    if (notebook) __asm__ volatile("pushl %%ecx\n call *%%eax" : "+a"(fn), "+c"(zero) : "S"(notebook) : "edx", "memory", "cc");
}

static void Add(const Notes& n, DWORD entry) {
    typedef int(__attribute__((thiscall)) * Fn)(DWORD, DWORD, DWORD, DWORD);
    ((Fn)n.add)(entry, 1, 1, 0);
}

static void Popup(const Notes& n, DWORD entry) {
    typedef void(__stdcall * Fn)(DWORD, DWORD, DWORD);
    DWORD ui = Read(n.popup_ptr);
    if (ui) ((Fn)n.popup)(ui, entry, 0);
}

static const char* Kind(const Notes& n, DWORD entry) { return Read(entry) == n.clue_vtable ? "clue" : "objective"; }

static void Tell(const Notes& n, LogFn log) {
    int clues = 0, objectives = 0, found = 0, done = 0;
    for (int i = 0; i < g_count; i++) {
        bool clue = Read(g_entries[i]) == n.clue_vtable, has = Slot(g_entries[i]) != 0xFF;
        clue ? clues++ : objectives++;
        if (has) clue ? found++ : done++;
    }
    log("  the notebook has %d of %d clues and %d of %d objectives", found, clues, done, objectives);
}

static void Pick(const Notes& n) {
    g_picked = 0;
    for (DWORD table : {n.clue_vtable, n.objective_vtable})
        for (int i = 0; i < g_count; i++) {
            DWORD e = g_entries[i];
            if (Read(e) != table || Slot(e) != 0xFF || ByteAt(e + kExpired)) continue;
            if (Read(e + kQuestions) != Read(e + kQuestions + 4) || Linked(n.shared, e + kEntryCase) != g_case) continue;
            g_pick[g_picked++] = e;
            break;
        }
}

static bool AllAbsent() {
    for (int i = 0; i < g_picked; i++)
        if (Slot(g_pick[i]) != 0xFF) return false;
    return true;
}

static const char* First(const Notes& n, LogFn log) {
    char text[64];
    g_case = CaseNow(n, &g_list);
    if (!g_case) return "no case is loaded";
    if (!g_list) return "this case has no notebook, free roam has none. Start a real case first";
    g_failed = g_count = 0;
    TextAt(Read(g_case + kName), text, sizeof text);
    log("---- notebook test, case %s", text);
    Collect(n, g_list, 0);
    Tell(n, log);
    Pick(n);
    if (!g_picked) return "there is no clue or objective left to add";
    g_before_size = Save(n, g_before);
    if (g_before_size <= 0) return "the game did not write the notebook";
    log("  the whole notebook is %d bytes", g_before_size);
    Check(log, "the notebook saves as the same bytes twice", Save(n, g_check) == g_before_size && !memcmp(g_check, g_before, g_before_size));
    if (g_failed) return "stopped, nothing was changed";

    bool added = true;
    for (int i = 0; i < g_picked; i++) {
        Add(n, g_pick[i]);
        g_host_slot[i] = Slot(g_pick[i]);
        TextAt(Read(g_pick[i] + kName), text, sizeof text);
        log("  host finds the %s %s, number %d", Kind(n, g_pick[i]), text, g_host_slot[i]);
        added = added && g_host_slot[i] != 0xFF;
    }
    Check(log, "the game added them", added);
    g_host_size = Save(n, g_host);
    Check(log, "the host's bytes are different now",
          g_host_size > 0 && (g_host_size != g_before_size || memcmp(g_host, g_before, g_before_size)));
    log("  the host's notebook is %d bytes", g_host_size);

    bool gone = Put(n, g_before, g_before_size, "the guest's old notebook loaded", log) && AllAbsent();
    Check(log, "the guest does not have them", gone);
    if (!g_failed) {
        bool same = Put(n, g_host, g_host_size, "the host's notebook loaded in the middle of play", log);
        for (int i = 0; i < g_picked; i++) same = same && Slot(g_pick[i]) == g_host_slot[i];
        Check(log, "TEST 5, the guest has them now, from bytes only", same);
        Tell(n, log);
    }
    if (g_failed) {
        Put(n, g_before, g_before_size, "the old notebook is back", log);
        Refresh(n);
        log("RESULT: NOT PASSED, %d checks failed.", g_failed);
        return 0;
    }
    Refresh(n);
    for (int i = 0; i < g_picked; i++) Popup(n, g_pick[i]);
    g_shown = true;
    log("  Now open your notebook and look. Then close it and press F5 again to put it back.");
    return 0;
}

static const char* Second(const Notes& n, LogFn log) {
    DWORD list, c = CaseNow(n, &list);
    g_shown = false;
    if (c != g_case || list != g_list) {
        log("RESULT: STOPPED. Another case is loaded, there is nothing to put back.");
        return 0;
    }
    log("---- putting the notebook back");
    bool same = Save(n, g_check) == g_host_size && !memcmp(g_check, g_host, g_host_size);
    log("  the notebook %s since the first press", same ? "did not change" : "changed");
    bool ok = Put(n, g_before, g_before_size, "the old notebook loaded", log) && AllAbsent();
    Check(log, "the clue and objective are gone again", ok);
    Tell(n, log);
    Refresh(n);
    if (g_failed) log("RESULT: NOT PASSED, %d checks failed.", g_failed);
    else log("RESULT: PASS. A clue and an objective can be given with bytes in the middle of play.");
    return 0;
}

bool NotesShown() { return g_shown; }

const char* PressNotes(const Notes& n, DWORD player, LogFn log) {
    if (!player) return "you are not on foot, or a menu or scene is open";
    if (Read(n.shared.stream_ptr)) return "the game is saving right now";
    return g_shown ? Second(n, log) : First(n, log);
}
