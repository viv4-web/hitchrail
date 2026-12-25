#pragma once
// Pure helpers for names and restored state (1.1.0-exp2). No game or Windows calls; unit-tested on the host (tests/namememory_test.cpp).
//
//  - A horse's name is kept per "look fingerprint" (model + sorted asset layers) after the record is dropped on saddling, so a name
//    given at a game stable (or typed in Rename) is not lost while the game owns the horse.
//  - Restored state (cores, health, dirt) and ranks never go above the stored value.

#include "HorseInfo.h"
#include "StorageJson.h"

#include <algorithm>
#include <string>
#include <vector>

namespace hr::names {

inline constexpr int kMaxNameChars = 16;  // the game's rename box allows 16 (exp1 test)
inline constexpr size_t kMaxMemory = 200;

// UTF-8 aware: at most kMaxNameChars code points, no control characters, trimmed, an incomplete trailing sequence dropped.
inline std::string clampName(const std::string& in, int maxChars = kMaxNameChars) {
    std::string out;
    int chars = 0;
    size_t i = 0;
    while (i < in.size() && chars < maxChars) {
        const unsigned char c = static_cast<unsigned char>(in[i]);
        size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (len == 0 || i + len > in.size()) break;  // a stray continuation byte or a cut sequence ends the text
        bool ok = true;
        for (size_t k = 1; k < len; ++k)
            if ((static_cast<unsigned char>(in[i + k]) & 0xC0) != 0x80) ok = false;
        if (!ok) break;
        if (c < 0x20 || c == 0x7F) { ++i; continue; }  // drop control characters
        out.append(in, i, len);
        i += len;
        ++chars;
    }
    const size_t a = out.find_first_not_of(' ');
    if (a == std::string::npos) return "";
    return out.substr(a, out.find_last_not_of(' ') - a + 1);
}

// "Name (Breed - Coat)", or just "Breed - Coat" when the horse has no name.
inline std::string displayLabel(const std::string& givenName, const std::string& breedCoat) {
    return givenName.empty() ? breedCoat : givenName + " (" + breedCoat + ")";
}

// The look fingerprint: the model and the sorted asset-layer texts (Appearance.h encode()), FNV-1a 64 (HorseInfo.h fingerprintId).
// Empty when there is no look to go by (then no name is remembered or recalled).
inline std::string lookFingerprint(const std::string& model, std::vector<std::string> assets) {
    if (assets.empty()) return "";
    std::sort(assets.begin(), assets.end());
    std::string text = model;
    for (const std::string& a : assets) text += "\n" + a;
    return horse::fingerprintId(text);
}

// Remember (or update) the name for a fingerprint. An empty name or fingerprint is ignored. The oldest entry goes when full.
inline bool remember(std::vector<storage::NameEntry>& v, const std::string& fp, const std::string& name) {
    if (fp.empty() || name.empty()) return false;
    for (storage::NameEntry& e : v)
        if (e.fp == fp) {
            if (e.name == name) return false;
            e.name = name;
            return true;
        }
    v.push_back({fp, name});
    if (v.size() > kMaxMemory) v.erase(v.begin());
    return true;
}

inline std::string recall(const std::vector<storage::NameEntry>& v, const std::string& fp) {
    if (fp.empty()) return "";
    for (const storage::NameEntry& e : v)
        if (e.fp == fp) return e.name;
    return "";
}

// The name to store: the game's own name wins; otherwise the remembered one.
inline std::string chooseName(const std::string& gameName, const std::string& remembered) {
    const std::string g = clampName(gameName);
    return g.empty() ? clampName(remembered) : g;
}

// Restored values never go above the stored one nor above the game's maximum, and never below 0.
inline int restoreValue(int stored, int maxAllowed) { return std::max(0, std::min(stored, maxAllowed)); }
inline float restoreDirt(float stored) { return std::max(0.0f, std::min(stored, 1.0f)); }

// Rank clamp: after the game adopts a horse an attribute may sit above the stored rank (exp1: attributes 5 and 6, +2). True when it must come down.
inline bool rankAboveStored(int currentRank, int storedRank) { return currentRank > storedRank; }

}  // namespace hr::names
