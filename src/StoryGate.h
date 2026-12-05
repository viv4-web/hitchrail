#pragma once
// The game's stables open in Chapter 2. Hitchrail should not store or take out horses before that (the stables are
// not usable yet). There is NO known way to read this from a script (see docs/NATIVES.md, "Story gate"), so state() is
// Unknown, which since rot5 means LOCKED: Hitchrail does nothing until a detector exists or the Debug override is on.

#include "Rotation.h"

namespace hr::StoryGate {

// What the game says about the stables. Unknown today.
rotation::Story state();

// True when Hitchrail must stay out of the way: the gate is Closed and not overridden (Debug-only "Ignore story gate").
bool locked();
// True while the Debug-only "Ignore story gate" setting (Debug log level and IgnoreStoryGate=1) overrides the gate. Default: false.
bool ignored();

// Call every frame: logs the gate state at Debug level on the first call and whenever it changes, and runs the delayed candidate log.
void tick();

// Write the candidate values for a story-progress detector to the log (Debug menu "Log story state").
void logCandidates(const char* why);

// Script (re)start: log the candidates now and again 10 s later (Debug).
void onScriptStart();

}  // namespace hr::StoryGate
