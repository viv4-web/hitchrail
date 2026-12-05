// Host-side test of the spawn-spot rules. Build and run:
//   g++ -std=c++20 -Isrc tests/spawn_test.cpp -o /tmp/spawn_test && /tmp/spawn_test

#include "SpawnSpot.h"

#include <cmath>
#include <cstdio>

using namespace hr::spawn;

static int g_failed = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

int main() {
    // The rot2 roof: floor 116.2, roof 118.7. The roof is rejected, the floor accepted.
    CHECK(!groundOk(118.7f, 116.2f));
    CHECK(groundOk(116.0f, 116.2f) && groundOk(117.5f, 116.2f) && !groundOk(114.0f, 116.2f));
    CHECK(snapOk(10, 10, 11, 11) && !snapOk(10, 10, 14, 10));

    std::vector<Candidate> c = {{0, 0, 0, false}, {5, 0, 0, true}, {3, 0, 0, true}, {1, 0, 0, false}};
    CHECK(pick(c, 0, 0) == 2);            // nearest valid, not nearest overall
    CHECK(pick(c, 10, 0) == 1);
    CHECK(pick({}, 0, 0) == -1);
    CHECK(pick({{1, 1, 1, false}}, 0, 0) == -1);

    const std::vector<Offset> r = ring({3.5f, 5.0f}, 12);
    CHECK(r.size() == 24);
    CHECK(std::fabs(std::hypot(r[0].dx, r[0].dy) - 3.5f) < 0.001f && std::fabs(std::hypot(r[12].dx, r[12].dy) - 5.0f) < 0.001f);
    CHECK(ring({}, 12).empty() && ring({1.0f}, 0).empty());

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("spawn_test: ok\n");
    return 0;
}
