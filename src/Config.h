#pragma once
// Hitchrail.ini: read at startup, created with defaults if missing.

#include "Limits.h"
#include "Log.h"
#include "Rotation.h"

#include <string>
#include <vector>

namespace hr {

struct Config {
    int menuKey = limits::kMenuKeyDefault;   // VK_F7 (F6 is the game's photo mode); one of limits::kMenuKeys
    float stableRadius = limits::kRadiusDefault;  // metres, limits::kRadiusMin..Max
    int maxHorses = limits::kMaxHorsesDefault;    // limits::kMaxHorsesMin..Max
    std::string profile = limits::kDefaultProfile;  // active profile name, see Profile.h
    bool showPrompt = true;                  // the "Hitchrail stable" prompt
    bool autoStore = true;                   // store a former saddle horse when the player is more than 50 m away from it
    bool debugMenu = false;                  // DebugMenu=1 in the ini (not in the Settings menu): shows the Debug items and the Ctrl+menu key
    bool ignoreStoryGate = false;            // Debug only (needs DebugMenu=1): ignore the "stables are not open yet" gate (testing)
    rotation::Detector storyGateDetector = rotation::Detector::On;  // StoryGateDetector=on|shadow|off, see Rotation.h; a missing key means on
    bool writeTestRecord = false;            // hidden debug flag, see docs/ARCHITECTURE.md
    bool plainMenu = false;                  // hidden: no game textures and no font tags, plain rectangles
    std::string fontTitle;                   // hidden, opt-in experiment (unverified): game font tag name; empty = plain default font, no markup
    std::string fontHeader;
    std::string fontBody;
    log::Level logLevel = log::Level::Info;  // applies once the log is open (Info unless the ini says otherwise)
    std::vector<std::string> warnings;       // bad values; the caller logs them once the log is open
};

// Reads <gameDir>\Hitchrail.ini (writing the defaults first if the file does not exist).
// Never throws; bad values fall back to the defaults.
Config loadConfig();

// The configuration loaded at startup (defaults until loadConfig has run).
const Config& config();
void setConfig(const Config& cfg);

// Write the user-changeable settings (MenuKey, StableRadius, MaxStoredHorses, ShowPrompt, AutoStore, IgnoreStoryGate, Profile, LogLevel) into
// Hitchrail.ini atomically (temp file + replace), keeping comments and unknown keys. False on failure.
bool saveConfig(const Config& cfg);

// "F7" for VK_F7 and so on; "0x.." for anything else.
std::string keyName(int vk);

// Virtual-key code from "F6", "K", "7" or "0x75"; fallback if it cannot be parsed.
int parseKey(const std::string& text, int fallback);

}  // namespace hr
