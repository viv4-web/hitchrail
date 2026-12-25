#pragma once
// The rotation flow (see Rotation.h for the rules). Hitchrail stores only the TEMPORARY horse the player just took the
// saddle off: handle == _GET_TEMP_PLAYER_HORSE, handle != _GET_SADDLE_HORSE_FOR_PLAYER, exists, alive, has components.
// The three getters are read again at the moment of storing, never cached.
//
//   beginStore(horse, walk)  checks, writes the record (atomic), then (walk) the horse walks toward the stablehand for
//                            about 3 s, fades and is deleted; or (no walk, auto-store) is deleted at once. If the horse
//                            stops passing the test on the way, or cannot be deleted, the record is rolled back.
//   tick()                   call every frame: the store phases, the upkeep of "out" records and the auto-store.
//
// Everything here uses natives that have not been tried in the game yet; each step is logged.

#include <string>

namespace hr::StableOps {

// Storing and taking out are allowed only at log level Debug (the Debug gate) and when the story gate is open.
bool gateAllows(std::string& message);

struct Target {
    int horse = 0;          // the horse "Store at Hitchrail" would store (0 if none)
    bool ok = false;        // it passes the ownership test and is within HorseLog-style 15 m
    std::string message;    // the refusal text when !ok
};
// The temp horse within 15 m if it passes the test; otherwise why not ("Move your saddle..." when the saddle horse is
// the one nearby, "Only your temporary horse can be stored." for anything else).
Target findTarget();

// Start storing `horse`. False with `message` if it is refused (nothing changed then).
bool beginStore(int horse, bool walk, std::string& message);
bool busy();

void tick();

// Call when the script thread starts (every save load: Script Hook restarts the script, the DLL stays loaded).
void onScriptStart();

// A notice for the player (stored, no longer yours, back in the list, ...), one per call; false when none is waiting.
bool takeNotice(std::string& text);

// Take out calls this once the horse exists: marks the record "out" and follows the horse (handle).
void markOut(const std::string& recordId, int handle);
bool isOut(const std::string& recordId);

// exp1 probe: the handle of a horse Hitchrail took out that nobody has saddled yet (still an "out" record), or 0. The only horse the
// probes may change.
int testHorse();

// The horse taken out for this record, or 0.
int outHandle(const std::string& recordId);

// exp2: true for a horse Hitchrail created (taken out) in this session.
bool madeHere(int handle);

// True when the temp horse is a former saddle horse that has not been stored yet (Take out would replace it as the temp horse).
bool formerHorsePending();

// Debug-only: delete every record of the active profile. Returns how many were removed, or -1 while a horse is being stored.
int clearAll();

}  // namespace hr::StableOps
