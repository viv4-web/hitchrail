#include "NameMemory.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace hr;

static int g_fail = 0;
#define CHECK(c)                                             \
    do {                                                     \
        if (!(c)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #c); \
            ++g_fail;                                        \
        }                                                    \
    } while (0)

int main() {
    // clampName: 16 characters, UTF-8 aware, controls dropped, trimmed
    CHECK(names::clampName("Bella") == "Bella");
    CHECK(names::clampName("  Bella  ") == "Bella");
    CHECK(names::clampName("ABCDEFGHIJKLMNOPQRS") == "ABCDEFGHIJKLMNOP");
    CHECK(names::clampName("\xC3\xA5sa-Bj\xC3\xB6rk") == "\xC3\xA5sa-Bj\xC3\xB6rk");              // åsa-Björk, 9 characters, 11 bytes
    CHECK(names::clampName("\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5") ==
          "\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5\xC3\xA5");  // 18 -> 16, never mid-character
    CHECK(names::clampName("ab\ncd") == "abcd");
    CHECK(names::clampName("ab\xC3") == "ab");   // cut sequence
    CHECK(names::clampName("   ") == "");
    CHECK(names::clampName("") == "");

    CHECK(names::displayLabel("", "Arabian - White") == "Arabian - White");
    CHECK(names::displayLabel("Bella", "Arabian - White") == "Bella (Arabian - White)");

    // fingerprint: order does not matter, model does, no assets = none
    CHECK(names::lookFingerprint("0x1", {}).empty());
    CHECK(names::lookFingerprint("0x1", {"a", "b"}) == names::lookFingerprint("0x1", {"b", "a"}));
    CHECK(names::lookFingerprint("0x1", {"a", "b"}) != names::lookFingerprint("0x2", {"a", "b"}));
    CHECK(names::lookFingerprint("0x1", {"a", "b"}) != names::lookFingerprint("0x1", {"a", "c"}));
    CHECK(names::lookFingerprint("0x1", {"a"}).size() == 16);

    // memory
    std::vector<storage::NameEntry> m;
    CHECK(!names::remember(m, "", "x") && !names::remember(m, "fp", ""));
    CHECK(names::remember(m, "fp1", "Bella") && names::recall(m, "fp1") == "Bella");
    CHECK(!names::remember(m, "fp1", "Bella"));  // same: no change
    CHECK(names::remember(m, "fp1", "Luna") && names::recall(m, "fp1") == "Luna" && m.size() == 1);
    CHECK(names::recall(m, "nope").empty() && names::recall(m, "").empty());
    for (size_t i = 0; i < names::kMaxMemory + 5; ++i) names::remember(m, "k" + std::to_string(i), "n");
    CHECK(m.size() == names::kMaxMemory);
    CHECK(names::recall(m, "fp1").empty());  // the oldest went

    CHECK(names::chooseName("Game", "Mem") == "Game");
    CHECK(names::chooseName("", "Mem") == "Mem");
    CHECK(names::chooseName("  ", "") == "");

    CHECK(names::restoreValue(89, 100) == 89 && names::restoreValue(150, 100) == 100 && names::restoreValue(-3, 100) == 0 && names::restoreValue(120, 60) == 60);
    CHECK(names::restoreDirt(0.21f) == 0.21f && names::restoreDirt(2.0f) == 1.0f && names::restoreDirt(-1.0f) == 0.0f);
    CHECK(names::rankAboveStored(7, 5) && !names::rankAboveStored(5, 5) && !names::rankAboveStored(2, 5));

    // schema 3: round trip of givenName, names, gender presence
    storage::Data d;
    std::string err;
    CHECK(storage::parse("{\"schema\":2,\"horses\":[{\"id\":\"x\"},{\"id\":\"y\",\"gender\":0}]}", d, err));
    CHECK(d.fileSchema == 2 && !d.horses[0].hasGender && d.horses[1].hasGender);
    const std::string out = storage::serialize(d);
    CHECK(out.find("\"schema\": 3") != std::string::npos);
    storage::Data back;
    CHECK(storage::parse(out, back, err) && !back.horses[0].hasGender && back.horses[1].hasGender && back.fileSchema == 3);
    d.horses[0].givenName = "\xC3\xA5sa";
    d.names.push_back({"fp1", "Bella"});
    storage::Data rt;
    CHECK(storage::parse(storage::serialize(d), rt, err) && rt.horses[0].givenName == "\xC3\xA5sa" && rt.names.size() == 1 && rt.names[0].name == "Bella");
    CHECK(!storage::parse("{\"schema\":3,\"names\":5,\"horses\":[]}", rt, err));
    CHECK(!storage::parse("{\"schema\":3,\"horses\":[{\"id\":\"x\",\"givenName\":4}]}", rt, err));

    if (g_fail) {
        std::printf("%d check(s) failed\n", g_fail);
        return 1;
    }
    std::printf("namememory_test: all passed\n");
    return 0;
}
