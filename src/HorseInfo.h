#pragma once
// Pure helpers for horse records: model hash <-> text, readable breed labels, dates, ids. No game calls, so it is
// unit-tested on the build host (tests/horse_info_test.cpp).

#include "data/PedModels.h"

#include <cstdio>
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

// ---- Coat labels ("Morgan - Bay") ------------------------------------------------------------------------------------------------
// The game's horse models are named <breed>_<coat> (A_C_Horse_Morgan_Bay), so the readable coat comes from the model-hash table above:
// the breed from a small display-name table, the coat from the rest of the name split into words. A model whose breed is not in the
// table, or that has no coat part, reads as the breed only (or as label() when even the breed is unknown). Separator is plain ASCII on
// purpose: the menu text path is not verified for other characters (change kCoatSeparator to try a middle dot).
inline constexpr const char* kCoatSeparator = " - ";

struct BreedName {
    const char* key;  // lowercase, as it appears after "A_C_Horse_"
    const char* display;
};
inline constexpr BreedName kBreeds[] = {
    {"americanpaint", "American Paint"}, {"americanstandardbred", "American Standardbred"}, {"andalusian", "Andalusian"},
    {"appaloosa", "Appaloosa"}, {"arabian", "Arabian"}, {"ardennes", "Ardennes"}, {"belgian", "Belgian"}, {"breton", "Breton"},
    {"criollo", "Criollo"}, {"dutchwarmblood", "Dutch Warmblood"}, {"hungarianhalfbred", "Hungarian Halfbred"},
    {"kentuckysaddle", "Kentucky Saddler"}, {"kladruber", "Kladruber"}, {"missourifoxtrotter", "Missouri Fox Trotter"},
    {"morgan", "Morgan"}, {"mustang", "Mustang"}, {"nokota", "Nokota"}, {"shire", "Shire"}, {"suffolkpunch", "Suffolk Punch"},
    {"tennesseewalker", "Tennessee Walker"}, {"thoroughbred", "Thoroughbred"}, {"turkoman", "Turkoman"},
};

// "RedChestnut" -> "Red Chestnut", "BLACK" -> "Black", "Greyovero" -> "Grey Overo".
inline std::string coatWords(const std::string& raw) {
    if (raw == "Greyovero") return "Grey Overo";
    std::string out;
    bool allUpper = !raw.empty();
    for (char c : raw)
        if (c >= 'a' && c <= 'z') allUpper = false;
    for (size_t i = 0; i < raw.size(); ++i) {
        char c = raw[i];
        if (c == '_') {
            if (!out.empty() && out.back() != ' ') out += ' ';
            continue;
        }
        const bool upper = c >= 'A' && c <= 'Z', prevLower = i > 0 && raw[i - 1] >= 'a' && raw[i - 1] <= 'z';
        if (upper && prevLower && !out.empty() && out.back() != ' ') out += ' ';
        if (allUpper && upper && !out.empty() && out.back() != ' ') c = static_cast<char>(c + 32);  // BLACK -> Black
        out += c;
    }
    return out;
}

// "Morgan - Bay" for a horse model hash; see the block comment above for the fallbacks.
inline std::string coatLabel(unsigned hash) {
    const char* n = pedModelName(hash);
    if (!n) return label(hash);
    std::string s = n;
    const std::string prefix = "A_C_Horse_";
    if (s.size() <= prefix.size()) return label(hash);
    for (size_t i = 0; i < prefix.size(); ++i)
        if ((s[i] | 0x20) != (prefix[i] | 0x20)) return label(hash);
    s = s.substr(prefix.size());
    const size_t us = s.find('_');
    std::string breedKey = us == std::string::npos ? s : s.substr(0, us);
    std::string coat = us == std::string::npos ? std::string() : s.substr(us + 1);
    for (char& c : breedKey) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    const char* breed = nullptr;
    for (const BreedName& b : kBreeds)
        if (breedKey == b.key) breed = b.display;
    if (!breed) return label(hash);
    if (coat.size() > 3 && coat.compare(coat.size() - 3, 3, "_PC") == 0) coat.resize(coat.size() - 3);  // "_PC" marks a PC-only variant
    const std::string words = coatWords(coat);
    return words.empty() ? std::string(breed) : std::string(breed) + kCoatSeparator + words;
}

// Labels for a list of stored horses: the second horse with the same label reads "<label> (2)", the third "(3)", and so on.
inline std::vector<std::string> uniqueLabels(const std::vector<std::string>& labels) {
    std::vector<std::string> out;
    out.reserve(labels.size());
    for (size_t i = 0; i < labels.size(); ++i) {
        int n = 1;
        for (size_t j = 0; j < i; ++j)
            if (labels[j] == labels[i]) ++n;
        out.push_back(n == 1 ? labels[i] : labels[i] + " (" + std::to_string(n) + ")");
    }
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
