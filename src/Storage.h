#pragma once
// The virtual stable on disk: <game folder>\Hitchrail\stable.json (see SaveScope for the name).
//
// Loading never overwrites a file it could not read: if stable.json and stable.json.bak are both unreadable
// the store goes read-only for the session and the files are left as they are. Saving writes a temp file,
// keeps the previous file as stable.json.bak, then renames the temp file over stable.json.

#include "StorageJson.h"

#include <string>

namespace hr::Storage {

struct LoadResult {
    bool ok = false;           // false: a file exists but neither it nor its backup could be read
    bool fromBackup = false;
    bool fileMissing = false;  // first run: nothing on disk yet
    size_t count = 0;
    std::string detail;
};

LoadResult load();

// Number of stored horses (0 until load() has run).
size_t count();

// True when the stable holds MaxStoredHorses (Config) or more. upsert() of a new horse is refused then.
bool full();

const storage::Data& data();

// Insert, or replace the record with the same id, then save. False (and logged) on failure.
bool upsert(const storage::HorseRecord& record);

// The dummy record written by the WriteTestRecord debug flag (fixed id, so it never piles up).
storage::HorseRecord makeTestRecord();

}  // namespace hr::Storage
