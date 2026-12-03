#include "Log.h"

#include <windows.h>

#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <vector>

namespace hr::log {

namespace {

CRITICAL_SECTION g_lock;
bool g_lockReady = false;
HANDLE g_file = INVALID_HANDLE_VALUE;
Level g_level = Level::Info;
std::wstring g_dir;

const char* levelName(Level l) {
    switch (l) {
        case Level::Error: return "ERROR";
        case Level::Warn: return "WARN ";
        case Level::Info: return "INFO ";
        case Level::Debug: return "DEBUG";
    }
    return "?????";
}

}  // namespace

const std::wstring& gameDir() {
    if (g_dir.empty()) {
        wchar_t path[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring p(path, n < MAX_PATH ? n : 0);
        auto slash = p.find_last_of(L"\\/");
        g_dir = slash == std::wstring::npos ? L"" : p.substr(0, slash + 1);
    }
    return g_dir;
}

void init(Level level) {
    if (!g_lockReady) {
        InitializeCriticalSection(&g_lock);
        g_lockReady = true;
    }
    EnterCriticalSection(&g_lock);
    g_level = level;
    if (g_file == INVALID_HANDLE_VALUE) {
        std::wstring path = gameDir() + L"Hitchrail.log";
        std::wstring old = gameDir() + L"Hitchrail.old.log";
        MoveFileExW(path.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING);  // ignore failure
        g_file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    LeaveCriticalSection(&g_lock);
}

void setLevel(Level level) { g_level = level; }

std::string narrow(const std::wstring& text) {
    if (text.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), n, nullptr, nullptr);
    return out;
}

void shutdown() {
    if (!g_lockReady) return;
    EnterCriticalSection(&g_lock);
    if (g_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_file);
        g_file = INVALID_HANDLE_VALUE;
    }
    LeaveCriticalSection(&g_lock);
}

void write(Level level, const char* fmt, ...) {
    if (!g_lockReady || level > g_level) return;

    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);

    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[2200];
    int n = std::snprintf(line, sizeof line, "%04d-%02d-%02d %02d:%02d:%02d.%03d [%s] %s\r\n", t.wYear, t.wMonth,
                          t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, levelName(level), msg);
    if (n <= 0) return;
    if (n >= static_cast<int>(sizeof line)) n = sizeof line - 1;

    EnterCriticalSection(&g_lock);
    if (g_file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(g_file, line, static_cast<DWORD>(n), &written, nullptr);
        FlushFileBuffers(g_file);
    }
    LeaveCriticalSection(&g_lock);
}

Level parseLevel(const std::string& text, Level fallback) {
    std::string s;
    for (char c : text) s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (s == "error") return Level::Error;
    if (s == "warn" || s == "warning") return Level::Warn;
    if (s == "info") return Level::Info;
    if (s == "debug") return Level::Debug;
    return fallback;
}

std::string fileVersion(const std::wstring& path) {
    DWORD handle = 0;
    DWORD size = GetFileVersionInfoSizeW(path.c_str(), &handle);
    if (size == 0) return {};
    std::vector<char> buf(size);
    if (!GetFileVersionInfoW(path.c_str(), 0, size, buf.data())) return {};
    VS_FIXEDFILEINFO* info = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), L"\\", reinterpret_cast<void**>(&info), &len) || !info) return {};
    char out[64];
    std::snprintf(out, sizeof out, "%u.%u.%u.%u", HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS),
                  HIWORD(info->dwFileVersionLS), LOWORD(info->dwFileVersionLS));
    return out;
}

}  // namespace hr::log
