#include "support.h"
#include "name.h"
#include <wincrypt.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

static const char kSha[] = "47faed877e2561187b391aee0781d4695e4371e1de2d27861878fa4a0a8b3681";
static wchar_t g_log[MAX_PATH], g_where[MAX_PATH];
void (*LogToo)(const char* text);
const wchar_t* LogFolder() { return g_where; }

void Log(const char* fmt, ...) {
    char line[512];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = snprintf(line, sizeof line, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
    va_list a;
    va_start(a, fmt);
    int k = vsnprintf(line + n, sizeof line - n - 2, fmt, a);
    va_end(a);
    n = k < 0 ? n : (n + k > (int)sizeof line - 3 ? (int)sizeof line - 3 : n + k);
    line[n] = 0;
    if (LogToo) LogToo(line + 9);
    line[n++] = '\r';
    line[n++] = '\n';
    HANDLE f = CreateFileW(g_log, FILE_APPEND_DATA, FILE_SHARE_READ, 0, OPEN_ALWAYS, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD w;
    WriteFile(f, line, n, &w, 0);
    CloseHandle(f);
}

bool RightBuild() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(0, exe, MAX_PATH);
    HANDLE f = CreateFileW(exe, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (f == INVALID_HANDLE_VALUE) return false;
    HCRYPTPROV p = 0;
    HCRYPTHASH h = 0;
    char hex[65] = "";
    if (CryptAcquireContextW(&p, 0, 0, PROV_RSA_AES, CRYPT_VERIFYCONTEXT) && CryptCreateHash(p, CALG_SHA_256, 0, 0, &h)) {
        static BYTE buf[1 << 16];
        DWORD n = 0;
        while (ReadFile(f, buf, sizeof buf, &n, 0) && n) CryptHashData(h, buf, n, 0);
        BYTE d[32];
        DWORD len = 32;
        if (CryptGetHashParam(h, HP_HASHVAL, d, &len, 0))
            for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", d[i]);
    }
    if (h) CryptDestroyHash(h);
    if (p) CryptReleaseContext(p, 0);
    CloseHandle(f);
    return !strcmp(hex, kSha);
}

static DWORD WINAPI Run(void*) {
    Start();
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, void*) {
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        GetModuleFileNameW(self, g_log, MAX_PATH);
        wchar_t* cut = wcsrchr(g_log, L'\\');
        if (!cut || cut - g_log > MAX_PATH - 20) return TRUE;
        cut[1] = 0;
        wcscpy(g_where, g_log);
        wcscpy(cut + 1, L"" MOD ".log");
        // The stubs must stay in memory as long as the game runs, so pin this file.
        HMODULE x;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&DllMain, &x);
        HANDLE t = CreateThread(0, 0, Run, 0, 0, 0);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
