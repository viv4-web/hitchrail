#include "ProbeText.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

using namespace hr::probe;

static int g_fail = 0;
#define CHECK(c)                                                        \
    do {                                                                \
        if (!(c)) {                                                     \
            std::printf("FAIL line %d: %s\n", __LINE__, #c);            \
            ++g_fail;                                                   \
        }                                                               \
    } while (0)

int main() {
    CHECK(kSexFeature == 41611);
    CHECK(sexValue(false) == 1.0f && sexValue(true) == 0.0f);  // 1.0 = female, 0.0 = male (exp1 log)
    // The morph list has no duplicate id and never contains the sex feature (that one is read on its own).
    std::set<int> ids;
    for (const Expression& e : kHorseMorphs) {
        CHECK(ids.insert(e.id).second);
        CHECK(e.id != kSexFeature);
        CHECK(e.label && e.label[0]);
    }
    CHECK(kHorseMorphCount == 24);

    CHECK(std::strcmp(keyboardStatusName(0), "editing") == 0);
    CHECK(std::strcmp(keyboardStatusName(1), "finished") == 0);
    CHECK(std::strcmp(keyboardStatusName(2), "cancelled") == 0);
    CHECK(std::strcmp(keyboardStatusName(3), "not active") == 0);
    CHECK(std::strcmp(keyboardStatusName(9), "unknown") == 0);

    CHECK(hexBytes("") == "");
    CHECK(hexBytes("Hi") == "48 69");
    CHECK(hexBytes(std::string("\xC3\xA9")) == "C3 A9");  // e-acute as UTF-8

    CHECK(codePoints("") == 0);
    CHECK(codePoints("abc") == 3);
    CHECK(codePoints("\xC3\xA9\xC3\xA4") == 2);  // two two-byte characters

    CHECK(quoted("ab") == "\"ab\"");
    CHECK(quoted("a\"b") == "\"a\\\"b\"");
    CHECK(quoted("a\nb") == "\"a\\x0Ab\"");
    CHECK(quoted("a\\b") == "\"a\\\\b\"");

    if (g_fail) {
        std::printf("%d check(s) failed\n", g_fail);
        return 1;
    }
    std::printf("probe_test: all passed\n");
    return 0;
}
