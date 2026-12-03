#pragma once
// Pure helpers for horse records: model hash <-> text, readable breed labels, dates, ids. No game calls, so it is
// unit-tested on the build host (tests/horse_info_test.cpp).

#include "data/PedModels.h"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace hr::horse {

// "0x2FD9844A" style text for a hash.
inline std::string hashString(unsigned hash) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%08X", hash);
    return b;
}

// Parse "0x..." (or plain hex). False if it is not a hash.
inline bool parseHash(const std::string& text, unsigned& out) {
    if (text.empty()) return false;
    char* end = nullptr;
    const unsigned long long v = std::strtoull(text.c_str(), &end, 16);
    if (end == text.c_str() || *end != '\0' || v > 0xFFFFFFFFull) return false;
    out = static_cast<unsigned>(v);
    return true;
}

// Name of a ped model from the generated table, or nullptr when unknown.
inline const char* pedModelName(unsigned hash) {
    unsigned lo = 0, hi = data::kPedModelCount;
    while (lo < hi) {
        const unsigned mid = lo + (hi - lo) / 2;
        if (data::kPedModels[mid].hash < hash) lo = mid + 1;
        else hi = mid;
    }
    return (lo < data::kPedModelCount && data::kPedModels[lo].hash == hash) ? data::kPedModels[lo].name : nullptr;
}

// "A_C_Horse_TennesseeWalker_Chestnut" -> "Tennessee Walker Chestnut". Unknown models read "Horse 0x...".
inline std::string label(unsigned hash) {
    const char* n = pedModelName(hash);
    if (!n) return "Horse " + hashString(hash);
    std::string s = n;
    for (const char* prefix : {"A_C_Horse_", "A_C_"})
        if (s.rfind(prefix, 0) == 0) {
            s = s.substr(std::string(prefix).size());
            break;
        }
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (c == '_') {
            if (!out.empty() && out.back() != ' ') out += ' ';
            continue;
        }
        const bool upper = c >= 'A' && c <= 'Z', prevLower = i > 0 && s[i - 1] >= 'a' && s[i - 1] <= 'z';
        if (upper && prevLower && !out.empty() && out.back() != ' ') out += ' ';
        out += c;
    }
    return out.empty() ? "Horse " + hashString(hash) : out;
}

// "2026-12-03T22:15:00Z" -> "2026-12-03".
inline std::string dateOnly(const std::string& iso) { return iso.size() >= 10 ? iso.substr(0, 10) : iso; }

// Record id: stamp ("20261203T221500Z" or whatever the caller passes) plus 8 hex digits of `salt`.
inline std::string makeId(const std::string& stamp, unsigned salt) {
    char b[16];
    std::snprintf(b, sizeof b, "%08x", salt);
    return "h-" + stamp + "-" + b;
}

}  // namespace hr::horse
