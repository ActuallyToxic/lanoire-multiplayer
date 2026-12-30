#pragma once
#include "notes.h"

const int kMostEntries = 1024;
const int kMostBytes = 131072;

struct NoteEntry {
    DWORD hash, at;
    WORD link;
    BYTE slot, picked;
    char name[52];
};

struct NoteFile {
    char magic[8];
    DWORD size, sum;
    Run run;
    DWORD list_at;
    char case_name[64];
    DWORD count, before_size, host_size;
};

enum FileState { kNoFile, kDamaged, kGood };

bool WriteNotes(const wchar_t* path, NoteFile head, const NoteEntry* entries, const BYTE* before, const BYTE* host);
FileState ReadNotes(const wchar_t* path, NoteFile* head, NoteEntry* entries, BYTE* before, BYTE* host);
bool PutAside(const wchar_t* path);
