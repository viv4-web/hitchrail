#pragma once
// Read a horse into a record (without saddle and tack), and remove a horse from the world.
//
// Everything here calls natives that have not been tried in the game yet; each result is logged at Debug.

#include "StorageJson.h"

#include <string>

namespace hr::HorseSnapshot {

struct Result {
    bool ok = false;
    std::string error;         // why not, in words for the on-screen notice
    storage::HorseRecord record;
};

// `horse` as a record: model, gender, outfit and the components that are NOT saddle or tack (by shop category, and by
// the known tack hashes). Who may be stored is decided before this (Rotation.h); this only reads.
Result take(int horse);

// Delete the horse from the world. True if it is gone afterwards.
bool removeFromWorld(int horse);

}  // namespace hr::HorseSnapshot
