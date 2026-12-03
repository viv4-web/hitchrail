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

namespace {
Config g_config;
}

const Config& config() { return g_config; }
void setConfig(const Config& cfg) { g_config = cfg; }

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
    const std::string key = readString(file, L"MenuKey", "F6");
    const int parsedKey = parseKey(key, -1);
    if (parsedKey < 0)
        cfg.warnings.push_back("MenuKey '" + key + "' is not valid (use F1 to F12, A to Z, 0 to 9 or 0x..); using F6");
    else
        cfg.menuKey = parsedKey;

    const std::string radius = readString(file, L"StableRadius", "15");
    char* end = nullptr;
    const float r = std::strtof(radius.c_str(), &end);
    if (end == radius.c_str() || *end != '\0' || r < 1.0f || r > 200.0f)
        cfg.warnings.push_back("StableRadius '" + radius + "' is not a number from 1 to 200; using 15");
    else
        cfg.stableRadius = r;

    // Hidden debug flag, not in the default INI: writes one dummy record each time the menu opens.
    cfg.writeTestRecord = readString(file, L"WriteTestRecord", "0") == "1";

    const std::string level = readString(file, L"LogLevel", "Info");
    const log::Level parsedLevel = log::parseLevel(level, static_cast<log::Level>(-1));
    if (parsedLevel == static_cast<log::Level>(-1))
        cfg.warnings.push_back("LogLevel '" + level + "' is not valid (Error, Warn, Info or Debug); using Info");
    else
        cfg.logLevel = parsedLevel;
    return cfg;
}

}  // namespace hr
