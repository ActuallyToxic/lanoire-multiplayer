#include "notes.h"
#include "notes_file.h"
#include <initializer_list>
#include <stddef.h>
#include <string.h>

static const DWORD kCase = 0x5C, kCaseList = 0x100, kChildren = 0x24, kLinkNumber = 6, kHash = 0x14;
static const DWORD kName = 0xC, kQuestions = 0x3C, kEntryCase = 0x4C, kExpired = 0x50, kSlot = 0x51;
static const DWORD kClues = 0x3C, kObjectives = 0x6C;
static BYTE g_before[kMostBytes], g_host[kMostBytes], g_check[kMostBytes], g_first_before[kMostBytes];
static int g_before_size, g_host_size, g_failed, g_count, g_picked, g_moved;
static DWORD g_entries[kMostEntries], g_pick[2], g_case, g_list;
static NoteEntry g_notes[kMostEntries];
static NoteFile g_file;
static BYTE g_host_slot[2];
static bool g_shown, g_guest;

static BYTE Slot(DWORD entry) { return ByteAt(entry + kSlot); }
static WORD LinkNumber(DWORD object) { return (WORD)Read(object + kLinkNumber); }

static bool IsEntry(const Notes& n, DWORD table) {
    return table == n.clue_vtable || table == n.place_vtable || table == n.person_vtable || table == n.objective_vtable;
}

static void Collect(const Notes& n, DWORD group, int depth) {
    DWORD first = Read(group + kChildren), end = Read(group + kChildren + 4);
    if (!first || end < first || end - first > 4096 * 4) return;
    for (DWORD a = first; a < end; a += 4) {
        DWORD child = Read(a), table = child ? Read(child) : 0;
        if (IsEntry(n, table) && g_count < kMostEntries) g_entries[g_count++] = child;
        if ((table == n.group_vtable || table == n.list_vtable) && depth < 4) Collect(n, child, depth + 1);
    }
}

static DWORD CaseNow(const Notes& n, DWORD* list) {
    DWORD m = Read(n.case_manager_ptr), c = m ? Linked(n.shared, m + kCase) : 0;
    *list = c ? Linked(n.shared, c + kCaseList) : 0;
    if (*list && Read(*list) != n.list_vtable) *list = 0;
    return c;
}

static int Save(const Notes& n, BYTE* to) { return RunStream(n.shared, g_list, kSaveMethod, to, kMostBytes); }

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
    int all[2] = {0, 0}, has[2] = {0, 0};
    for (int i = 0; i < g_count; i++) {
        DWORD table = Read(g_entries[i]);
        if (table != n.clue_vtable && table != n.objective_vtable) continue;
        int k = table == n.objective_vtable;
        all[k]++;
        has[k] += Slot(g_entries[i]) != 0xFF;
    }
    log("  the notebook has %d of %d clues and %d of %d objectives", has[0], all[0], has[1], all[1]);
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

static bool AllPresent(const Notes& n) {
    for (int i = 0; i < g_picked; i++) {
        DWORD at = g_list + (Read(g_pick[i]) == n.clue_vtable ? kClues : kObjectives), first = Read(at), end = Read(at + 4);
        DWORD link = first + 2 * g_host_slot[i];
        if (Slot(g_pick[i]) != g_host_slot[i] || !first || link >= end || Linked(n.shared, link) != g_pick[i]) return false;
    }
    return true;
}

static bool SaveTwice(const Notes& n, LogFn log) {
    g_before_size = Save(n, g_before);
    if (g_before_size <= 0) return false;
    log("  the whole notebook is %d bytes", g_before_size);
    Check(log, "the notebook saves as the same bytes twice", Save(n, g_check) == g_before_size && !memcmp(g_check, g_before, g_before_size));
    return !g_failed;
}

static void Failed(const Notes& n, LogFn log) {
    Put(n, g_before, g_before_size, "the old notebook is back", log);
    Refresh(n);
    log("RESULT: NOT PASSED, %d checks failed.", g_failed);
}

static void Show(const Notes& n, LogFn log) {
    Tell(n, log);
    Refresh(n);
    for (int i = 0; i < g_picked; i++) Popup(n, g_pick[i]);
    g_shown = true;
    log("  Now open your notebook and look. Then close it and press F11 again to put it back.");
}

static bool KeepInFile(const Run& run, const wchar_t* path) {
    memset(&g_file, 0, sizeof g_file);
    memset(g_notes, 0, sizeof g_notes);
    g_file.run = run;
    g_file.list_at = g_list;
    g_file.count = g_count;
    g_file.before_size = g_before_size;
    g_file.host_size = g_host_size;
    TextAt(Read(g_case + kName), g_file.case_name, sizeof g_file.case_name);
    for (int i = 0; i < g_count; i++) {
        DWORD e = g_entries[i];
        NoteEntry& x = g_notes[i];
        x.hash = Read(e + kHash);
        x.at = e;
        x.link = LinkNumber(e);
        x.slot = Slot(e);
        for (int k = 0; k < g_picked; k++) x.picked |= g_pick[k] == e;
        TextAt(Read(e + kName), x.name, sizeof x.name);
    }
    return WriteNotes(path, g_file, g_notes, g_before, g_host);
}

