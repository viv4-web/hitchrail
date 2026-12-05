#pragma once
// The game's stables open in Chapter 2. Hitchrail should not store or take out horses before that (the stables are
// not usable yet). There is NO reliable way to read this from a script with the natives in the pinned DB (see
// docs/NATIVES.md, "Story gate"), so state() is Unknown and the gate is not enforced; everything else is wired, so
// a detector can be dropped into StoryGate.cpp later.

#include "Rotation.h"

namespace hr::StoryGate {

// What the game says about the stables. Unknown today.
rotation::Story state();

// True when Hitchrail must stay out of the way: the gate is Closed and not overridden (Debug-only "Ignore story gate").
bool locked();

// Call every frame: logs the gate state at Debug level on the first call and whenever it changes.
void tick();

}  // namespace hr::StoryGate
