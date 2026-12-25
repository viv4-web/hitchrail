#pragma once
// The virtual stable on disk: <game folder>\Hitchrail\stable_<profile slug>.json, one file per profile
// (see Profile.h). Names below say stable_x.json for that file.
//
// Loading never overwrites a file it could not read: if stable_x.json and stable_x.json.bak are both unreadable
// the store goes read-only for the session and the files are left as they are. Saving writes a temp file,
// keeps the previous file as stable_x.json.bak, then renames the temp file over stable_x.json.

#include "StorageJson.h"

#include <string>
#include <vector>

namespace hr::Storage {

struct LoadResult {
    bool ok = false;           // false: a file exists but neither it nor its backup could be read
    bool fromBackup = false;
    bool fileMissing = false;  // first run: nothing on disk yet
    size_t count = 0;
    std::string detail;
};

// Choose the active profile (a name, see Profile.h); call before load(). Default: limits::kDefaultProfile.
void setProfile(const std::string& name);
const std::string& profileName();

// Rename an old Hitchrail\stable.json (and its .bak) to stable_playthrough-1.json. Call once at startup,
// before load(). Logged. Does nothing if there is no old file or the new one already exists.
void migrateLegacy();

// Load the active profile's file (resets the store first, so it can be called again after a switch).
LoadResult load();

// Profile slugs that have a file, plus the active one, in natural order.
std::vector<std::string> listProfiles();

// Create an empty file for a new profile (not activated). False if it exists or cannot be written.
bool createProfile(const std::string& name);

// Switch to another profile and load it; logs "Profile: switched to ...".
LoadResult switchProfile(const std::string& name);

// Number of stored horses (0 until load() has run).
size_t count();

// True when the stable holds MaxStoredHorses (Config) or more. upsert() of a new horse is refused then.
bool full();

const storage::Data& data();

// Insert, or replace the record with the same id, then save. False (and logged) on failure.
bool upsert(const storage::HorseRecord& record);

// Name memory (NameMemory.h): remember a name for a look fingerprint and save. False if nothing changed or the save failed.
bool rememberName(const std::string& fingerprint, const std::string& name);
std::string recallName(const std::string& fingerprint);

// The record with this id, or nullptr. Valid until the next change to the store.
const storage::HorseRecord* find(const std::string& id);

// Delete the record with this id and save. False (and logged) if it does not exist or the save fails (nothing changes then).
bool remove(const std::string& id);

// The dummy record written by the WriteTestRecord debug flag (fixed id, so it never piles up).
storage::HorseRecord makeTestRecord();

}  // namespace hr::Storage
