#pragma once
// The "Hitchrail stable" prompt: a native game prompt (the button hint in the lower right) shown while the
// player is in range of a stable and the menu could open. It is a free-standing prompt, not part of a prompt
// group, so the game's own "Stable" prompt is left alone. Its control is INPUT_CONTEXT_B (F / B button).

namespace hr::UiPrompt {

// Call every frame. visible = the menu could open right now. Returns true on the frame the prompt is pressed.
bool tick(bool visible);

// Remove the prompt (script exit).
void shutdown();

}  // namespace hr::UiPrompt
