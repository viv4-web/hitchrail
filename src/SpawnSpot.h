#pragma once
// Choosing where a taken-out horse appears. rot2 spawned it on the stable roof: the ground probe started 3 m above the
// player's head and found the roof (z 118.7, the floor is 116.2). The rules here are pure so they are host-tested
// (tests/spawn_test.cpp); the game side (HorseRestore) only fills in what the natives say about each candidate.

#include <cmath>
#include <vector>

namespace hr::spawn {

struct Candidate {
    float x = 0, y = 0, z = 0;  // the point to spawn at (after the safe-coord / ground probe)
    bool valid = false;
};

// A ground height is believable when it is within `tol` metres of the player's own ground height: not a roof above,
// not a drop below.
inline bool groundOk(float groundZ, float referenceZ, float tol = 1.5f) { return std::fabs(groundZ - referenceZ) <= tol; }

// A safe coordinate is believable when it did not move far from the point that was asked for (the navmesh may snap
// a point inside a building to somewhere else).
inline bool snapOk(float askedX, float askedY, float gotX, float gotY, float maxShift = 2.5f) {
    const float dx = gotX - askedX, dy = gotY - askedY;
    return dx * dx + dy * dy <= maxShift * maxShift;
}

// The valid candidate nearest to (tx, ty) horizontally; -1 if none is valid.
inline int pick(const std::vector<Candidate>& c, float tx, float ty) {
    int best = -1;
    float bestD = 0;
    for (size_t i = 0; i < c.size(); ++i) {
        if (!c[i].valid) continue;
        const float dx = c[i].x - tx, dy = c[i].y - ty, d = dx * dx + dy * dy;
        if (best < 0 || d < bestD) { best = static_cast<int>(i); bestD = d; }
    }
    return best;
}

// Candidate offsets around the player: rings of `perRing` points at each radius.
struct Offset { float dx, dy; };
inline std::vector<Offset> ring(const std::vector<float>& radii, int perRing) {
    std::vector<Offset> out;
    for (float r : radii)
        for (int i = 0; i < perRing; ++i) {
            const float a = 6.2831853f * static_cast<float>(i) / static_cast<float>(perRing);
            out.push_back({r * std::cos(a), r * std::sin(a)});
        }
    return out;
}

}  // namespace hr::spawn
