#pragma once
// Read the player's saddle horse into a record, and remove a horse from the world. (M2)
//
// Everything here calls natives that have not been tried in the game yet; each result is logged at Debug.

#include "StorageJson.h"

#include <string>

namespace hr::HorseSnapshot {

constexpr float kMaxDistance = 10.0f;  // metres: the horse must be this close to the player to be stored

struct Result {
    bool ok = false;
    std::string error;         // why not, in words for the on-screen notice
    storage::HorseRecord record;
    int horse = 0;             // the ped handle, for removeFromWorld
};

// The player's own saddle horse as a record. Refuses (ok=false) when there is no such horse, it is dead, it is
// borrowed or unowned (a stolen horse), or it is more than kMaxDistance away.
Result take();

// True when the player's saddle horse is in the world and alive (Retrieve then asks before swapping).
bool horseIsOut();

// Delete the horse from the world. True if it is gone afterwards.
bool removeFromWorld(int horse);

}  // namespace hr::HorseSnapshot
