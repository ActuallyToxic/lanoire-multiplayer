#pragma once
#include <windows.h>

bool InstallCalm(const DWORD* tables, const DWORD* expected, int n);
void Calm(DWORD person, bool on);
bool IsCalm(DWORD person);
void CalmNobody();
