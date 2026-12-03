#pragma once
// Bring a stored horse back: spawn the model next to the player, apply outfit and components, make it the
// player's owned saddle horse, then remove the record. Runs over several frames (the model has to stream in),
// so call tick() every frame. (M2)
//
// Everything here calls natives that have not been tried in the game yet; each result is logged at Debug.

#include "StorageJson.h"

#include <string>

namespace hr::HorseRestore {

// Start retrieving `record` (a copy is kept). False with `why` set if it cannot start (busy, bad model hash).
bool start(const storage::HorseRecord& record, std::string& why);

// Advance the retrieval; cheap when idle.
void tick();

bool busy();

// After a retrieval ends: true once, with its outcome as a short notice text.
bool takeResult(bool& ok, std::string& message);

}  // namespace hr::HorseRestore
