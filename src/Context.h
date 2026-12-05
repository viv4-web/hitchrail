#pragma once
// Is it fine to open the Hitchrail menu right now? Story Mode, alive, on foot, controls on (no cutscene),
// no mission, no law incident, and within StableRadius of a stable. Every change of any condition is
// logged at Debug level.

namespace hr::Context {

enum class Reason {
    Ok,
    Online,        // a multiplayer session is running
    Dead,
    Cutscene,      // player control is off (cutscene or scripted sequence)
    Mission,
    Wanted,
    NotOnFoot,     // mounted, in a vehicle
    NotNearStable,
};

struct State {
    Reason reason = Reason::NotNearStable;
    const char* nearestStable = "";
    float nearestDistance = -1.0f;  // metres, -1 if unknown
    float x = 0, y = 0, z = 0;      // player position
    const char* source = "table";   // what nearestDistance was measured to: "stablehand" (a ped found at runtime) or "table"
    float stableX = 0, stableY = 0, stableZ = 0;  // the point it was measured to
    int stablehand = 0;      // the stablehand ped handle when source is "stablehand", else 0
    bool atDesk = false;     // on foot and close enough to use the stablehand prompts: within kDeskRange of the stablehand,
                             // or within StableRadius of the table point when no stablehand was found
};

constexpr float kDeskRange = 3.0f;  // metres, horizontal

// Re-evaluate now (at most once per frame is enough).
State evaluate(float stableRadius);

// Re-evaluate at most every 250 ms, otherwise return the last result. Logs changes at Debug level.
const State& update(float stableRadius);

// Short text for the on-screen notice, e.g. "Go to a stable".
const char* message(Reason reason);

// Stable identifier for logs, e.g. "NotNearStable".
const char* name(Reason reason);

}  // namespace hr::Context
