#pragma once
// Pure helpers for horse records: model hash <-> text, readable breed labels, dates, ids. No game calls, so it is
// unit-tested on the build host (tests/horse_info_test.cpp).

#include "data/PedModels.h"

#include <cstdio>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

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

// A horse's identity for the no-duplicates check: model + outfit + gender + the set of components. Hashes are
// parsed and re-printed, so "0x2fd9844a" and "0X2FD9844A" are the same; components are sorted, so the order the
// game lists them in does not matter. Text that is not a hash is kept as it is (still compared). Two different
// horses of one breed with the same look and tack have the same fingerprint (a known false positive).
inline std::string fingerprint(const std::string& model, const std::string& outfit, bool male, const std::vector<std::string>& components) {
    auto norm = [](const std::string& t) {
        unsigned h = 0;
        return parseHash(t, h) ? hashString(h) : t;
    };
    std::vector<std::string> c;
    for (const std::string& x : components) c.push_back(norm(x));
    std::sort(c.begin(), c.end());
    std::string out = norm(model) + "|" + norm(outfit) + "|" + (male ? "M" : "F") + "|";
    for (size_t i = 0; i < c.size(); ++i) out += (i ? "," : "") + c[i];
    return out;
}

// Short id for a fingerprint (FNV-1a 64, 16 hex digits), for log lines and the record's stats.fingerprint.
inline std::string fingerprintId(const std::string& fingerprintText) {
    std::uint64_t h = 1469598103934665603ull;
    for (unsigned char ch : fingerprintText) {
        h ^= ch;
        h *= 1099511628211ull;
    }
    char b[20];
    std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(h));
    return b;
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
