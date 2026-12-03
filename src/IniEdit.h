#pragma once
// Minimal INI text editing that keeps everything it does not touch: comments, blank lines, unknown keys,
// key order and the file's line endings. Pure code, host-tested (tests/settings_test.cpp).

#include <cctype>
#include <string>
#include <vector>

namespace hr::ini {

namespace detail {
inline std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
inline std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}  // namespace detail

// Set `key=value` inside `[section]`. Replaces the first uncommented `key = ...` line of that section
// (keeping the key as written); otherwise adds the line at the end of the section; creates the section at
// the end of the file if it does not exist.
inline std::string setKey(const std::string& text, const std::string& section, const std::string& key, const std::string& value) {
    const bool crlf = text.find("\r\n") != std::string::npos;
    const std::string eol = crlf ? "\r\n" : "\n";
    std::vector<std::string> lines;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t nl = text.find('\n', pos);
        std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
        if (nl == std::string::npos) break;
        pos = nl + 1;
    }

    const std::string wantSection = detail::lower(section), wantKey = detail::lower(key);
    int inSection = -1, sectionEnd = -1;  // sectionEnd: index after the last non-blank line of the section
    bool in = false;
    for (size_t i = 0; i < lines.size(); ++i) {
        const std::string t = detail::trim(lines[i]);
        if (!t.empty() && t[0] == '[') {
            if (in) break;
            const size_t close = t.find(']');
            in = close != std::string::npos && detail::lower(t.substr(1, close - 1)) == wantSection;
            if (in) {
                inSection = static_cast<int>(i);
                sectionEnd = static_cast<int>(i) + 1;
            }
            continue;
        }
        if (!in) continue;
        if (!t.empty()) sectionEnd = static_cast<int>(i) + 1;
        if (t.empty() || t[0] == ';' || t[0] == '#') continue;
        const size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        if (detail::lower(detail::trim(t.substr(0, eq))) == wantKey) {
            const size_t lead = lines[i].find_first_not_of(" \t");
            const size_t eqRaw = lines[i].find('=');
            lines[i] = lines[i].substr(0, eqRaw + 1) + value;
            (void)lead;
            std::string out;
            for (const std::string& l : lines) out += l + eol;
            return out;
        }
    }
    const std::string add = key + "=" + value;
    if (inSection >= 0) {
        lines.insert(lines.begin() + sectionEnd, add);
    } else {
        if (!lines.empty() && !detail::trim(lines.back()).empty()) lines.push_back("");
        lines.push_back("[" + section + "]");
        lines.push_back(add);
    }
    std::string out;
    for (const std::string& l : lines) out += l + eol;
    return out;
}

}  // namespace hr::ini
