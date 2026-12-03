#pragma once
// Profiles: one stable file per playthrough, chosen by the player (the game has no save-slot native).
// A profile is a name; its file is Hitchrail\stable_<slug>.json. Pure code, host-tested (tests/settings_test.cpp).

#include <cctype>
#include <string>
#include <vector>

namespace hr::profile {

// "Playthrough 2" -> "playthrough-2". Lower-case letters and digits; any run of other characters becomes one
// hyphen; no leading or trailing hyphen. Empty if nothing usable is left.
inline std::string slug(const std::string& name) {
    std::string out;
    bool pendingDash = false;
    for (unsigned char c : name) {
        if (std::isalnum(c) && c < 128) {
            if (pendingDash && !out.empty()) out += '-';
            pendingDash = false;
            out += static_cast<char>(std::tolower(c));
        } else {
            pendingDash = true;
        }
    }
    return out;
}

// "playthrough-2" -> "Playthrough 2" (the names Hitchrail creates round-trip exactly).
inline std::string displayName(const std::string& slugText) {
    std::string out;
    bool startOfWord = true;
    for (char c : slugText) {
        if (c == '-') {
            out += ' ';
            startOfWord = true;
        } else {
            out += startOfWord ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
            startOfWord = false;
        }
    }
    return out;
}

// The next automatic name, "Playthrough N", with the smallest N whose slug is not in `existingSlugs`.
inline std::string nextName(const std::vector<std::string>& existingSlugs) {
    for (int n = 1;; ++n) {
        const std::string name = "Playthrough " + std::to_string(n);
        bool used = false;
        for (const std::string& s : existingSlugs)
            if (s == slug(name)) used = true;
        if (!used) return name;
    }
}

// Order slugs so "playthrough-2" comes before "playthrough-10".
inline bool slugLess(const std::string& a, const std::string& b) {
    return a.size() != b.size() ? a.size() < b.size() : a < b;
}

}  // namespace hr::profile
