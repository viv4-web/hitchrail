// Host-side test for the limits and the INI editor. Build and run:
//   g++ -std=c++20 -Isrc tests/settings_test.cpp -o /tmp/settings_test && /tmp/settings_test

#include "IniEdit.h"
#include "Limits.h"
#include "Profile.h"

#include <cstdio>

using namespace hr;

static int g_failed = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

int main() {
    bool ch = false;
    CHECK(limits::snapRadius(30, &ch) == 30 && !ch);
    CHECK(limits::snapRadius(3, &ch) == 5 && ch);
    CHECK(limits::snapRadius(500, &ch) == 50 && ch);
    CHECK(limits::snapRadius(33, &ch) == 35 && ch);
    CHECK(limits::snapRadius(32, &ch) == 30 && ch);
    CHECK(limits::snapMaxHorses(50, &ch) == 50 && !ch);
    CHECK(limits::snapMaxHorses(0, &ch) == 10 && ch);
    CHECK(limits::snapMaxHorses(1000, &ch) == 100 && ch);
    CHECK(limits::snapMaxHorses(44, &ch) == 40 && ch);
    CHECK(limits::snapMaxHorses(45, &ch) == 50 && ch);
    CHECK(limits::validMenuKey(0x76) && limits::validMenuKey(0x7A));
    CHECK(!limits::validMenuKey(0x75) && !limits::validMenuKey(0x7B) && !limits::validMenuKey('K'));

    // Profiles.
    CHECK(profile::slug("Playthrough 2") == "playthrough-2");
    CHECK(profile::slug("  My  Run!! ") == "my-run");
    CHECK(profile::slug("???") == "");
    CHECK(profile::slug("A_b-c") == "a-b-c");
    CHECK(profile::displayName("playthrough-12") == "Playthrough 12");
    CHECK(profile::displayName(profile::slug("Playthrough 3")) == "Playthrough 3");
    CHECK(profile::nextName({}) == "Playthrough 1");
    CHECK(profile::nextName({"playthrough-1"}) == "Playthrough 2");
    CHECK(profile::nextName({"playthrough-1", "playthrough-3"}) == "Playthrough 2");
    CHECK(profile::nextName({"playthrough-2", "x"}) == "Playthrough 1");
    CHECK(profile::slugLess("playthrough-2", "playthrough-10"));
    CHECK(!profile::slugLess("playthrough-10", "playthrough-2"));
    CHECK(limits::kMaxProfiles == 10);

    const std::string src = "; my comment\r\n[General]\r\n; radius note\r\nStableRadius = 30\r\nMyOwnKey=keep me\r\n\r\n[Other]\r\nStableRadius=1\r\n";
    // Replace keeps comments, unknown keys, the other section, and CRLF.
    std::string a = ini::setKey(src, "General", "stableradius", "40");
    CHECK(a.find("StableRadius =40\r\n") != std::string::npos || a.find("StableRadius = 40\r\n") != std::string::npos);
    CHECK(a.find("; my comment\r\n") == 0);
    CHECK(a.find("MyOwnKey=keep me\r\n") != std::string::npos);
    CHECK(a.find("[Other]\r\nStableRadius=1\r\n") != std::string::npos);
    CHECK(a.find("\n") != std::string::npos && a.find("\r\n") != std::string::npos);
    // A commented-out key is not replaced; the new line is added at the end of the section.
    std::string b = ini::setKey("[General]\n; ShowPrompt=0\nA=1\n\n[X]\nB=2\n", "General", "ShowPrompt", "1");
    CHECK(b == "[General]\n; ShowPrompt=0\nA=1\nShowPrompt=1\n\n[X]\nB=2\n");
    // Missing section is created.
    std::string c = ini::setKey("; only a comment\n", "General", "MenuKey", "F8");
    CHECK(c == "; only a comment\n\n[General]\nMenuKey=F8\n");
    // Empty file.
    CHECK(ini::setKey("", "General", "A", "1") == "[General]\nA=1\n");
    // Profile= round-trips and is added to an INI that lacks it.
    std::string d = ini::setKey("[General]\nMenuKey=F7\n", "General", "Profile", "Playthrough 2");
    CHECK(d == "[General]\nMenuKey=F7\nProfile=Playthrough 2\n");
    CHECK(ini::setKey(d, "General", "Profile", "Playthrough 3") == "[General]\nMenuKey=F7\nProfile=Playthrough 3\n");
    // Setting twice is stable.
    CHECK(ini::setKey(ini::setKey(src, "General", "StableRadius", "40"), "General", "StableRadius", "40") == a);

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("settings_test: all checks passed\n");
    return 0;
}
