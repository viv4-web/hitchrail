// Host-side test for the layout maths. Build and run:
//   g++ -std=c++20 -Isrc tests/layout_test.cpp -o /tmp/layout_test && /tmp/layout_test

#include "Layout.h"

#include <cmath>
#include <cstdio>
#include <initializer_list>

using namespace hr::layout;

static int g_failed = 0;
static bool near(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) <= eps; }
#define CHECK(cond)                                                \
    do {                                                           \
        if (!(cond)) {                                             \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);    \
            ++g_failed;                                            \
        }                                                          \
    } while (0)

int main() {
    const Screen p1080{1920, 1080}, p1440{2560, 1440}, p720{1280, 720}, uw{3440, 1440};

    // 16:9: identical fractions at every resolution (this is the "scales with resolution" guarantee).
    for (const Screen& s : {p1080, p1440, p720}) {
        CHECK(near(s.aspect(), 16.0f / 9.0f, 1e-4f));
        const Rect frame = fromPx(s, 44, 70, 432, 108);  // the header frame
        CHECK(near(frame.w, 0.225f, 1e-4f));
        CHECK(near(frame.h, 0.1f, 1e-5f));
        CHECK(near(frame.cx, (44 + 216) / 1920.0f, 1e-4f));
        CHECK(near(frame.cy, (70 + 54) / 1080.0f, 1e-5f));
    }

    // 1440p in real pixels: the frame is 432 * 1440/1080 = 576 px wide and 144 px high.
    const Rect f = fromPx(p1440, 44, 70, 432, 108);
    CHECK(near(f.w * p1440.w, 576.0f, 0.1f));
    CHECK(near(f.h * p1440.h, 144.0f, 0.1f));

    // Ultrawide: same pixel shape, so a narrower fraction of the width, same fraction of the height.
    const Rect g = fromPx(uw, 44, 70, 432, 108);
    CHECK(near(g.h, 0.1f, 1e-5f));
    CHECK(g.w < 0.225f);
    CHECK(near(g.w * uw.w / (g.h * uw.h), 4.0f, 0.01f));  // 432 : 108 stays 4 : 1 on screen

    // Square-ness is kept everywhere: a 52 x 52 design box is square in real pixels.
    for (const Screen& s : {p1080, p1440, uw}) {
        const Rect sq = fromPx(s, 0, 0, 52, 52);
        CHECK(near(sq.w * s.w, sq.h * s.h, 0.05f));
    }

    // Bad screen sizes fall back to 16:9 instead of dividing by zero.
    const Screen bad{0, 0};
    CHECK(near(bad.aspect(), 16.0f / 9.0f, 1e-4f));

    // Estimated text width grows with length and scale.
    CHECK(estimateTextWidthPx("abcd", 1.0f) == 4 * kCharPx);
    CHECK(estimateTextWidthPx("abcd", 0.5f) == 2 * kCharPx);
    CHECK(estimateTextWidthPx("", 1.0f) == 0.0f);

    // Fitting: the title must fit inside the 432 px frame (minus margins) and every row inside the panel.
    CHECK(fitScale("HITCHRAIL", 0.62f, 372.0f) <= 0.62f);
    CHECK(estimateTextWidthPx("HITCHRAIL", fitScale("HITCHRAIL", 0.62f, 372.0f)) <= 372.0f + 0.01f);
    CHECK(near(fitScale("HITCHRAIL", 0.30f, 372.0f), 0.30f));                     // already fits: unchanged
    const float longName = fitScale("Horses - A Very Long Profile Name", 0.45f, 372.0f);
    CHECK(longName < 0.45f && longName >= 0.25f);
    CHECK(fitText("short", 0.45f, 372.0f) == "short");
    const std::string cut = fitText("a really quite long profile name that cannot fit", 0.45f, 200.0f);
    CHECK(cut.size() < 48 && cut.size() >= 4 && cut.substr(cut.size() - 3) == "...");
    CHECK(estimateTextWidthPx(cut.c_str(), 0.45f) <= 200.0f + 0.01f);
    CHECK(fitText("abcdef", 1.0f, 2.0f).size() <= 1);

    // Stored horses rows (rc2): fixed scale 0.36 in the 392 px row. The longest coat label is cut with "...", and a "(2)" counter survives.
    const std::string longest = "American Standardbred - Silver Tail Buckskin";
    const std::string cutRow = fitTextKeepTail(longest, 0.36f, 392.0f);
    CHECK(cutRow.size() == 32 && cutRow.substr(cutRow.size() - 3) == "...");
    CHECK(estimateTextWidthPx(cutRow.c_str(), 0.36f) <= 392.0f + 0.01f);
    CHECK(fitTextKeepTail("Belgian - Mealy Chestnut", 0.36f, 392.0f) == "Belgian - Mealy Chestnut");        // 24 chars: fits uncut
    CHECK(fitTextKeepTail("Arabian - White (2)", 0.36f, 392.0f) == "Arabian - White (2)");
    const std::string cutTwo = fitTextKeepTail(longest + " (2)", 0.36f, 392.0f);
    CHECK(cutTwo.size() <= 32 && cutTwo.substr(cutTwo.size() - 4) == " (2)" && cutTwo.find("...") != std::string::npos);
    CHECK(estimateTextWidthPx(cutTwo.c_str(), 0.36f) <= 392.0f + 0.01f);
    CHECK(fitTextKeepTail("no counter at all in this very long label text here", 0.36f, 392.0f) == fitText("no counter at all in this very long label text here", 0.36f, 392.0f));

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("layout_test: all checks passed\n");
    return 0;
}
