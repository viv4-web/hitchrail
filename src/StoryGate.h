#pragma once
// The game's stables open in Chapter 2. Hitchrail should not store or take out horses before that (the stables are not usable yet).
// The game has no native for it; the detector reads two script globals (indices 249 and 35740, RDR2.exe 1.0.1491.50 only).
// The rules (Open / Closed / Unknown, untested version, StoryGateDetector=on|shadow|off) are in Rotation.h (gateLocked).

#include "Rotation.h"

namespace hr::StoryGate {

// What the detector says: Open or Closed, or Unknown (unreadable, an unexpected value, or the detector is not in "on" mode).
rotation::Story state();

// True when Hitchrail must stay out of the way: the story gate is closed (or unknown) and not overridden. Never true for an untested game
// version, with StoryGateDetector=off, or while the Debug-only "Ignore story gate" (DebugMenu=1 and IgnoreStoryGate=1) is on.
bool locked();
// True while the Debug-only "Ignore story gate" setting overrides the gate. Needs DebugMenu=1 in the ini. Default: false.
bool ignored();

// Log what the detector reads (indices 249 and 35740, 35253 for reference) and what it decides, next to what the gate actually is.
// Called at script start, 10 s later, and whenever the menu opens. Nothing is read when StoryGateDetector=off.
void logShadow(const char* why);

// Call every frame: logs the gate state at Debug level on the first call and whenever it changes, and runs the delayed candidate log.
void tick();

// Write the candidate values for a story-progress detector to the log (Debug menu "Log story state").
void logCandidates(const char* why);

// Script (re)start: log the candidates now and again 10 s later (Debug).
void onScriptStart();

}  // namespace hr::StoryGate
