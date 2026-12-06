#pragma once
// Hitchrail's menu, drawn with natives (no UI library). Call tick() once per frame from the script thread.
//
// MenuKey (default F7, or the "Hitchrail stable" prompt) opens it only when Context allows; otherwise a short notice says why. While it is
// open all game controls are disabled and it is driven by the frontend controls, which cover both the
// keyboard (arrow keys, Enter, Backspace) and the controller (D-pad, A, B).

namespace hr::Menu {

void tick();

// Close the menu if it is open (the script is going idle, e.g. a Red Dead Online session started). Draws and writes nothing.
void goIdle();

}  // namespace hr::Menu
