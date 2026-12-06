#include "Config.h"

#include "DefaultIni.h"
#include "IniEdit.h"
#include "Profile.h"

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

// True if the key is present in [General] (an empty value then means "no font tag").
bool file_has(const std::wstring& file, const wchar_t* key) {
    wchar_t buf[8];
    GetPrivateProfileStringW(L"General", key, L"\x01", buf, 8, file.c_str());
    return buf[0] != L'\x01';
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
    const std::string key = readString(file, L"MenuKey", "F7");
    const int parsedKey = parseKey(key, -1);
    if (parsedKey < 0 || !limits::validMenuKey(parsedKey))
        cfg.warnings.push_back("MenuKey '" + key + "' is not one of F7, F8, F9, F10, F11; using F7");
    else
        cfg.menuKey = parsedKey;

    const std::string radius = readString(file, L"StableRadius", "30");
    char* end = nullptr;
    const float r = std::strtof(radius.c_str(), &end);
    if (end == radius.c_str() || *end != '\0') {
        cfg.warnings.push_back("StableRadius '" + radius + "' is not a number; using 30");
    } else {
        bool changed = false;
        cfg.stableRadius = limits::snapRadius(r, &changed);
        if (changed) {
            char m[128];
            std::snprintf(m, sizeof m, "StableRadius %s is outside 5 to 50 in steps of 5; using %.0f", radius.c_str(), cfg.stableRadius);
            cfg.warnings.push_back(m);
        }
    }

    const std::string horses = readString(file, L"MaxStoredHorses", "50");
    const long h = std::strtol(horses.c_str(), &end, 10);
    if (end == horses.c_str() || *end != '\0') {
        cfg.warnings.push_back("MaxStoredHorses '" + horses + "' is not a number; using 50");
    } else {
        bool changed = false;
        cfg.maxHorses = limits::snapMaxHorses(static_cast<int>(h), &changed);
        if (changed) {
            char m[128];
            std::snprintf(m, sizeof m, "MaxStoredHorses %s is outside 10 to 100 in steps of 10; using %d", horses.c_str(), cfg.maxHorses);
            cfg.warnings.push_back(m);
        }
    }

    std::string prof = readString(file, L"Profile", limits::kDefaultProfile);
    if (prof.size() > static_cast<size_t>(limits::kProfileNameMax)) {
        prof.resize(limits::kProfileNameMax);
        cfg.warnings.push_back("Profile name is longer than 24 characters; cut to '" + prof + "'");
    }
    if (profile::slug(prof).empty()) {
        if (!prof.empty()) cfg.warnings.push_back("Profile '" + prof + "' has no letters or digits; using Playthrough 1");
        prof = limits::kDefaultProfile;
    }
    cfg.profile = prof;

    const std::string prompt = readString(file, L"ShowPrompt", "1");
    if (prompt == "0" || prompt == "1") cfg.showPrompt = prompt == "1";
    else cfg.warnings.push_back("ShowPrompt '" + prompt + "' is not 0 or 1; using 1");

    const std::string autoStore = readString(file, L"AutoStore", "1");
    if (autoStore == "0" || autoStore == "1") cfg.autoStore = autoStore == "1";
    else cfg.warnings.push_back("AutoStore '" + autoStore + "' is not 0 or 1; using 1");
    // DebugMenu is not in the default ini's active keys (it is there as DebugMenu=0). Only "1" turns it on.
    cfg.debugMenu = readString(file, L"DebugMenu", "0") == "1";
    cfg.ignoreStoryGate = readString(file, L"IgnoreStoryGate", "0") == "1";  // only honoured when debugMenu is on
    // A missing key (an ini from before the detector existed) means on.
    const std::string det = readString(file, L"StoryGateDetector", "on");
    if (!rotation::parseDetector(det, cfg.storyGateDetector)) {
        cfg.storyGateDetector = rotation::Detector::On;
        cfg.warnings.push_back("StoryGateDetector '" + det + "' is not on, shadow or off; using on");
    }

    // Hidden debug flag, not in the default INI: writes one dummy record each time the menu opens.
    cfg.writeTestRecord = readString(file, L"WriteTestRecord", "0") == "1";
    // Hidden style switches, for tuning without a rebuild.
    cfg.plainMenu = readString(file, L"PlainMenu", "0") == "1";
    if (file_has(file, L"FontTitle")) cfg.fontTitle = readString(file, L"FontTitle", "");
    if (file_has(file, L"FontHeader")) cfg.fontHeader = readString(file, L"FontHeader", "");
    if (file_has(file, L"FontBody")) cfg.fontBody = readString(file, L"FontBody", "");

    const std::string level = readString(file, L"LogLevel", "Info");
    const log::Level parsedLevel = log::parseLevel(level, static_cast<log::Level>(-1));
    if (parsedLevel == static_cast<log::Level>(-1))
        cfg.warnings.push_back("LogLevel '" + level + "' is not valid (Error, Warn, Info or Debug); using Info");
    else
        cfg.logLevel = parsedLevel;
    return cfg;
}

std::string keyName(int vk) {
    char buf[16];
    if (vk >= VK_F1 && vk <= VK_F12) std::snprintf(buf, sizeof buf, "F%d", vk - VK_F1 + 1);
    else std::snprintf(buf, sizeof buf, "0x%02X", vk);
    return buf;
}

bool saveConfig(const Config& cfg) {
    const std::wstring file = log::gameDir() + L"Hitchrail.ini";
    std::string text;
    if (FILE* f = _wfopen(file.c_str(), L"rb")) {
        char buf[4096];
        size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) text.append(buf, n);
        std::fclose(f);
    } else {
        text = kDefaultIni;
    }
    char num[32];
    std::snprintf(num, sizeof num, "%.0f", cfg.stableRadius);
    text = ini::setKey(text, "General", "MenuKey", keyName(cfg.menuKey));
    text = ini::setKey(text, "General", "StableRadius", num);
    text = ini::setKey(text, "General", "MaxStoredHorses", std::to_string(cfg.maxHorses));
    text = ini::setKey(text, "General", "ShowPrompt", cfg.showPrompt ? "1" : "0");
    text = ini::setKey(text, "General", "AutoStore", cfg.autoStore ? "1" : "0");
    text = ini::setKey(text, "General", "IgnoreStoryGate", cfg.ignoreStoryGate ? "1" : "0");
    text = ini::setKey(text, "General", "StoryGateDetector", rotation::detectorName(cfg.storyGateDetector));
    text = ini::setKey(text, "General", "Profile", cfg.profile);
    static const char* const kLevels[] = {"Error", "Warn", "Info", "Debug"};
    text = ini::setKey(text, "General", "LogLevel", kLevels[static_cast<int>(cfg.logLevel)]);

    const std::wstring tmp = file + L".tmp";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    if (!f) return false;
    const bool wrote = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    const bool closed = std::fclose(f) == 0;
    if (!wrote || !closed) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

}  // namespace hr
