#include "Config.h"

#include "DefaultIni.h"

#include <windows.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace hr {

namespace {

std::string readString(const std::wstring& file, const wchar_t* key, const char* def) {
    wchar_t buf[128];
    std::wstring wdef(def, def + std::char_traits<char>::length(def));
    GetPrivateProfileStringW(L"General", key, wdef.c_str(), buf, 128, file.c_str());
    std::string out;
    for (const wchar_t* p = buf; *p; ++p) out += *p < 128 ? static_cast<char>(*p) : '?';
    return out;
}

void writeDefaults(const std::wstring& file) {
    FILE* f = _wfopen(file.c_str(), L"wb");
    if (!f) return;
    std::fputs(kDefaultIni, f);
    std::fclose(f);
}

}  // namespace

int parseKey(const std::string& text, int fallback) {
    std::string s;
    for (char c : text)
        if (c != ' ' && c != '\t') s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (s.empty()) return fallback;
    if (s.size() > 2 && s[0] == '0' && s[1] == 'X') {
        char* end = nullptr;
        long v = std::strtol(s.c_str() + 2, &end, 16);
        return (*end == '\0' && v > 0 && v < 256) ? static_cast<int>(v) : fallback;
    }
    if (s.size() == 1 && ((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= '0' && s[0] <= '9'))) return s[0];
    if (s[0] == 'F' && s.size() <= 3) {
        char* end = nullptr;
        long n = std::strtol(s.c_str() + 1, &end, 10);
        if (*end == '\0' && n >= 1 && n <= 12) return VK_F1 + static_cast<int>(n) - 1;
    }
    return fallback;
}

Config loadConfig() {
    Config cfg;
    std::wstring file = log::gameDir() + L"Hitchrail.ini";
    if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES) writeDefaults(file);
    cfg.menuKey = parseKey(readString(file, L"MenuKey", "F6"), cfg.menuKey);
    cfg.logLevel = log::parseLevel(readString(file, L"LogLevel", "Info"), cfg.logLevel);
    return cfg;
}

}  // namespace hr
