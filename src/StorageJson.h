#pragma once
// Pure JSON (de)serialisation of the stable file, schema 1. No Windows or game calls, so it is unit-tested
// on the build host (tests/storage_json_test.cpp). File handling lives in Storage.cpp.

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace hr::storage {

// Schema 2 adds the per-horse "assets" list (exact look). Schema 1 files still load; files are written as schema 2.
constexpr int kSchema = 3;  // 3: givenName, name memory, gender presence, state (cores/health/dirt) in stats
constexpr int kMinSchema = 1;

struct HorseRecord {
    std::string id;
    std::string name;
    std::string model;  // hash as "0x..."
    int gender = 0;
    bool hasGender = true;  // false for a record read from a file without a "gender" key: it is then written back without one (stays unchanged)
    std::string givenName;  // the name the player gave the horse (read from the game at store, or typed in Rename); empty = none
    std::vector<std::string> components;  // hashes as "0x..."
    std::vector<std::string> assets;      // exact look, one text per meta-ped asset layer (Appearance.h); empty in old records
    int bondLevel = 0;
    int bondXp = 0;
    nlohmann::json stats = nlohmann::json::object();
    std::string storedAt;  // ISO 8601, UTC
    nlohmann::json extra = nlohmann::json::object();  // fields this build does not know, kept so a re-save loses nothing
};

// Name memory: look fingerprint (NameMemory.h) -> name, kept after a record is dropped on saddling, so the name is not lost.
struct NameEntry {
    std::string fp, name;
};

struct Data {
    std::vector<HorseRecord> horses;
    std::vector<NameEntry> names;
    int fileSchema = kSchema;  // schema number found in the file that was parsed (not written)
    nlohmann::json extra = nlohmann::json::object();  // unknown top-level fields, kept the same way
};

std::string serialize(const Data& data);

// Returns false and sets `error` if the text is not a valid schema-1 file (`out` is untouched then). Never throws.
// Known fields of the wrong type make the file invalid; unknown fields are kept in `extra`.
bool parse(const std::string& text, Data& out, std::string& error);

}  // namespace hr::storage
