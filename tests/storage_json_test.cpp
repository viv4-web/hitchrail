// Host-side test for the stable file format. Build and run:
//   g++ -std=c++20 -Isrc -Ithird_party tests/storage_json_test.cpp src/StorageJson.cpp -o /tmp/storage_json_test && /tmp/storage_json_test

#include "StorageJson.h"

#include <cstdio>
#include <cstdlib>

using namespace hr::storage;

static int g_failed = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);              \
            ++g_failed;                                                      \
        }                                                                    \
    } while (0)

int main() {
    // Round trip.
    Data a;
    HorseRecord h;
    h.id = "00000000-test-record";
    h.name = "Test \"Horse\" \xC3\xA4";
    h.model = "0xA1B2C3D4";
    h.gender = 1;
    h.components = {"0x11111111", "0x22222222"};
    h.bondLevel = 3;
    h.bondXp = 120;
    h.stats = nlohmann::json{{"health", 4}};
    h.storedAt = "2026-12-03T18:00:00Z";
    a.horses.push_back(h);
    a.horses.push_back(h);
    a.horses[1].id = "second";

    std::string text = serialize(a);
    Data b;
    std::string err;
    CHECK(parse(text, b, err));
    CHECK(b.horses.size() == 2);
    CHECK(b.horses[0].name == h.name && b.horses[0].model == h.model && b.horses[0].gender == 1);
    CHECK(b.horses[0].components == h.components);
    CHECK(b.horses[0].bondLevel == 3 && b.horses[0].bondXp == 120);
    CHECK(b.horses[0].stats["health"] == 4);
    CHECK(b.horses[1].id == "second");
    CHECK(serialize(b) == text);  // stable output

    // Empty file content produced by us.
    Data empty;
    Data c;
    CHECK(parse(serialize(empty), c, err) && c.horses.empty());

    // Schema 1 files (no assets) still load; the assets list round-trips as schema 2.
    Data old;
    CHECK(parse("{\"schema\":1,\"horses\":[{\"id\":\"x\",\"components\":[\"0x1\"]}]}", old, err) && old.horses[0].assets.empty());
    CHECK(serialize(old).find("\"schema\": 2") != std::string::npos && serialize(old).find("assets") == std::string::npos);
    old.horses[0].assets = {"0x1|0x2|0x3|0x4|0x5|1,2,3"};
    Data again;
    CHECK(parse(serialize(old), again, err) && again.horses[0].assets == old.horses[0].assets);
    CHECK(!parse("{\"schema\":2,\"horses\":[{\"id\":\"x\",\"assets\":[1]}]}", again, err));

    // Rejections keep the output untouched.
    Data d;
    d.horses.push_back(h);
    CHECK(!parse("", d, err) && d.horses.size() == 1);
    CHECK(!parse("{not json", d, err));
    CHECK(!parse("[]", d, err));
    CHECK(!parse("{\"horses\":[]}", d, err));                      // no schema
    CHECK(!parse("{\"schema\":3,\"horses\":[]}", d, err));         // newer schema
    CHECK(err.find("schema 3") != std::string::npos);
    CHECK(!parse("{\"schema\":0,\"horses\":[]}", d, err));
    CHECK(!parse("{\"schema\":1}", d, err));                       // no horses
    CHECK(!parse("{\"schema\":1,\"horses\":[1]}", d, err));        // entry not an object
    CHECK(!parse("{\"schema\":1,\"horses\":[{\"name\":\"x\"}]}", d, err));  // no id
    CHECK(d.horses.size() == 1);

    // Lenient about missing optional fields.
    CHECK(parse("{\"schema\":1,\"horses\":[{\"id\":\"x\"}]}", d, err) && d.horses.size() == 1 && d.horses[0].id == "x");

    // Wrong-typed known fields are rejected, not thrown.
    Data e;
    CHECK(!parse("{\"schema\":1,\"horses\":[{\"id\":\"x\",\"gender\":\"boy\"}]}", e, err));
    CHECK(!parse("{\"schema\":1,\"horses\":[{\"id\":\"x\",\"name\":null}]}", e, err));
    CHECK(!parse("{\"schema\":1,\"horses\":[{\"id\":5}]}", e, err));
    CHECK(!parse("{\"schema\":1,\"horses\":[{\"id\":\"x\",\"bond\":{\"level\":\"high\"}}]}", e, err));
    CHECK(!parse("{\"schema\":1,\"horses\":[{\"id\":\"x\",\"components\":[1]}]}", e, err));
    CHECK(!parse("{\"schema\":1,\"horses\":[{\"id\":\"x\",\"stats\":[]}]}", e, err));
    CHECK(e.horses.empty());

    // Unknown fields survive a re-save.
    Data f;
    CHECK(parse("{\"schema\":1,\"future\":{\"a\":1},\"horses\":[{\"id\":\"x\",\"newField\":[1,2]}]}", f, err));
    Data g;
    CHECK(parse(serialize(f), g, err));
    CHECK(g.extra["future"]["a"] == 1);
    CHECK(g.horses[0].extra["newField"].size() == 2);

    // Invalid UTF-8 in a name does not make saving throw.
    Data u;
    HorseRecord bad;
    bad.id = "u";
    bad.name = std::string("bad\xFF\xFE name");
    u.horses.push_back(bad);
    std::string ut = serialize(u);
    Data v;
    CHECK(parse(ut, v, err) && v.horses.size() == 1);

    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("storage_json_test: all checks passed\n");
    return 0;
}
