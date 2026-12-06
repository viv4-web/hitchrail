// Host-side test of the stable-finding rules. Build and run:
//   g++ -std=c++20 -Isrc tests/stable_rules_test.cpp -o /tmp/stable_rules_test && /tmp/stable_rules_test

#include "StableRules.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace hr;
using namespace hr::stable;

static int g_failed = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++g_failed; } } while (0)

static int indexOf(const char* name) {
    int i = 0;
    for (const data::StableSite& s : data::kStables) {
        if (std::strcmp(s.name, name) == 0) return i;
        ++i;
    }
    return -1;
}

int main() {
    // Table: seven Story Mode stables, nothing else. The old RedM-only Emerald Ranch point (1393, 353) is gone, and there is no Rhodes or Colter.
    CHECK(sizeof(data::kStables) / sizeof(data::kStables[0]) == 7);
    CHECK(indexOf("Rhodes") < 0 && indexOf("Colter") < 0 && indexOf("Beecher's Hope") < 0);
    for (const char* n : {"Valentine", "Strawberry", "Emerald Ranch", "Van Horn", "Saint Denis", "Blackwater", "Tumbleweed"}) CHECK(indexOf(n) >= 0);
    for (const data::StableSite& s : data::kStables) CHECK(!(s.x > 1390.0f && s.x < 1397.0f && s.y > 350.0f && s.y < 356.0f));

    // The player stood at (1218.96, -189.74) next to the Emerald Ranch stable owner (logs/emerald-stable.log): within StableRadius (30 m).
    float d = 0;
    const int i = nearestSite(1218.96f, -189.74f, &d);
    CHECK(i == indexOf("Emerald Ranch"));
    CHECK(d > 0.0f && d < 30.0f);

    // A ped counts: known model, within 250 m of a table point.
    const unsigned kLivery = 0x8649EF17u;
    int site = -1;
    CHECK(pedCounts(kLivery, -364.0f, 796.0f, &site) && site == indexOf("Valentine"));
    CHECK(pedCounts(kLivery, 1211.0f, -190.0f));
    CHECK(pedCounts(kLivery, -364.0f + 240.0f, 796.0f));          // inside the anchor range
    CHECK(!pedCounts(kLivery, -364.0f + 400.0f, 796.0f));         // the same model far from every stable: ignored
    CHECK(!pedCounts(kLivery, 0.0f, 0.0f));                       // nowhere near a stable
    CHECK(!pedCounts(0xA27B73FEu, -364.0f, 796.0f));              // the old wrong guess is not a known model
    CHECK(!pedCounts(0x3F8A66B8u, -364.0f, 796.0f));              // a horse model

    // Searching is only worth it within anchor + search range of a table point.
    CHECK(worthSearching(1218.96f, -189.74f));
    CHECK(worthSearching(1211.55f + 300.0f, -190.84f));
    CHECK(!worthSearching(1211.55f + 400.0f, -190.84f - 400.0f));

    // Prompt distance: the nearer of ped and table point; the table point alone when no ped.
    CHECK(deskDistance(0, 0, false, 100, 100, 3, 4) == 5.0f);
    CHECK(deskDistance(0, 0, true, 6, 8, 30, 40) == 10.0f);       // ped nearer
    CHECK(deskDistance(0, 0, true, 60, 80, 3, 4) == 5.0f);        // table point nearer (the ped wandered off)

    if (g_failed) { std::printf("%d check(s) failed\n", g_failed); return 1; }
    std::printf("stable_rules_test: all checks passed\n");
    return 0;
}
