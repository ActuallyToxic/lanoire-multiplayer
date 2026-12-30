#include "notes_file.h"
#include <stddef.h>
#include <string.h>
#include <wchar.h>

static const char kMagic[8] = {'L', 'A', 'N', 'N', 'O', 'T', 'E', '1'};
static const DWORD kSummed = offsetof(NoteFile, run);
static BYTE g_all[sizeof(NoteFile) + kMostEntries * sizeof(NoteEntry) + 2 * kMostBytes];

static DWORD Sum(const BYTE* p, DWORD n) {
    DWORD h = 2166136261u;
    for (DWORD i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

static bool Fits(const NoteFile& h) {
    return h.count && h.count <= (DWORD)kMostEntries && h.before_size && h.before_size <= (DWORD)kMostBytes && h.host_size &&
           h.host_size <= (DWORD)kMostBytes &&
           h.size == sizeof h + h.count * sizeof(NoteEntry) + h.before_size + h.host_size;
}

static bool Other(const wchar_t* path, const wchar_t* end, wchar_t* out) {
    if (wcslen(path) + wcslen(end) >= MAX_PATH) return false;
    wcscpy(out, path);
    wcscat(out, end);
    return true;
}

bool WriteNotes(const wchar_t* path, NoteFile head, const NoteEntry* entries, const BYTE* before, const BYTE* host) {
    wchar_t part[MAX_PATH];
    memcpy(head.magic, kMagic, sizeof kMagic);
    DWORD list = head.count * sizeof(NoteEntry);
    head.size = sizeof head + list + head.before_size + head.host_size;
    if (!Fits(head) || !Other(path, L".part", part)) return false;
    BYTE* p = g_all + sizeof head;
    memcpy(p, entries, list);
    memcpy(p + list, before, head.before_size);
    memcpy(p + list + head.before_size, host, head.host_size);
    memcpy(g_all, &head, sizeof head);
    head.sum = Sum(g_all + kSummed, head.size - kSummed);
    memcpy(g_all, &head, sizeof head);
    HANDLE f = CreateFileW(part, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    bool ok = WriteFile(f, g_all, head.size, &w, 0) && w == head.size && FlushFileBuffers(f);
    CloseHandle(f);
    return ok && MoveFileExW(part, path, MOVEFILE_REPLACE_EXISTING);
}

FileState ReadNotes(const wchar_t* path, NoteFile* head, NoteEntry* entries, BYTE* before, BYTE* host) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND ? kNoFile : kDamaged;
    DWORD n = 0, size = GetFileSize(f, 0);
    bool ok = size > sizeof *head && size <= sizeof g_all && ReadFile(f, g_all, size, &n, 0) && n == size;
    CloseHandle(f);
    if (!ok) return kDamaged;
    memcpy(head, g_all, sizeof *head);
    if (memcmp(head->magic, kMagic, sizeof kMagic) || head->size != size || !Fits(*head)) return kDamaged;
    if (head->sum != Sum(g_all + kSummed, size - kSummed)) return kDamaged;
    DWORD list = head->count * sizeof(NoteEntry);
    const BYTE* p = g_all + sizeof *head;
    memcpy(entries, p, list);
    memcpy(before, p + list, head->before_size);
    memcpy(host, p + list + head->before_size, head->host_size);
    head->case_name[sizeof head->case_name - 1] = 0;
    for (DWORD i = 0; i < head->count; i++) entries[i].name[sizeof entries[i].name - 1] = 0;
    return kGood;
}

bool PutAside(const wchar_t* path) {
    wchar_t old[MAX_PATH];
    return Other(path, L".old", old) && MoveFileExW(path, old, MOVEFILE_REPLACE_EXISTING);
}
