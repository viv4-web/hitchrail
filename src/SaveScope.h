#pragma once
// Which stable file belongs to the running save?
//
// Finding (M1): no native tells save slots apart. The SAVE namespace only reads values the game itself
// stored, the PLAYER and STATS natives expose nothing per-slot, and the NETWORK ones are multiplayer. See
// docs/NATIVES.md. So every save shares one file. Known limitation: playthroughs on different slots share
// their stored horses. The interface is here so a better key can be added without touching callers.

#include <string>

namespace hr::SaveScope {

// File name inside the Hitchrail\ folder.
std::wstring fileName();

// One line for the log, e.g. "single shared file (no reliable save-slot native)".
const char* describe();

}  // namespace hr::SaveScope
