#pragma once
// Hitchrail.ini: read at startup, created with defaults if missing.

#include "Log.h"

#include <string>
#include <vector>

namespace hr {

struct Config {
    int menuKey = 0x75;                      // VK_F6
    log::Level logLevel = log::Level::Info;  // applies once the log is open
    std::vector<std::string> warnings;       // bad values; the caller logs them once the log is open
};

// Reads <gameDir>\Hitchrail.ini (writing the defaults first if the file does not exist).
// Never throws; bad values fall back to the defaults.
Config loadConfig();

// Virtual-key code from "F6", "K", "7" or "0x75"; fallback if it cannot be parsed.
int parseKey(const std::string& text, int fallback);

}  // namespace hr
