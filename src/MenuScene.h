#pragma once
// The menu as a list of drawing primitives in design pixels (1080 high, see Layout.h). Pure code: Menu.cpp
// turns the primitives into natives, tests/scene_test.cpp checks that nothing overflows, and
// tools/scene_dump.cpp prints the scene as JSON so a preview PNG can be rendered on any machine.
//
// Text is always one line (the game's text wraps at the screen edge and there is no native to turn that off,
// so every string is fitted to its box using the conservative width estimate in Layout.h, measured on the plain
// text, and hints sit well inside the screen).

#include "Layout.h"
#include "TextMarkup.h"

#include <string>
#include <vector>

namespace hr::scene {

constexpr float kPanelL = 40, kPanelW = 480;       // black panel, full height
constexpr float kColL = 64, kColW = 432;           // content column inside the panel
constexpr float kHeadT = 90, kHeadH = 108;         // header frame
constexpr float kRowT0 = 220, kRowH = 52, kRowGap = 8, kRowPad = 20;
constexpr float kDividerT = 930;
constexpr float kHintRightMargin = 80, kHintBottom = 1010, kHintH = 44, kHintStep = 52, kHintPadX = 18;
constexpr float kLinePx = 64;                      // text line height at scale 1

enum class Kind { Rect, Sprite, Text };
enum class Role { Plain, Title, Header, Body };    // which font face (if one is configured) a text uses

struct Prim {
    Kind kind = Kind::Rect;
    float l = 0, t = 0, w = 0, h = 0;              // bounding box, design px (text: estimated)
    int r = 255, g = 255, b = 255, a = 255;        // colour (sprite: tint)
    int fr = 0, fg = 0, fb = 0, fa = 200;          // sprite fallback rectangle colour
    const char* dict = "";                         // sprite: texture dictionary
    const char* tex = "";                          // sprite: texture name
    std::string text;                              // text: plain text, already fitted to one line
    float scale = 0.4f;                            // text scale
    Role role = Role::Body;
};

struct Row {
    std::string label, value;   // value (if any) is drawn right-aligned
    bool enabled = true;
    bool arrows = true;         // selected value rows get the left/right arrows; lists turn them off
    float fixedScale = 0;       // > 0: label-only rows draw at exactly this scale and are cut with "..." (the Stored horses list), not shrunk
};
// The Stored horses rows: one scale for every row. The longest of the 94 coat labels (44 characters) would need about 0.26 to fit the
// 392 px row, which is hard to read, so rows use 0.36 (32 characters) and longer labels are cut with "...".
constexpr float kStoredRowScale = 0.36f;
struct Hint {
    std::string key, label;
};
struct Model {
    std::string subtitle;
    std::vector<Row> rows;
    int selected = 0;
    std::string description;
    std::vector<Hint> hints;                       // the first is drawn lowest
};

constexpr int kMaxRows = 10;  // rows that fit between the header and the divider (220 + 10 * 60 = 820 < 930)

// First visible row of a list of `count` rows so that `selected` is on screen (kept in the middle where it can be).
inline int firstVisible(int count, int selected) {
    if (count <= kMaxRows) return 0;
    int first = selected - kMaxRows / 2;
    if (first < 0) first = 0;
    if (first > count - kMaxRows) first = count - kMaxRows;
    return first;
}

namespace detail {
inline void rect(std::vector<Prim>& v, float l, float t, float w, float h, int r, int g, int b, int a) {
    Prim p;
    p.kind = Kind::Rect; p.l = l; p.t = t; p.w = w; p.h = h; p.r = r; p.g = g; p.b = b; p.a = a;
    v.push_back(p);
}
inline void sprite(std::vector<Prim>& v, const char* dict, const char* tex, float l, float t, float w, float h, int r, int g, int b, int a,
                   int fr, int fg, int fb, int fa) {
    Prim p;
    p.kind = Kind::Sprite; p.dict = dict; p.tex = tex; p.l = l; p.t = t; p.w = w; p.h = h;
    p.r = r; p.g = g; p.b = b; p.a = a; p.fr = fr; p.fg = fg; p.fb = fb; p.fa = fa;
    v.push_back(p);
}
// Text fitted to maxWidth, left edge at x (align 0), centred on x (1) or ending at x (2).
inline float text(std::vector<Prim>& v, const std::string& raw, float x, float y, float desired, float maxWidth, int align, Role role, int c = 255, int a = 255,
                  float fixedScale = 0) {
    const std::string s = markup::plain(raw);  // no '<' or '>' ever reaches the game by default
    Prim p;
    p.kind = Kind::Text; p.role = role; p.r = p.g = p.b = c; p.a = a;
    if (fixedScale > 0) {
        p.scale = fixedScale;
        p.text = layout::fitTextKeepTail(s, p.scale, maxWidth);
    } else {
        p.scale = layout::fitScale(s.c_str(), desired, maxWidth);
        p.text = layout::fitText(s, p.scale, maxWidth);
    }
    p.w = layout::estimateTextWidthPx(p.text.c_str(), p.scale);
    p.h = p.scale * kLinePx;
    p.l = align == 0 ? x : align == 1 ? x - p.w / 2 : x - p.w;
    p.t = y;
    v.push_back(p);
    return p.w;
}
}  // namespace detail

inline std::vector<Prim> build(const Model& m, const layout::Screen& screen) {
    using namespace detail;
    std::vector<Prim> v;
    rect(v, kPanelL, 0, kPanelW, 1080, 0, 0, 0, 190);

    sprite(v, "generic_textures", "menu_header_1a", kColL, kHeadT, kColW, kHeadH, 255, 255, 255, 255, 20, 20, 20, 200);
    const float center = kColL + kColW / 2, headMax = kColW - 72;
    text(v, "HITCHRAIL", center, kHeadT + 12, 0.62f, headMax, 1, Role::Title);
    text(v, m.subtitle, center, kHeadT + 68, 0.36f, headMax, 1, Role::Header);

    for (size_t i = 0; i < m.rows.size(); ++i) {
        const Row& row = m.rows[i];
        const float t = kRowT0 + (kRowH + kRowGap) * static_cast<float>(i);
        const bool sel = static_cast<int>(i) == m.selected;
        sprite(v, "generic_textures", "selection_box_bg_1d", kColL, t, kColW, kRowH, 12, 12, 12, 215, 25, 25, 25, 215);
        if (sel) {  // red outline box
            rect(v, kColL, t, kColW, 3, 200, 30, 30, 255);
            rect(v, kColL, t + kRowH - 3, kColW, 3, 200, 30, 30, 255);
            rect(v, kColL, t, 3, kRowH, 200, 30, 30, 255);
            rect(v, kColL + kColW - 3, t, 3, kRowH, 200, 30, 30, 255);
        }
        const int c = row.enabled ? 255 : 120;
        const float inner = kColW - 2 * kRowPad;
        if (row.value.empty()) {
            text(v, row.label, kColL + kRowPad, t + 12, 0.42f, inner, 0, Role::Body, c, 255, row.fixedScale);
        } else {
            // Value right-aligned with room for the selection arrows (game sprites, not '<' '>' characters).
            const float arrow = 26, arrowGap = 8;
            const bool arr = sel && row.arrows;
            const float vRight = kColL + kColW - kRowPad - (arr ? arrow + arrowGap : 0);
            const float vw = text(v, row.value, vRight, t + 12, 0.42f, inner * 0.50f, 2, Role::Body, c);
            if (arr) {
                sprite(v, "generic_textures", "selection_arrow_right", kColL + kColW - kRowPad - arrow, t + (kRowH - 26) / 2, arrow, 26, 255, 255, 255, 255, 0, 0, 0, 0);
                sprite(v, "generic_textures", "selection_arrow_left", vRight - vw - arrowGap - arrow, t + (kRowH - 26) / 2, arrow, 26, 255, 255, 255, 255, 0, 0, 0, 0);
            }
            text(v, row.label, kColL + kRowPad, t + 12, 0.42f, inner - vw - 16 - (arr ? 2 * (arrow + arrowGap) : 0), 0, Role::Body, c);
        }
    }

    rect(v, kColL, kDividerT, kColW, 2, 255, 255, 255, 255);
    sprite(v, "menu_textures", "divider_line", kColL, kDividerT, kColW, 4, 255, 255, 255, 255, 255, 255, 255, 255);
    text(v, m.description, kColL + 4, kDividerT + 16, 0.38f, kColW - 8, 0, Role::Body);

    // Hints: one per line, right-aligned, stacked upwards. Each box is sized from its text.
    const float right = screen.designWidth() - kHintRightMargin;
    float top = kHintBottom;
    for (const Hint& h : m.hints) {
        const std::string s = h.label + "  " + h.key;
        const float scale = layout::fitScale(s.c_str(), 0.40f, 320.0f);
        const float w = layout::estimateTextWidthPx(layout::fitText(s, scale, 320.0f).c_str(), scale) + 2 * kHintPadX;
        sprite(v, "generic_textures", "selection_box_bg_1d", right - w, top, w, kHintH, 10, 10, 10, 200, 0, 0, 0, 190);
        text(v, s, right - kHintPadX, top + 9, 0.40f, 320.0f, 2, Role::Body);
        top -= kHintStep;
    }
    return v;
}

// The three-second notice, centred low on the screen, clear of the panel and the hints.
inline std::vector<Prim> buildNotice(const std::string& message, const layout::Screen& screen) {
    using namespace detail;
    std::vector<Prim> v;
    float maxW = screen.designWidth() - 1240.0f;  // box stays right of the panel (+100) and left of the hints
    if (maxW > 900.0f) maxW = 900.0f;
    std::vector<Prim> t;
    text(t, message, 0, 0, 0.42f, maxW - 48, 0, Role::Body);
    const float w = t[0].w + 48;
    const float l = (screen.designWidth() - w) / 2;
    rect(v, l, 930, w, 52, 0, 0, 0, 190);
    t[0].l = l + 24;
    t[0].t = 942;
    v.push_back(t[0]);
    return v;
}

}  // namespace hr::scene
