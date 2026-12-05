#pragma once
// The two Hitchrail prompts: native game prompts (the button hints in the lower right) in their own prompt group "Hitchrail",
// shown at the stable entrance (Context::atDesk).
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

// Remove the prompts (script exit).
void shutdown();

}  // namespace hr::UiPrompt
