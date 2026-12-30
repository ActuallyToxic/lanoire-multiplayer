// Shared by the plugins: log file, build check, start-up.
#pragma once
#include <windows.h>

extern void (*LogToo)(const char* text);   // gets every line as well
const wchar_t* LogFolder();
void Log(const char* fmt, ...);   // a line in secondbadge.log, next to the plugin
bool RightBuild();                // is this program L.A. Noire build 2675.1?
void Start();                     // each plugin writes its own. Runs on its own thread
