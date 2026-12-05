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
    float tableDistance = -1.0f;      // horizontal distance to the nearest stable's entrance point (table), -1 if unknown
    float handX = 0, handY = 0, handZ = 0;  // the stablehand's position: the ped if found, else the table's stablehand point
    bool atDesk = false;     // on foot, context Ok, and within kDeskRange of the stable entrance: the Hitchrail prompts show
};

// The game opens its stable menu when the player walks into the stable building, not by talking to the worker, so the
// prompts are tied to the entrance area, not to a 3 m radius around the worker (who gets annoyed at close range).
constexpr float kDeskRange = 6.0f;  // metres, horizontal

// Re-evaluate now (at most once per frame is enough).
State evaluate(float stableRadius);

// Re-evaluate at most every 250 ms, otherwise return the last result. Logs changes at Debug level.
const State& update(float stableRadius);

// Short text for the on-screen notice, e.g. "Go to a stable".
const char* message(Reason reason);

// Stable identifier for logs, e.g. "NotNearStable".
const char* name(Reason reason);

}  // namespace hr::Context
