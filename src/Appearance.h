#pragma once
// The exact look of a horse: its meta-ped asset layers. A record's `components` list (shop items) was not enough: the
// stored Arabian White had one component, and a take-out gave it a random coat. Each asset layer is
// drawable / albedo / normal / material (GET_META_PED_ASSET_GUIDS) plus palette and three tints (GET_META_PED_ASSET_TINT);
// together they define the coat, markings, mane and tail. No game calls here, so it is unit-tested on the host
// (tests/appearance_test.cpp).

#include "HorseInfo.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace hr::appearance {

struct Asset {
    unsigned drawable = 0, albedo = 0, normal = 0, material = 0, palette = 0;
    int tint0 = 0, tint1 = 0, tint2 = 0;
    bool operator==(const Asset& o) const {
        return drawable == o.drawable && albedo == o.albedo && normal == o.normal && material == o.material && palette == o.palette && tint0 == o.tint0 &&
               tint1 == o.tint1 && tint2 == o.tint2;
    }
};

// "0xDRAWABLE|0xALBEDO|0xNORMAL|0xMATERIAL|0xPALETTE|t0,t1,t2"
inline std::string encode(const Asset& a) {
    return horse::hashString(a.drawable) + "|" + horse::hashString(a.albedo) + "|" + horse::hashString(a.normal) + "|" + horse::hashString(a.material) + "|" +
           horse::hashString(a.palette) + "|" + std::to_string(a.tint0) + "," + std::to_string(a.tint1) + "," + std::to_string(a.tint2);
}

inline bool decode(const std::string& text, Asset& out) {
    std::vector<std::string> f;
    size_t start = 0;
    for (size_t i = 0; i <= text.size(); ++i)
        if (i == text.size() || text[i] == '|') {
            f.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    if (f.size() != 6) return false;
    Asset a;
    if (!horse::parseHash(f[0], a.drawable) || !horse::parseHash(f[1], a.albedo) || !horse::parseHash(f[2], a.normal) || !horse::parseHash(f[3], a.material) ||
        !horse::parseHash(f[4], a.palette))
        return false;
    int* tints[3] = {&a.tint0, &a.tint1, &a.tint2};
    const std::string& t = f[5];
    size_t pos = 0;
    for (int k = 0; k < 3; ++k) {
        char* end = nullptr;
        const long v = std::strtol(t.c_str() + pos, &end, 10);
        if (end == t.c_str() + pos) return false;
        *tints[k] = static_cast<int>(v);
        pos = static_cast<size_t>(end - t.c_str());
        if (k < 2) {
            if (pos >= t.size() || t[pos] != ',') return false;
            ++pos;
        }
    }
    if (pos != t.size()) return false;
    out = a;
    return true;
}

inline std::vector<Asset> decodeAll(const std::vector<std::string>& texts) {
    std::vector<Asset> out;
    for (const std::string& t : texts) {
        Asset a;
        if (decode(t, a)) out.push_back(a);
    }
    return out;
}

// Layers with an empty drawable carry no look (empty slots): never stored, never compared.
inline bool isEmpty(const Asset& a) { return a.drawable == 0 && a.albedo == 0 && a.normal == 0 && a.material == 0; }

// Compare as multisets (the order the game lists layers in does not matter).
struct Diff {
    std::vector<std::string> missing;  // stored, but not on the live horse
    std::vector<std::string> extra;    // on the live horse, but not stored
    int matched = 0;
    bool same() const { return missing.empty() && extra.empty(); }
    int score() const { return matched * 2 - static_cast<int>(extra.size()) - static_cast<int>(missing.size()); }
};

inline Diff compare(const std::vector<Asset>& stored, const std::vector<Asset>& live) {
    Diff d;
    std::vector<std::string> s, l;
    for (const Asset& a : stored)
        if (!isEmpty(a)) s.push_back(encode(a));
    for (const Asset& a : live)
        if (!isEmpty(a)) l.push_back(encode(a));
    std::sort(s.begin(), s.end());
    std::sort(l.begin(), l.end());
    size_t i = 0, j = 0;
    while (i < s.size() && j < l.size()) {
        if (s[i] == l[j]) { ++d.matched; ++i; ++j; }
        else if (s[i] < l[j]) d.missing.push_back(s[i++]);
        else d.extra.push_back(l[j++]);
    }
    while (i < s.size()) d.missing.push_back(s[i++]);
    while (j < l.size()) d.extra.push_back(l[j++]);
    return d;
}

}  // namespace hr::appearance
