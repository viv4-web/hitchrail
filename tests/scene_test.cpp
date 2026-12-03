// Host-side test: the menu scene never overflows and never contains markup by default. Build and run:
//   g++ -std=c++20 -Isrc tests/scene_test.cpp -o /tmp/scene_test && /tmp/scene_test

#include "Config.h"
#include "MenuScene.h"
#include "TextMarkup.h"

#include <cstdio>
#include <initializer_list>

using namespace hr;

static int g_failed = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);              \
            ++g_failed;                                                      \
        }                                                                    \
    } while (0)

static bool inside(const scene::Prim& p, float l, float t, float r, float b) {
    return p.l >= l - 0.01f && p.t >= t - 0.01f && p.l + p.w <= r + 0.01f && p.t + p.h <= b + 0.01f;
}

static void checkScene(const layout::Screen& s, const scene::Model& m, const char* label) {
    const auto prims = scene::build(m, s);
    std::vector<const scene::Prim*> hints;
    int texts = 0;
    for (const scene::Prim& p : prims) {
        if (p.kind != scene::Kind::Text) {
            // Every box stays on the screen.
            if (!(p.l >= -0.01f && p.t >= -0.01f && p.l + p.w <= s.designWidth() + 0.01f && p.t + p.h <= 1080.01f)) {
                std::printf("FAIL %s: box off screen %.0f,%.0f %.0fx%.0f\n", label, p.l, p.t, p.w, p.h);
                ++g_failed;
            }
            continue;
        }
        ++texts;
        // No markup in any drawn string with the default (empty) font faces.
        const std::string drawn = markup::apply(p.text, "", false);
        if (p.text.find('<') != std::string::npos || p.text.find('>') != std::string::npos) {
            std::printf("FAIL %s: raw scene text has markup characters\n", label);
            ++g_failed;
        }
        if (drawn.find('<') != std::string::npos || drawn.find('>') != std::string::npos) {
            std::printf("FAIL %s: markup in drawn string '%s'\n", label, drawn.c_str());
            ++g_failed;
        }
        if (p.text.empty()) continue;
        // Everything stays inside the panel (left column) or, for hints, inside the screen.
        const bool inPanel = inside(p, scene::kColL, 0, scene::kColL + scene::kColW, 1080);
        const bool isHint = p.t >= 900 && p.l > scene::kPanelL + scene::kPanelW;
        if (!inPanel && !isHint) {
            std::printf("FAIL %s: text '%s' outside the panel (l=%.0f w=%.0f t=%.0f)\n", label, p.text.c_str(), p.l, p.w, p.t);
            ++g_failed;
        }
        if (isHint) {
            hints.push_back(&p);
            if (p.l + p.w > s.designWidth() - 40) {
                std::printf("FAIL %s: hint '%s' too close to the screen edge\n", label, p.text.c_str());
                ++g_failed;
            }
        }
    }
    // Title and subtitle inside the header frame.
    for (const scene::Prim& p : prims)
        if (p.kind == scene::Kind::Text && p.t >= scene::kHeadT && p.t < scene::kHeadT + scene::kHeadH)
            if (!inside(p, scene::kColL + 8, scene::kHeadT, scene::kColL + scene::kColW - 8, scene::kHeadT + scene::kHeadH)) {
                std::printf("FAIL %s: header text '%s' outside the frame\n", label, p.text.c_str());
                ++g_failed;
            }
    // Rows: text inside its row box. Hints: pairwise disjoint.
    for (size_t i = 0; i < m.rows.size(); ++i) {
        const float t = scene::kRowT0 + (scene::kRowH + scene::kRowGap) * static_cast<float>(i);
        for (const scene::Prim& p : prims)
            if (p.kind == scene::Kind::Text && p.t >= t && p.t < t + scene::kRowH && p.l < scene::kColL + scene::kColW && p.t < scene::kDividerT)
                if (!inside(p, scene::kColL, t, scene::kColL + scene::kColW, t + scene::kRowH)) {
                    std::printf("FAIL %s: row %zu text '%s' outside its row\n", label, i, p.text.c_str());
                    ++g_failed;
                }
    }
    for (size_t a = 0; a < hints.size(); ++a)
        for (size_t b = a + 1; b < hints.size(); ++b) {
            const bool overlap = hints[a]->l < hints[b]->l + hints[b]->w && hints[b]->l < hints[a]->l + hints[a]->w &&
                                 hints[a]->t < hints[b]->t + hints[b]->h && hints[b]->t < hints[a]->t + hints[a]->h;
            if (overlap) {
                std::printf("FAIL %s: hints overlap\n", label);
                ++g_failed;
            }
        }
    CHECK(texts > 0);
}

