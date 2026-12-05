#pragma once
// Debug tool for finding the "stables are open" flag: write the script globals to a file, load the other save, write again, diff
// with tools/globals_diff.py. rot6 test: nothing in the story-state log flips between the BEFORE and AFTER saves.
//
// rot7 crashed the game: it called getGlobalPtr for page after page up to a fixed limit, and Script Hook does not bounds-check the page
// table (a page that does not exist is a null dereference inside Script Hook, which no pointer check on our side can catch). rot7b reads
// at most kMaxIndex slots, one 4 KB chunk at a time, checks every chunk with VirtualQuery, flushes the file and the log after each block
// and spreads the work over many frames.

#include <string>

namespace hr::GlobalsDump {

constexpr int kMaxIndex = 300000;  // the dump never reads past this global index

// Start a dump into <gameDir>\Hitchrail\globals_<in-game time>_real<time>_<label>.txt. False if one is already running (or the file cannot
// be created: then result() says why). The work happens in tick().
bool start(const char* label);
// Call every frame. Reads for a few milliseconds, then returns.
void tick();
bool active();
int percent();  // 0..100 while active
// The finished dump's message for the menu, once; empty if there is none.
bool takeResult(std::string& text);
// One global, read safely: false if the index is outside page 0 (never asks Script Hook for another page), the pointer is null or the
// slot is not committed, readable memory (VirtualQuery). Used by the story detector.
bool readGlobal(int index, unsigned long long& value);
// The script restarted (save load): drop an unfinished dump, keep the flushed part of the file.
void abort();

}  // namespace hr::GlobalsDump
