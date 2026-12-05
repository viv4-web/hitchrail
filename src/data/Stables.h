#pragma once
// World positions of the Story Mode stables, used by Context for the "near a stable" check.
//
// Source: the stable-hand NPC positions in rexshack-redm/rsg-horses, shared/config.lua, commit
// 9f4885a472592042b3b11bdb2372ec5efb3635d2 (Config.StableSettings, field `coords`). Those are RedM
// resource settings, but RedM uses the game's own world coordinates. Only the numbers were taken (facts
// about the game world), no code. Which towns have a Story Mode stable: powerpyx.com "Red Dead
// Redemption 2 Stables Locations" (Valentine, Strawberry, Emerald Ranch, Van Horn, Saint Denis,
// Blackwater, Tumbleweed). Colter and Rhodes are in that config too but are not Story Mode stables
// in that list, so they are left out.
//
// The distance used is horizontal (x and y only). The point is the stable-hand, not the whole yard, so StableRadius (Hitchrail.ini) has to cover the
// hitching posts too. NOT YET VERIFIED IN GAME: when the menu key is refused, Hitchrail.log says how far
// away the nearest stable is and prints the player's position, so wrong entries can be corrected.

// Model of the stable-hand NPC in the Story Mode stables (Context also looks for this ped at runtime and
// measures to it when found). Name S_M_M_LiveryWorker_01, hash 0x8649EF17, seen at Valentine near (-364, 796)
// in the 2026-12-05 test (Vivek). The earlier guess U_M_M_BwmStablehand_01 (0xA27B73FE) was wrong. Whether every
// town's stable-hand uses this model is NOT YET VERIFIED IN GAME; the log says which source was used.

namespace hr::data {

inline constexpr unsigned kStablehandModel = 0x8649EF17;

// x, y, z: the entrance (where the player stands when the game opens its stable menu); the Hitchrail prompts show within
// kDeskRange of it. sx, sy: where the stablehand stands, used to spawn a taken-out horse and as the walk target when no
// stablehand ped is found at runtime (0, 0 = same as the entrance).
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
    {"Emerald Ranch", 1393.46f, 353.09f, 87.63f},
    {"Van Horn", 2968.86f, 792.97f, 51.4f},
    {"Saint Denis", 2512.28f, -1457.33f, 46.31f},
    {"Blackwater", -876.85f, -1365.55f, 43.53f},
    {"Tumbleweed", -5514.81f, -3040.25f, -2.39f},
};

}  // namespace hr::data