int main() {
    // Worst cases: long profile name, long values, three hints.
    scene::Model main;
    main.subtitle = "Horses - Playthrough <b>10</b> with a very long name";
    for (const char* l : {"Store current horse", "Stored horses (100 of 100)", "Settings", "Close"}) main.rows.push_back({l, "", true});
    main.rows[0].enabled = false;
    main.description = "Store the horse you're riding, even with a long description here.";
    main.hints = {{"Esc", "Back"}, {"Enter", "Select"}};

    scene::Model settings;
    settings.subtitle = "Settings";
    settings.rows = {{"Profile", "Playthrough 10", true}, {"Stable radius", "50 m", true}, {"Max stored horses", "100", true},
                     {"Menu key", "F10", true}, {"Stablehand prompt", "Off", true}, {"Log level", "Debug", true}};
    settings.description = "Start a fresh stable for a new playthrough.";
    settings.hints = {{"Esc", "Cancel"}, {"Enter", "Save"}, {"Left/Right", "Change"}};

    // M2 screens: a full list page (long names, dates, no arrows), the detail screen and both confirmations.
    scene::Model list;
    list.subtitle = "Stored horses 100 of 100";
    for (int i = 0; i < scene::kMaxRows; ++i) list.rows.push_back({"Tennessee Walker Chestnut Extra Long Name", "2026-12-03", true, false});
    list.description = "Tennessee Walker Chestnut, stored 2026-12-03";
    list.hints = {{"Esc", "Back"}, {"Enter", "Select"}};
    scene::Model detail;
    detail.subtitle = "Tennessee Walker Chestnut Extra Long Name";
    detail.rows = {{"Retrieve", "", true, false}, {"Release", "", true, false}, {"Back", "", true, false}};
    detail.description = "Bring Tennessee Walker Chestnut Extra Long Name out next to you.";
    detail.hints = list.hints;
    scene::Model confirm;
    confirm.subtitle = "Release Tennessee Walker Chestnut Extra Long Name?";
    confirm.rows = {{"No, keep it", "", true, false}, {"Yes, release it", "", true, false}};
    confirm.description = "Your horse is stored first, then Tennessee Walker Chestnut Extra Long Name comes out.";
    confirm.hints = list.hints;

    // The visible window always contains the selection and never runs past the list.
    for (int n = 0; n <= 100; ++n)
        for (int sel = 0; sel < n; ++sel) {
            const int first = scene::firstVisible(n, sel);
            CHECK(first >= 0 && sel >= first && sel < first + scene::kMaxRows && (n <= scene::kMaxRows ? first == 0 : first + scene::kMaxRows <= n));
        }

    for (const layout::Screen& s : {layout::Screen{1920, 1080}, layout::Screen{2560, 1440}, layout::Screen{3440, 1440}, layout::Screen{1280, 720}}) {
        for (int sel = 0; sel < 4; ++sel) {
            main.selected = sel;
            checkScene(s, main, "main");
        }
        for (int sel = 0; sel < 6; ++sel) {
            settings.selected = sel;
            checkScene(s, settings, "settings");
        }
        for (int sel = 0; sel < scene::kMaxRows; ++sel) {
            list.selected = sel;
            checkScene(s, list, "list");
        }
        for (int sel = 0; sel < 3; ++sel) {
            detail.selected = sel;
            checkScene(s, detail, "detail");
        }
        for (int sel = 0; sel < 2; ++sel) {
            confirm.selected = sel;
            checkScene(s, confirm, "confirm");
        }
        // Notice stays clear of the panel and the hints.
        for (const char* msg : {"Settings saved", "Not during a mission", "Go to a stable (nearest: Valentine, 143 m) and some more words here"}) {
            const auto n = scene::buildNotice(msg, s);
            for (const scene::Prim& p : n) {
                CHECK(p.l >= scene::kPanelL + scene::kPanelW + 100 - 0.01f);
                CHECK(p.l + p.w <= s.designWidth() - 460);
            }
        }
    }

    // Defaults: no font faces configured, so nothing is ever sent as markup.
    const hr::Config defaults;
    CHECK(defaults.fontTitle.empty() && defaults.fontHeader.empty() && defaults.fontBody.empty());
    CHECK(!defaults.plainMenu);  // plain text comes from the empty faces, not from a switch
    CHECK(markup::apply("HITCHRAIL", defaults.fontTitle, defaults.plainMenu) == "HITCHRAIL");

    // Markup: the default sends plain text only; tags only for an explicit face.
    CHECK(markup::apply("HITCHRAIL", "", false) == "HITCHRAIL");
    CHECK(markup::apply("Bob <b>'s</b> Run", "", false) == "Bob b's/b Run");
    CHECK(markup::apply("x", "$body", true) == "x");
    CHECK(markup::apply("x", "$body", false) == "<FONT FACE='$body'>x</FONT>");
    CHECK(markup::apply("<x>", "$body", false) == "<FONT FACE='$body'>x</FONT>");

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("scene_test: all checks passed\n");
    return 0;
}
