#pragma once
// Resolution-independent layout. Everything is designed in "design pixels" for a 1080-pixel-high screen
// and converted to the 0..1 screen fractions the draw natives take. Heights scale with the screen height and
// widths with the screen width times its aspect ratio, so shapes keep their proportions: a 432 x 108 frame
// is the same on 1920x1080 and 2560x1440, and does not stretch on an ultrawide. Pure code, host-tested
// (tests/layout_test.cpp).

#include <cstring>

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

// The game has no native to measure text, so centring and right-aligning use an estimate: an average
// glyph is about half the line height, and a line is about 64 design pixels high at text scale 1.
inline float estimateTextWidthPx(const char* text, float scale) {
    return static_cast<float>(std::strlen(text)) * scale * 32.0f;
}

}  // namespace hr::layout
