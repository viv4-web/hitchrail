#pragma once
// Resolution-independent layout. Everything is designed in "design pixels" for a 1080-pixel-high screen
// and converted to the 0..1 screen fractions the draw natives take. Heights scale with the screen height and
// widths with the screen width times its aspect ratio, so shapes keep their proportions: a 432 x 108 frame
// is the same on 1920x1080 and 2560x1440, and does not stretch on an ultrawide. Pure code, host-tested
// (tests/layout_test.cpp).

#include <cstring>
#include <string>

namespace hr::layout {

constexpr float kDesignHeight = 1080.0f;

struct Screen {
    int w = 1920;
    int h = 1080;
    float aspect() const { return h > 0 ? static_cast<float>(w) / static_cast<float>(h) : 16.0f / 9.0f; }
    // Width of the screen in design pixels (1920 for 16:9, 2580 for 21:9).
    float designWidth() const { return kDesignHeight * aspect(); }
};

// Centre-based rectangle in screen fractions, as DRAW_RECT and DRAW_SPRITE want it.
struct Rect {
    float cx, cy, w, h;
};

inline float fx(const Screen& s, float px) { return px / s.designWidth(); }
inline float fy(float px) { return px / kDesignHeight; }

// A rectangle given by its top-left corner and size in design pixels.
inline Rect fromPx(const Screen& s, float left, float top, float wPx, float hPx) {
    return Rect{fx(s, left + wPx / 2), fy(top + hPx / 2), fx(s, wPx), fy(hPx)};
}

// The game has no native to measure text, so alignment and fitting use a deliberately conservative estimate:
// every glyph is taken as kCharPx design pixels wide at text scale 1 (a wide capital in the title font is
// about that; most text is narrower, so fitted text ends up a little short of the edge, never past it).
constexpr float kCharPx = 34.0f;
inline float estimateTextWidthPx(const char* text, float scale) {
    return static_cast<float>(std::strlen(text)) * scale * kCharPx;
}

// Largest scale <= `desired` at which `text` is estimated to fit in `maxWidthPx`, never below `minScale`.
inline float fitScale(const char* text, float desired, float maxWidthPx, float minScale = 0.25f) {
    const float len = static_cast<float>(std::strlen(text));
    if (len <= 0.0f) return desired;
    float s = maxWidthPx / (len * kCharPx);
    if (s > desired) s = desired;
    return s < minScale ? minScale : s;
}

// `text` cut (with "...") so that it fits `maxWidthPx` at `scale` by the same estimate.
inline std::string fitText(const std::string& text, float scale, float maxWidthPx) {
    const size_t maxChars = static_cast<size_t>(maxWidthPx / (scale * kCharPx));
    if (text.size() <= maxChars) return text;
    if (maxChars <= 3) return text.substr(0, maxChars);
    return text.substr(0, maxChars - 3) + "...";
}

// Like fitText, but a trailing " (2)" style counter survives the cut: "American Standardbred - Silver Tail Buckskin (2)" keeps its "(2)" so
// two horses with the same long label stay tell-apart-able.
inline std::string fitTextKeepTail(const std::string& text, float scale, float maxWidthPx) {
    const size_t maxChars = static_cast<size_t>(maxWidthPx / (scale * kCharPx));
    if (text.size() <= maxChars) return text;
    size_t tailAt = std::string::npos;
    if (!text.empty() && text.back() == ')') {
        const size_t open = text.rfind(" (");
        bool digits = open != std::string::npos && open + 3 < text.size();
        for (size_t i = open == std::string::npos ? 0 : open + 2; digits && i + 1 < text.size(); ++i) digits = text[i] >= '0' && text[i] <= '9';
        if (digits) tailAt = open;
    }
    if (tailAt == std::string::npos || tailAt == 0) return fitText(text, scale, maxWidthPx);
    const std::string tail = text.substr(tailAt);
    if (tail.size() + 4 > maxChars) return fitText(text, scale, maxWidthPx);
    return fitText(text.substr(0, tailAt), scale, static_cast<float>(maxChars - tail.size()) * scale * kCharPx) + tail;
}

}  // namespace hr::layout
