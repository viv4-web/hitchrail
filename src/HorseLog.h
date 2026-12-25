#pragma once
// Read-only horse logging (Debug tool, from 0.1.0-log1). Nothing here stores, deletes, spawns or changes any horse; it only
// calls getters and writes them to Hitchrail.log (Info level, lines start "horselog:"). Purpose: find out which
// getter tells the player's own (owned, saddled) horse from a temporary one (unsaddled former horse, stolen
// horse), and which components are saddle and tack. Debug log level only.
//
//   logNearby(why)  one block per horse within 15 m, plus the player's saddle / active / temp horse wherever it is.
//   tick()          call every frame: when the player's saddle horse changes, logs old and new horse.

#include <vector>

namespace hr::HorseLog {

constexpr float kRadius = 15.0f;  // metres

void logNearby(const char* why);

// The horses logNearby would log: the player's saddle / active / temp / owned / mounted horse plus every horse within kRadius.
std::vector<int> nearbyHorses();
void tick();

}  // namespace hr::HorseLog
