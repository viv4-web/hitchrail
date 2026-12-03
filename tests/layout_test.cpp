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
    CHECK(estimateTextWidthPx("abcd", 1.0f) == 4 * 32.0f);
    CHECK(estimateTextWidthPx("abcd", 0.5f) == 4 * 16.0f);
    CHECK(estimateTextWidthPx("", 1.0f) == 0.0f);

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("layout_test: all checks passed\n");
    return 0;
}
