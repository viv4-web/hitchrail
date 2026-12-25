#include "StorageJson.h"

namespace hr::storage {

using nlohmann::json;

namespace {

const char* const kTopKnown[] = {"schema", "horses", "names"};
const char* const kHorseKnown[] = {"id", "name", "givenName", "model", "gender", "components", "assets", "bond", "stats", "storedAt"};

template <size_t N>
bool isKnown(const std::string& key, const char* const (&known)[N]) {
    for (const char* k : known)
        if (key == k) return true;
    return false;
}

// Optional field of a given kind: absent is fine, present with the wrong type is an error.
bool getString(const json& j, const char* key, std::string& out, std::string& error) {
    auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_string()) {
        error = std::string("field '") + key + "' must be a string";
        return false;
    }
    out = it->get<std::string>();
    return true;
}

bool getInt(const json& j, const char* key, int& out, std::string& error) {
    auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_number_integer()) {
        error = std::string("field '") + key + "' must be an integer";
        return false;
    }
    out = it->get<int>();
    return true;
}

bool parseHorse(const json& j, HorseRecord& h, std::string& error) {
    if (!j.is_object()) {
        error = "a horse entry is not an object";
        return false;
    }
    if (!getString(j, "id", h.id, error) || !getString(j, "name", h.name, error) ||
        !getString(j, "model", h.model, error) || !getInt(j, "gender", h.gender, error) || !getString(j, "givenName", h.givenName, error) ||
        !getString(j, "storedAt", h.storedAt, error))
        return false;
    h.hasGender = j.contains("gender");
    if (h.id.empty()) {
        error = "a horse entry has no id";
        return false;
    }
    if (auto it = j.find("components"); it != j.end()) {
        if (!it->is_array()) {
            error = "field 'components' must be an array";
            return false;
        }
        for (const json& c : *it) {
            if (!c.is_string()) {
                error = "field 'components' must hold strings";
                return false;
            }
            h.components.push_back(c.get<std::string>());
        }
    }
    if (auto it = j.find("assets"); it != j.end()) {
        if (!it->is_array()) {
            error = "field 'assets' must be an array";
            return false;
        }
        for (const json& c : *it) {
            if (!c.is_string()) {
                error = "field 'assets' must hold strings";
                return false;
            }
            h.assets.push_back(c.get<std::string>());
        }
    }
    if (auto it = j.find("bond"); it != j.end()) {
        if (!it->is_object() || !getInt(*it, "level", h.bondLevel, error) || !getInt(*it, "xp", h.bondXp, error)) {
            if (error.empty()) error = "field 'bond' must be an object";
            return false;
        }
    }
    if (auto it = j.find("stats"); it != j.end()) {
        if (!it->is_object()) {
            error = "field 'stats' must be an object";
            return false;
        }
        h.stats = *it;
    }
    for (auto it = j.begin(); it != j.end(); ++it)
        if (!isKnown(it.key(), kHorseKnown)) h.extra[it.key()] = it.value();
    return true;
}

}  // namespace

std::string serialize(const Data& data) {
    json root = data.extra.is_object() ? data.extra : json::object();
    root["schema"] = kSchema;
    root["horses"] = json::array();
    if (!data.names.empty()) {
        root["names"] = json::array();
        for (const NameEntry& n : data.names) root["names"].push_back({{"fp", n.fp}, {"name", n.name}});
    }
    for (const HorseRecord& h : data.horses) {
        json j = h.extra.is_object() ? h.extra : json::object();
        j["id"] = h.id;
        j["name"] = h.name;
        j["model"] = h.model;
        if (h.hasGender) j["gender"] = h.gender;
        if (!h.givenName.empty()) j["givenName"] = h.givenName;
        j["components"] = h.components;
        if (!h.assets.empty()) j["assets"] = h.assets;
        j["bond"] = {{"level", h.bondLevel}, {"xp", h.bondXp}};
        j["stats"] = h.stats;
        j["storedAt"] = h.storedAt;
        root["horses"].push_back(std::move(j));
    }
    // Invalid UTF-8 in a field is replaced instead of throwing, so saving cannot fail on a bad name.
    return root.dump(2, ' ', false, json::error_handler_t::replace) + "\n";
}

bool parse(const std::string& text, Data& out, std::string& error) {
    try {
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
        if (schema < kMinSchema || schema > kSchema) {
            error = "unsupported schema " + std::to_string(schema) + " (this build reads schema " + std::to_string(kMinSchema) + " to " +
                    std::to_string(kSchema) + ")";
            return false;
        }
        if (!root.contains("horses") || !root["horses"].is_array()) {
            error = "missing horses array";
            return false;
        }

        Data data;
        data.fileSchema = schema;
        if (auto nit = root.find("names"); nit != root.end()) {
            if (!nit->is_array()) {
                error = "field 'names' must be an array";
                return false;
            }
            for (const json& n : *nit) {
                NameEntry e;
                error.clear();
                if (!n.is_object() || !getString(n, "fp", e.fp, error) || !getString(n, "name", e.name, error)) {
                    if (error.empty()) error = "a 'names' entry is not an object";
                    return false;
                }
                if (!e.fp.empty() && !e.name.empty()) data.names.push_back(std::move(e));
            }
        }
        for (const json& j : root["horses"]) {
            HorseRecord h;
            error.clear();
            if (!parseHorse(j, h, error)) return false;
            data.horses.push_back(std::move(h));
        }
        for (auto it = root.begin(); it != root.end(); ++it)
            if (!isKnown(it.key(), kTopKnown)) data.extra[it.key()] = it.value();
        out = std::move(data);
        return true;
    } catch (const std::exception& e) {
        error = std::string("unexpected JSON error: ") + e.what();
        return false;
    }
}

}  // namespace hr::storage
