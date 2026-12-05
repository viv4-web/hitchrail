#pragma once
// Debug tool for finding the "stables are open" flag: write the script globals to a file, load the other save, write again, diff
// with tools/globals_diff.py. rot6 test: nothing in the story-state log flips between the BEFORE and AFTER saves.

#include <string>

namespace hr::GlobalsDump {

// Write every non-zero script global (Script Hook getGlobalPtr, pages of 0x40000 slots that can be read) to
// <gameDir>\Hitchrail\globals_<label>.txt. Returns a short result text for the menu notice; details go to Hitchrail.log.
std::string dump(const char* label);

}  // namespace hr::GlobalsDump
