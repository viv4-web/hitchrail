#pragma once
// Pure helpers for the 1.1.0-exp1 probes (NameProbe.cpp). No game or Windows calls, so they are unit-tested on the build host
// (tests/probe_test.cpp).

#include <cstdio>
#include <string>

namespace hr::probe {

// Face feature of a horse's sex. The RDR3 DB comment says 0.0 = female, 1.0 = male, but the exp1 test (logs/exp1-test.log, 3 mares, 5+ stallions,
// all consistent) READ it the other way round: IS_PED_MALE=0 -> 1.000, IS_PED_MALE=1 -> 0.000. So 1.0 = female, 0.0 = male. Writing it is
// verified in exp2.
inline constexpr int kSexFeature = 0xA28B;
inline constexpr float kSexFemale = 1.0f;
inline constexpr float kSexMale = 0.0f;
inline constexpr float sexValue(bool male) { return male ? kSexMale : kSexFemale; }

// The horse body morphs of the "MetaPedExpression" list linked from the same DB entry (decimal ids as published there). exp1 only READS
// them (the idea: a horse's exact look may include size, muscles and so on, not just the coat).
struct Expression {
    int id;
    const char* label;
};
inline constexpr Expression kHorseMorphs[] = {
    {10726, "body size"},       {3015, "muscles"},        {18278, "belly size/y"},   {60649, "belly x"},        {42991, "neck base height"},
    {26839, "neck thickness"},  {15833, "shoulder height"}, {41478, "back/chest width"}, {62347, "butt size"},   {11904, "rear back height"},
    {36550, "thighs"},          {8420, "front legs"},     {16934, "hind legs"},      {60975, "ankles"},         {39436, "hooves"},
    {48003, "head size"},       {1589, "under jaw sagging"}, {62196, "nose bridge depth"}, {52553, "(unnamed 52553)"}, {3437, "(unnamed 3437)"},
    {9584, "(unnamed 9584)"},   {16009, "(unnamed 16009)"}, {38169, "(unnamed 38169)"}, {9586, "(unnamed 9586)"},
};
inline constexpr int kHorseMorphCount = static_cast<int>(sizeof kHorseMorphs / sizeof kHorseMorphs[0]);

// UPDATE_ONSCREEN_KEYBOARD status codes (RDR3 native DB comment).
inline const char* keyboardStatusName(int status) {
    switch (status) {
        case 0: return "editing";
        case 1: return "finished";
        case 2: return "cancelled";
        case 3: return "not active";
    }
    return "unknown";
}

// Space-separated hex of every byte: "48 69". Shows exactly what the game's keyboard returned (encoding of non-ASCII characters).
inline std::string hexBytes(const std::string& s) {
    std::string out;
    char b[4];
    for (size_t i = 0; i < s.size(); ++i) {
        std::snprintf(b, sizeof b, "%02X", static_cast<unsigned char>(s[i]));
        if (i) out += ' ';
        out += b;
    }
    return out;
}

// Number of UTF-8 code points (continuation bytes 10xxxxxx are not counted). Not a validity check.
inline int codePoints(const std::string& s) {
    int n = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80) ++n;
    return n;
}

// The text in quotes with control characters and quotes escaped, so a log line stays one line.
inline std::string quoted(const std::string& s) {
    std::string out = "\"";
    char b[8];
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += static_cast<char>(c);
        } else if (c < 0x20 || c == 0x7F) {
            std::snprintf(b, sizeof b, "\\x%02X", c);
            out += b;
        } else {
            out += static_cast<char>(c);
        }
    }
    return out + "\"";
}

}  // namespace hr::probe
