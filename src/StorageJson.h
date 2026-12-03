#pragma once
// Pure JSON (de)serialisation of the stable file, schema 1. No Windows or game calls, so it is unit-tested
// on the build host (tests/storage_json_test.cpp). File handling lives in Storage.cpp.

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace hr::storage {

constexpr int kSchema = 1;

struct HorseRecord {
    std::string id;
    std::string name;
    std::string model;  // hash as "0x..."
    int gender = 0;
    std::vector<std::string> components;  // hashes as "0x..."
    int bondLevel = 0;
    int bondXp = 0;
    nlohmann::json stats = nlohmann::json::object();
    std::string storedAt;  // ISO 8601, UTC
};

struct Data {
    std::vector<HorseRecord> horses;
};

std::string serialize(const Data& data);

// Returns false and sets `error` if the text is not a valid schema-1 file (nothing in `out` is trusted then).
bool parse(const std::string& text, Data& out, std::string& error);

}  // namespace hr::storage
