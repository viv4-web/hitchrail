#pragma once
// World positions of the Story Mode stables, used by Context for the "near a stable" check.
//
// Source: the stable-hand NPC positions in rexshack-redm/rsg-horses, shared/config.lua, commit
// 9f4885a472592042b3b11bdb2372ec5efb3635d2 (Config.StableSettings, field `coords`). Those are RedM
// resource settings, but RedM uses the game's own world coordinates. Only the numbers were taken (facts
// about the game world), no code. Which towns have a Story Mode stable: powerpyx.com "Red Dead
// Redemption 2 Stables Locations" (Valentine, Strawberry, Emerald Ranch, Van Horn, Saint Denis,
// Blackwater, Tumbleweed).
//
// Not in the table on purpose: that config also has `colter` (no Story Mode stable) and `emeraldranch`
// (1393, 353, a RedM-only addition with a different NPC model, NOT a Story Mode stable; Hitchrail 1.0.0 used it by
// mistake). The real Emerald Ranch stable (south of the town, "Scarlett Meadows") is the entry that config labels
// `rhodes`, (1211.55, -190.84, 101.39); Vivek stood 7.5 m from it at (1218.96, -189.74) in logs/emerald-stable.log.
// There is no Rhodes stable in Story Mode. Beecher's Hope (Epilogue) is left out: no evidence it is a stable.
//
// The distance used is horizontal (x and y only). The point is the stable-hand, not the whole yard, so StableRadius
// (Hitchrail.ini) has to cover the hitching posts too. Only Valentine is verified in game, and only for its position.
// Context also looks for the stablehand ped itself (a known model within kPedAnchorRange of a table point, see
// StableRules.h) and measures to it when found; the table is the fallback.

// Models of the stable-hand NPC in the Story Mode stables. S_M_M_LiveryWorker_01, hash 0x8649EF17, seen at Valentine near
// (-364, 796) in the 2026-12-05 test (Vivek). The earlier guess U_M_M_BwmStablehand_01 (0xA27B73FE, what rsg-horses uses) was
// wrong for Valentine. Whether the other six stables use the same model is NOT VERIFIED: when a refused menu key finds no
// known model, Hitchrail.log lists every ped within 60 m with its model, so more models can be added here.

namespace hr::data {

inline constexpr unsigned kStablehandModels[] = {0x8649EF17u};

// x, y, z: the point the menu radius (StableRadius) is measured to. sx, sy: the stablehand point, a fixed point near where the
// worker stands; the Hitchrail prompts show within Context::kDeskRange of it, it is the walk target and the reference for
// the spawn spot (0, 0 = same as x, y).
struct StableSite {
    const char* name;
    float x, y, z;
    float sx = 0.0f, sy = 0.0f;
};

inline constexpr StableSite kStables[] = {
    // Valentine, from the M1 and M1.5 test logs: the player always opens the menu standing around (-350, 766, 116),
    // 15 to 20 m from the old point (-360, 781, 116). The stable-hand ped was never found at runtime (the three
    // "candidates" in the M1.5 ped dump, 0x2FD9844A, 0xC8DA3400 and 0x400B3937, are horses: Shire Raven Black,
    // Arabian White, Tennessee Walker Chestnut), so the point is moved to about where the player stands.
    {"Valentine", -352.0f, 770.0f, 116.0f, -364.0f, 796.0f},  // stablehand seen near (-364, 796) in the 2026-12-05 tests
    {"Strawberry", -1817.1f, -568.64f, 155.98f},
    // Emerald Ranch (the stable south of the town): rsg-horses entry `rhodes`; the player stood 7.5 m from it. Position only, the
    // stablehand there has not been seen yet.
    {"Emerald Ranch", 1211.55f, -190.84f, 101.39f},
    {"Van Horn", 2968.86f, 792.97f, 51.4f},
    {"Saint Denis", 2512.28f, -1457.33f, 46.31f},
    {"Blackwater", -876.85f, -1365.55f, 43.53f},
    {"Tumbleweed", -5514.81f, -3040.25f, -2.39f},
};

}  // namespace hr::data
