#pragma once
// Pure rules for finding the stable (no game calls, host-tested in tests/stable_rules_test.cpp).
//
// A stablehand ped found at runtime counts only when it is within kPedAnchorRange of a table stable point: that covers
// the RedM coordinate offsets and stops the same model standing somewhere else from making a stable.

#include "data/Stables.h"

#include <cmath>

namespace hr::stable {

constexpr float kPedAnchorRange = 250.0f;  // metres, horizontal: a ped further than this from every table point is ignored
constexpr float kPedSearchRange = 60.0f;   // metres from the player: how far Context looks for the ped (and the Info ped dump)

inline float dist2d(float ax, float ay, float bx, float by) { return std::sqrt((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

// Index into data::kStables of the stable whose point is nearest to (x, y), distance in *d (both -1 if the table is empty).
inline int nearestSite(float x, float y, float* d) {
    int best = -1;
    float bd = -1.0f;
    int i = 0;
    for (const data::StableSite& s : data::kStables) {
        const float dd = dist2d(x, y, s.x, s.y);
        if (best < 0 || dd < bd) { best = i; bd = dd; }
        ++i;
    }
    if (d) *d = bd;
    return best;
}

inline bool isKnownStablehandModel(unsigned model) {
    for (unsigned m : data::kStablehandModels)
        if (m == model) return true;
    return false;
}

// Does a ped of this model at (x, y) count as a stablehand? Known model AND within kPedAnchorRange of a table stable point.
// *site gets the index of that stable.
inline bool pedCounts(unsigned model, float x, float y, int* site = nullptr) {
    if (!isKnownStablehandModel(model)) return false;
    float d = -1.0f;
    const int i = nearestSite(x, y, &d);
    if (i < 0 || d > kPedAnchorRange) return false;
    if (site) *site = i;
    return true;
}

// Is it worth searching for the ped at all? The ped is within kPedSearchRange of the player and within kPedAnchorRange of a
// table point, so the player must be within the sum of both.
inline bool worthSearching(float playerX, float playerY) {
    float d = -1.0f;
    return nearestSite(playerX, playerY, &d) >= 0 && d <= kPedAnchorRange + kPedSearchRange;
}

// Distance the Hitchrail prompts use: the nearer of the stablehand ped (when found) and the table's stablehand point. The ped
// wanders about 15 m, the table point does not, so the table point keeps Valentine as it was and the ped fixes a wrong point.
inline float deskDistance(float px, float py, bool havePed, float pedX, float pedY, float tableX, float tableY) {
    const float t = dist2d(px, py, tableX, tableY);
    if (!havePed) return t;
    const float p = dist2d(px, py, pedX, pedY);
    return p < t ? p : t;
}

}  // namespace hr::stable
