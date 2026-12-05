// Host-side test of the appearance helpers. Build and run:
//   g++ -std=c++20 -Isrc tests/appearance_test.cpp -o /tmp/appearance_test && /tmp/appearance_test

#include "Appearance.h"

#include <cstdio>

using namespace hr::appearance;

static int g_failed = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

int main() {
    Asset a;
    a.drawable = 0x11111111; a.albedo = 0x22222222; a.normal = 0x33333333; a.material = 0x44444444; a.palette = 0x55555555;
    a.tint0 = 10; a.tint1 = -1; a.tint2 = 255;
    const std::string e = encode(a);
    CHECK(e == "0x11111111|0x22222222|0x33333333|0x44444444|0x55555555|10,-1,255");
    Asset b;
    CHECK(decode(e, b) && b == a);
    CHECK(!decode("", b) && !decode("0x1|0x2", b) && !decode("0x1|0x2|0x3|0x4|0x5|1,2", b) && !decode("0x1|0x2|0x3|0x4|0x5|1,2,3,4", b));
    CHECK(!decode("zz|0x2|0x3|0x4|0x5|1,2,3", b) && !decode("0x1|0x2|0x3|0x4|0x5|a,b,c", b));
    CHECK(decodeAll({e, "junk", e}).size() == 2);

    Asset c = a;
    c.albedo = 0x99999999;       // another coat texture
    Asset spots = a;
    spots.drawable = 0x7;        // an extra marking layer
    Asset empty;
    CHECK(isEmpty(empty) && !isEmpty(a));

    CHECK(compare({a, c}, {c, a}).same());                  // order does not matter
    CHECK(compare({a, empty}, {a}).same());                 // empty layers are ignored
    Diff d = compare({a}, {c});
    CHECK(!d.same() && d.missing.size() == 1 && d.extra.size() == 1 && d.matched == 0);
    d = compare({a}, {a, spots});
    CHECK(d.matched == 1 && d.extra.size() == 1 && d.missing.empty());
    CHECK(compare({a}, {a}).score() > compare({a}, {a, spots}).score());   // an extra layer scores worse than a clean match
    CHECK(compare({a}, {a, spots}).score() > compare({a}, {c}).score());   // a wrong layer scores worse than an extra one
    CHECK(compare({a, a}, {a}).missing.size() == 1);        // multiset: a repeated layer counts twice
    CHECK(compare({}, {}).same());

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("appearance_test: ok\n");
    return 0;
}
