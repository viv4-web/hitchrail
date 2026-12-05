#pragma once
// Take out: bring a stored horse into the world as a TEMPORARY horse (unowned, unsaddled) beside the stablehand, walking
// toward the player. It is never made the saddle horse: the player puts the saddle on it in the game, and only then does
// the game own it (the record is dropped when that happens, see StableOps). Runs over several frames (the model has to
// stream in), so call tick() every frame.
//
// Everything here calls natives that have not been tried in the game yet; each result is logged at Debug.

#include "StorageJson.h"

#include <string>

namespace hr::HorseRestore {

// Start taking out `record` (a copy is kept). False with `why` set if it cannot start (gate, busy, already out, bad model).
bool start(const storage::HorseRecord& record, std::string& why);

// Advance; cheap when idle.
void tick();

bool busy();

// After a take-out ends: true once, with its outcome as a short notice text.
bool takeResult(bool& ok, std::string& message);

}  // namespace hr::HorseRestore
