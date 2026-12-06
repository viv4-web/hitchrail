#pragma once
// Is it fine to open the Hitchrail menu right now? Story Mode, alive, on foot, controls on (no cutscene),
// no mission, no law incident, and within StableRadius of a stable. Every change of any condition is
// logged at Debug level.

namespace hr::Context {

// True while a Red Dead Online session is started or the player is in one. main.cpp keeps Hitchrail completely idle then.
bool online();
// One INFO line with the raw network natives (evidence for the online guard).
void logOnlineProbe();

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
    const char* source = "table";   // what nearestDistance was measured to: "stablehand" (a known-model ped found at runtime, within 250 m of a table stable point) or "table"
    float stableX = 0, stableY = 0, stableZ = 0;  // the point it was measured to
    int stablehand = 0;      // the stablehand ped handle when source is "stablehand", else 0
    float deskDistance = -1.0f;       // horizontal distance the prompts use: the nearer of the stablehand ped (when found) and the table's stablehand point, -1 if unknown
    float handX = 0, handY = 0, handZ = 0;  // the stablehand's position: the ped if found, else the table's stablehand point
    bool atDesk = false;     // on foot, context Ok, and within kDeskRange of the stablehand point: the Hitchrail prompts show
};

// The game opens its stable menu when the player walks into the stable building, not by talking to the worker, so the
// prompts are tied to the building area, not to a 3 m radius around the worker (who gets annoyed at close range).
// rot2 used a 6 m zone around the table's entrance point (-352, 770): the rot2 log shows the player never got within 13 m
// of it (every F7 press inside the stable was at about (-358, 796), 7 to 9 m from the stablehand point). The zone is now
// centred on the stablehand point (a fixed point, the worker himself wanders about 15 m).
constexpr float kDeskRange = 10.0f;  // metres, horizontal

// GetTickCount64 time of the last change of the raw mission flag (either way), 0 if it never changed this session. A mission
// start or end is when the story swaps horses, so stores keep away from it (Rotation.h, kEdgeWindowMs).
unsigned long long lastMissionEdgeMs();

// Every ped within 60 m with its model, at Info level. why: what asked for it, e.g. "menu key refused".
void logNearbyPeds(const char* why);

// Re-evaluate now (at most once per frame is enough).
State evaluate(float stableRadius);

// Re-evaluate at most every 250 ms, otherwise return the last result. Logs changes at Debug level.
const State& update(float stableRadius);

// Short text for the on-screen notice, e.g. "Go to a stable".
const char* message(Reason reason);

// Stable identifier for logs, e.g. "NotNearStable".
const char* name(Reason reason);

}  // namespace hr::Context
