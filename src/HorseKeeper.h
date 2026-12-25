#pragma once
// 1.1.0-exp2: puts back what the game resets when it adopts a horse. After a take-out (+2 s, +5 s) and after the player saddles a taken-out
// horse (+0.5 s, +2.5 s, +5 s) the keeper re-applies, from the record the horse came from, and logs every step as "keep:":
//   name       the lock-on text (_SET_PED_PROMPT_NAME), read back
//   look       the asset layers (and the shop components), compared first, re-dressed if different; a horse with 0 layers gets an outfit preset
//   gender     the sex face feature (1.0 = female, 0.0 = male) + _UPDATE_PED_VARIATION, only for records that have a gender
//   state      health, cores, dirt: set to the stored value, never above it or above the game's maximum
//   ranks      an attribute above its stored rank is brought back down
// Everything here writes to the game, so it runs only with DebugMenu=1 in exp2 (the experiment is debug-only).

#include "StorageJson.h"

#include <string>
#include <vector>

namespace hr::HorseKeeper {

struct Keep {
    std::string id;
    std::string label;
    std::string model;
    std::string givenName;
    std::vector<std::string> components, assets;
    int gender = 0;
    bool hasGender = false;
    nlohmann::json stats = nlohmann::json::object();
};

Keep fromRecord(const storage::HorseRecord& r);

// Apply now (logged with `when`).
// `last`: the final step of a schedule (a horse that still has no layers then gets the outfit presets tried).
void applyNow(int horse, const Keep& k, const char* when, bool last = false);

// Apply again after each delay (ms), for as long as the horse exists. A new schedule for the same horse replaces the old one.
void schedule(int horse, const Keep& k, const char* when, const std::vector<unsigned>& delaysMs);

// Set the lock-on text of a horse (keeps the text alive; read back and logged). False when the keeper is off (DebugMenu=0).
bool setPromptName(int horse, const std::string& name, const char* when);

void tick();
void onScriptStart();

}  // namespace hr::HorseKeeper
