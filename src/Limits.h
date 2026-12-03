#pragma once
// Hard limits and defaults of the settings that can be changed in the INI or in the in-game Settings menu.
//
// Forks may change these numbers (that is the one place to do it); nothing else needs to change. The INI loader clamps to them (and logs it),
// and the Settings menu steps through exactly these values.

#include <cmath>

namespace hr::limits {

// Stable radius, metres: how close to a stable the menu and the prompt work.
constexpr float kRadiusMin = 5.0f, kRadiusMax = 50.0f, kRadiusStep = 5.0f, kRadiusDefault = 30.0f;

// Most horses the virtual stable keeps. Store is refused with a notice when full.
constexpr int kMaxHorsesMin = 10, kMaxHorsesMax = 100, kMaxHorsesStep = 10, kMaxHorsesDefault = 50;

// Profiles (one stable file per playthrough).
constexpr int kMaxProfiles = 10;
constexpr const char* kDefaultProfile = "Playthrough 1";
constexpr int kProfileNameMax = 24;  // longer names from the INI are cut

// Menu keys offered (virtual-key codes F7 to F11). F6 is the game's photo mode.
constexpr int kMenuKeys[] = {0x76, 0x77, 0x78, 0x79, 0x7A};
constexpr int kMenuKeyCount = 5;
constexpr int kMenuKeyDefault = 0x76;

inline bool validMenuKey(int vk) {
    for (int k : kMenuKeys)
        if (k == vk) return true;
    return false;
}

// Round to the nearest step inside [min, max]. `changed` is set if the value had to move.
inline float snapRadius(float v, bool* changed) {
    float out = std::isnan(v) ? kRadiusDefault : v;
    if (out < kRadiusMin) out = kRadiusMin;
    if (out > kRadiusMax) out = kRadiusMax;
    out = kRadiusMin + std::round((out - kRadiusMin) / kRadiusStep) * kRadiusStep;
    if (changed) *changed = (out != v);
    return out;
}

inline int snapMaxHorses(int v, bool* changed) {
    int out = v;
    if (out < kMaxHorsesMin) out = kMaxHorsesMin;
    if (out > kMaxHorsesMax) out = kMaxHorsesMax;
    out = kMaxHorsesMin + ((out - kMaxHorsesMin + kMaxHorsesStep / 2) / kMaxHorsesStep) * kMaxHorsesStep;
    if (changed) *changed = (out != v);
    return out;
}

}  // namespace hr::limits
