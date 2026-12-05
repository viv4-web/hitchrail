// Host-side test of the pure horse-record helpers. Build and run:
//   g++ -std=c++20 -Isrc tests/horse_info_test.cpp -o /tmp/horse_info_test && /tmp/horse_info_test

#include "HorseInfo.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace hr;

static int g_failed = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);              \
            ++g_failed;                                                      \
        }                                                                    \
    } while (0)

int main() {
    // The table is sorted and has no duplicate hashes (binary search depends on it).
    for (unsigned i = 1; i < data::kPedModelCount; ++i) CHECK(data::kPedModels[i - 1].hash < data::kPedModels[i].hash);

    // The three horses from the M1.5 ped dump, and the stable-hand model.
    CHECK(std::strcmp(horse::pedModelName(0x2FD9844Au), "A_C_Horse_Shire_RavenBlack") == 0);
    CHECK(std::strcmp(horse::pedModelName(0xC8DA3400u), "A_C_Horse_Arabian_White") == 0);
    CHECK(std::strcmp(horse::pedModelName(0x400B3937u), "A_C_Horse_TennesseeWalker_Chestnut") == 0);
    CHECK(std::strcmp(horse::pedModelName(0xA27B73FEu), "U_M_M_BwmStablehand_01") == 0);
    CHECK(std::strcmp(horse::pedModelName(0x8649EF17u), "S_M_M_LiveryWorker_01") == 0);
    CHECK(horse::pedModelName(0x12345678u) == nullptr);

    CHECK(horse::label(0x2FD9844Au) == "Shire Raven Black");
    CHECK(horse::label(0xC8DA3400u) == "Arabian White");
    CHECK(horse::label(0x400B3937u) == "Tennessee Walker Chestnut");
    CHECK(horse::label(0x12345678u) == "Horse 0x12345678");

    // Every horse model gets a non-empty label without underscores.
    for (unsigned i = 0; i < data::kPedModelCount; ++i) {
        if (std::strncmp(data::kPedModels[i].name, "A_C_Horse_", 10) != 0) continue;
        const std::string l = horse::label(data::kPedModels[i].hash);
        CHECK(!l.empty() && l.find('_') == std::string::npos && l.find("  ") == std::string::npos && l[0] != ' ' && l.back() != ' ');
    }

    unsigned h = 0;
    CHECK(horse::parseHash("0x2FD9844A", h) && h == 0x2FD9844Au);
    CHECK(horse::parseHash("2fd9844a", h) && h == 0x2FD9844Au);
    CHECK(!horse::parseHash("", h) && !horse::parseHash("0x", h) && !horse::parseHash("zz", h) && !horse::parseHash("0x1FFFFFFFF", h));
    CHECK(horse::hashString(0xABu) == "0x000000AB");
    CHECK(horse::hashString(0xDEADBEEFu) == "0xDEADBEEF");

    CHECK(horse::dateOnly("2026-12-03T22:15:00Z") == "2026-12-03");
    CHECK(horse::dateOnly("bad") == "bad");
    CHECK(horse::makeId("20261203T221500Z", 0xABCu) == "h-20261203T221500Z-00000abc");

    // Fingerprint: order and hash case do not matter; model, outfit, gender and components do.
    {
        const std::vector<std::string> a = {"0xAAAA0001", "0xBBBB0002", "0x0000CCCC"};
        const std::vector<std::string> shuffled = {"0x0000cccc", "0XAAAA0001", "0xbbbb0002"};
        const std::string f = horse::fingerprint("0x2FD9844A", "0x11111111", true, a);
        CHECK(f == horse::fingerprint("0x2fd9844a", "0x11111111", true, shuffled));
        CHECK(f == "0x2FD9844A|0x11111111|M|0x0000CCCC,0xAAAA0001,0xBBBB0002");
        CHECK(f != horse::fingerprint("0xC8DA3400", "0x11111111", true, a));
        CHECK(f != horse::fingerprint("0x2FD9844A", "0x22222222", true, a));
        CHECK(f != horse::fingerprint("0x2FD9844A", "0x11111111", false, a));
        CHECK(f != horse::fingerprint("0x2FD9844A", "0x11111111", true, {"0xAAAA0001", "0xBBBB0002"}));
        CHECK(f != horse::fingerprint("0x2FD9844A", "0x11111111", true, {"0xAAAA0001", "0xBBBB0002", "0x0000CCCD"}));
        CHECK(horse::fingerprint("0x2FD9844A", "", true, {}) == "0x2FD9844A||M|");
        CHECK(horse::fingerprintId(f) == horse::fingerprintId(horse::fingerprint("0x2fd9844a", "0x11111111", true, shuffled)));
        CHECK(horse::fingerprintId(f) != horse::fingerprintId(horse::fingerprint("0x2FD9844A", "0x22222222", true, a)));
        CHECK(horse::fingerprintId(f).size() == 16);
    }

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("horse_info_test: ok\n");
    return 0;
}
