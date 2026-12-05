#pragma once
// Store and release, the two stable operations that are a single step (Retrieve is HorseRestore, it needs
// several frames). Store is in two halves so the notice can be on screen before the horse leaves the world:
//   1. store():         snapshot the horse and write the record (atomic). The horse is still there.
//   2. completeStore(): delete the horse from the world; if that fails the record is rolled back.
// Anything that fails leaves the horse in the world, with a message saying why.

#include <string>

namespace hr::StableOps {

struct Outcome {
    bool ok = false;
    std::string message;  // notice text: "<name> stored" on success, the reason otherwise
    std::string id;       // the new record's id
    int horse = 0;        // the ped to remove in completeStore
};

// Refuses when the stable is full, the horse cannot be read, or a horse with the same fingerprint (model, outfit,
// components, gender) is already stored.
Outcome store();
Outcome completeStore(const Outcome& stored);

// Store and Retrieve are test-only in this build (the release probe needs the Debug log, and a real save must not
// be touched by accident): true at log level Debug, otherwise false with the reason in `message`.
bool testBuildAllowed(std::string& message);

// Delete the record with this id (after the player confirmed). False with `message` if it cannot be saved.
bool release(const std::string& id, std::string& message);

}  // namespace hr::StableOps
