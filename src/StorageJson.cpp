#include "StorageJson.h"

namespace hr::storage {

using nlohmann::json;

std::string serialize(const Data& data) {
    json root;
    root["schema"] = kSchema;
    root["horses"] = json::array();
    for (const HorseRecord& h : data.horses) {
        json j;
        j["id"] = h.id;
        j["name"] = h.name;
        j["model"] = h.model;
        j["gender"] = h.gender;
        j["components"] = h.components;
        j["bond"] = {{"level", h.bondLevel}, {"xp", h.bondXp}};
        j["stats"] = h.stats;
        j["storedAt"] = h.storedAt;
        root["horses"].push_back(std::move(j));
    }
    return root.dump(2) + "\n";
}

bool parse(const std::string& text, Data& out, std::string& error) {
    json root = json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (root.is_discarded() || !root.is_object()) {
        error = "not valid JSON";
        return false;
    }
    if (!root.contains("schema") || !root["schema"].is_number_integer()) {
        error = "missing schema number";
        return false;
    }
    const int schema = root["schema"].get<int>();
    if (schema != kSchema) {
        error = "unsupported schema " + std::to_string(schema) + " (this build reads schema " +
                std::to_string(kSchema) + ")";
        return false;
    }
    if (!root.contains("horses") || !root["horses"].is_array()) {
        error = "missing horses array";
        return false;
    }

    Data data;
    for (const json& j : root["horses"]) {
        if (!j.is_object()) {
            error = "a horse entry is not an object";
            return false;
        }
        HorseRecord h;
        h.id = j.value("id", "");
        h.name = j.value("name", "");
        h.model = j.value("model", "");
        h.gender = j.value("gender", 0);
        if (j.contains("components") && j["components"].is_array())
            for (const json& c : j["components"])
                if (c.is_string()) h.components.push_back(c.get<std::string>());
        if (j.contains("bond") && j["bond"].is_object()) {
            h.bondLevel = j["bond"].value("level", 0);
            h.bondXp = j["bond"].value("xp", 0);
        }
        if (j.contains("stats") && j["stats"].is_object()) h.stats = j["stats"];
        h.storedAt = j.value("storedAt", "");
        if (h.id.empty()) {
            error = "a horse entry has no id";
            return false;
        }
        data.horses.push_back(std::move(h));
    }
    out = std::move(data);
    return true;
}

}  // namespace hr::storage