static const char* Host(const Notes& n, const Run& run, const wchar_t* path, LogFn log) {
    char text[64];
    TextAt(Read(g_case + kName), text, sizeof text);
    log("---- restart test, half 1, the host. Case %s", text);
    Tell(n, log);
    Pick(n);
    if (!g_picked) return "there is no clue or objective left to add";
    if (!SaveTwice(n, log)) return "the notebook did not save well, nothing was changed";
    bool added = true;
    for (int i = 0; i < g_picked; i++) {
        Add(n, g_pick[i]);
        g_host_slot[i] = Slot(g_pick[i]);
        TextAt(Read(g_pick[i] + kName), text, sizeof text);
        log("  host finds the %s %s, number %d", Kind(n, g_pick[i]), text, g_host_slot[i]);
        added = added && g_host_slot[i] != 0xFF;
    }
    Check(log, "the game added them", added && AllPresent(n));
    g_host_size = Save(n, g_host);
    Check(log, "the host's bytes are different now",
          g_host_size > 0 && (g_host_size != g_before_size || memcmp(g_host, g_before, g_before_size)));
    if (!g_failed) Check(log, "the host's notebook is in a file", KeepInFile(run, path));
    bool gone = Put(n, g_before, g_before_size, "the old notebook loaded", log) && AllAbsent();
    Check(log, "they are gone", gone);
    if (!g_failed) Check(log, "the host's notebook loaded", Put(n, g_host, g_host_size, "same bytes after loading", log) && AllPresent(n));
    if (g_failed) {
        PutAside(path);
        Failed(n, log);
        return 0;
    }
    g_guest = false;
    Show(n, log);
    return 0;
}

static const char* Guest(const Notes& n, const Run& run, const wchar_t* path, LogFn log) {
    static char why[160];
    char text[64];
    TextAt(Read(g_case + kName), text, sizeof text);
    log("---- restart test, half 2, the guest. Case %s, file from process %lu, now %lu", text, g_file.run.pid, run.pid);
    if (strcmp(text, g_file.case_name)) {
        wsprintfA(why, "the file is from case %s. Open that case and press F11 there", g_file.case_name);
        return why;
    }
    DWORD now[kMostEntries];
    int renumbered = 0;
    bool same = g_count == (int)g_file.count;
    g_picked = g_moved = 0;
    for (DWORD i = 0; same && i < g_file.count; i++) {
        const NoteEntry& x = g_notes[i];
        now[i] = 0;
        for (int k = 0; k < g_count && !now[i]; k++) {
            DWORD e = g_entries[(i + k) % g_count];
            TextAt(Read(e + kName), text, sizeof x.name);
            if (Read(e + kHash) == x.hash && !strcmp(text, x.name)) now[i] = e;
        }
        same = now[i] != 0;
        if (!same) break;
        g_moved += now[i] != x.at;
        renumbered += LinkNumber(now[i]) != x.link;
        if (x.picked && g_picked < 2) {
            g_host_slot[g_picked] = x.slot;
            g_pick[g_picked++] = now[i];
        }
    }
    if (!same || !g_picked) return "this case does not have the same notebook entries as the file. Nothing was changed";
    log("  the program is at %08lX, was %08lX. The notebook is at %08lX, was %08lX", run.base, g_file.run.base, g_list, g_file.list_at);
    log("  of %d entries, %d are at another address and %d have another link number", g_count, g_moved, renumbered);
    Tell(n, log);
    if (!AllAbsent()) {
        PutAside(path);
        return "you already have them, so this would show nothing. The file is put aside, press F11 to start over";
    }
    if (!SaveTwice(n, log)) return "the notebook did not save well, nothing was changed";
    bool alike = g_before_size == (int)g_file.before_size && !memcmp(g_before, g_first_before, g_before_size);
    log("  before loading, the notebook's bytes are %s the first run", alike ? "the same as in" : "not the same as in");
    g_host_size = g_file.host_size;
    bool ok = Put(n, g_host, g_host_size, "the host's file loaded in the middle of play", log) && AllPresent(n);
    for (DWORD i = 0; i < g_file.count; i++) ok = ok && Slot(now[i]) == g_notes[i].slot;
    Check(log, "every entry is as the host had it, from the file only", ok);
    if (g_failed) {
        Failed(n, log);
        return 0;
    }
    g_guest = true;
    Show(n, log);
    return 0;
}

static const char* PutBack(const Notes& n, const wchar_t* path, LogFn log) {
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
    else if (g_guest && !g_moved) log("RESULT: PASS, BUT every address was the same as in the first run, so it says little about a second PC.");
    else if (g_guest) log("RESULT: PASS. A notebook from a file works after a restart, with %d of %d entries at another address.", g_moved, g_count);
    else log("RESULT: HALF 1 PASSED. Quit the game, start it again, open the same case and press F11.");
    if (g_guest) PutAside(path);
    return 0;
}

bool NotesShown() { return g_shown; }

const char* PressNotes(const Notes& n, DWORD player, const Run& run, const wchar_t* path, LogFn log) {
    if (!player) return "you are not on foot, or a menu or scene is open";
    if (Read(n.shared.stream_ptr)) return "the game is saving right now";
    if (g_shown) return PutBack(n, path, log);
    g_case = CaseNow(n, &g_list);
    if (!g_case) return "no case is loaded";
    if (!g_list) return "this case has no notebook, free roam has none. Start a real case first";
    g_failed = g_count = 0;
    Collect(n, g_list, 0);
    FileState state = ReadNotes(path, &g_file, g_notes, g_first_before, g_host);
    if (state == kDamaged) log("  the notebook file could not be used, starting over");
    bool other = state == kGood && memcmp(&g_file.run, &run, offsetof(Run, base));
    return other ? Guest(n, run, path, log) : Host(n, run, path, log);
}
