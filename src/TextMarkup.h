#pragma once
// What actually gets sent to the game as a string. Pure code, host-tested.
//
// The default is plain text: no markup of any kind, so '<' and '>' are removed (a profile name from the INI
// could contain them) and nothing can be printed as a literal tag. Font tags are an opt-in experiment, only
// when a non-empty face name is configured (FontTitle / FontHeader / FontBody in Hitchrail.ini); they are
// unverified, and the M1.3 test showed the game printing them literally.

#include <string>

namespace hr::markup {

inline std::string plain(const std::string& text) {
    std::string out;
    for (char c : text)
        if (c != '<' && c != '>') out += c;
    return out;
}

// `face` empty (the default) or `forcePlain`: plain text. Otherwise wrapped in a font tag.
inline std::string apply(const std::string& text, const std::string& face, bool forcePlain) {
    if (forcePlain || face.empty()) return plain(text);
    return "<FONT FACE='" + plain(face) + "'>" + plain(text) + "</FONT>";
}

}  // namespace hr::markup
