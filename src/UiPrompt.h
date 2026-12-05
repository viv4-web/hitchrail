#pragma once
// The two Hitchrail prompts (native game button hints in the lower right), shown within 10 m of the stablehand point
// (Context::atDesk). rot4 test build: each is built twice, "plain" exactly like the M1 prompt that rendered in game and "(group)" in a
// prompt group, so one test shows which one the game draws; the state of all four is logged once a second.
//   "Store at Hitchrail"  INPUT_CONTEXT_B (F / B button)  shown only when a horse can be stored right now
//   "Stored horses"       INPUT_CONTEXT_X (R / X button)  shown at the stablehand
// Control hashes: femga/rdr3_discoveries Controls/README.md, commit 477aaaccadb7f0c042286611d9939009636cff12.

namespace hr::UiPrompt {

struct Pressed {
    bool store = false;
    bool list = false;
};

// Call every frame with what should be visible. Returns which prompt was pressed this frame.
Pressed tick(bool showStore, bool showList);

// Call when the script thread starts: forget handles of an earlier script instance, create the prompts again.
void onScriptStart();

// Remove the prompts (script exit).
void shutdown();

}  // namespace hr::UiPrompt
