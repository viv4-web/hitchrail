#pragma once
// Release probe (0.1.0-probe1). The game has no native that frees a Story Mode stable slot, so on Store this
// calls the runtime ownership natives one at a time and logs the game's own getters before and after each, to
// show which of them (if any) makes the game forget the horse. The evidence is read from Hitchrail.log and from
// what the player sees in game (whistle, stable menu "Manage Owned Horses", save + reload).
//
// Every line starts "probe:" and is written at Info, so it is in the log at any log level.
//
//   run(horse)  right before the entity is deleted: before-state, the four release steps, after-state.
//   afterDelete right after the entity is gone: the getters again (the horse handle is not touched).
//   tick()      call every frame: logs the getters again 2 s and 8 s after afterDelete ("settled"), which shows
//               whether the game gave the player a new horse from its own record.
//
// All natives here are untested in game.

namespace hr::ReleaseProbe {

void run(int horse);
void afterDelete(int horse);
void tick();

// Put the ownership back (best effort) when the horse could not be deleted after run().
void reclaim(int horse);

}  // namespace hr::ReleaseProbe
