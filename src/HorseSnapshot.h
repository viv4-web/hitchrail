#pragma once
// Read a horse into a record (without saddle and tack), and remove a horse from the world.
//
// Everything here calls natives that have not been tried in the game yet; each result is logged at Debug.

#include "Appearance.h"
#include "StorageJson.h"

#include <string>
#include <vector>

namespace hr::HorseSnapshot {

struct Result {
    bool ok = false;
    std::string error;         // why not, in words for the on-screen notice
    storage::HorseRecord record;
};

// `horse` as a record: model, gender, outfit and the components that are NOT saddle or tack (by shop category, and by
// the known tack hashes). Who may be stored is decided before this (Rotation.h); this only reads.
Result take(int horse);

// The horse's meta-ped asset layers (GET_META_PED_ASSET_GUIDS + GET_META_PED_ASSET_TINT), empty layers left out.
std::vector<appearance::Asset> readAssets(int horse);

// Attributes 0..9 (rank, points) of a horse as logged in the rot2 test; the first 8 are restored. Bonding level itself cannot be
// read (the DB has only setters), so it is not restored; see docs/NATIVES.md.
constexpr int kAttributeCount = 10;
constexpr int kAttributesRestored = 8;
void applyAttributes(int horse, const nlohmann::json& stats, const char* when);

// Delete the horse from the world. True if it is gone afterwards.
bool removeFromWorld(int horse);

}  // namespace hr::HorseSnapshot
