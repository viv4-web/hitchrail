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
// measures to it when found). Name U_M_M_BwmStablehand_01, hash 0xA27B73FE, from the PedHash list of
// scripthookrdr2dotnet (Zlib) at commit 0c607f51f31d14786c4d6cdaa54f3dde59e2bdb6. Whether every town's
// stable-hand uses this model is NOT YET VERIFIED IN GAME; the log says which source was used.

namespace hr::data {

inline constexpr unsigned kStablehandModel = 0xA27B73FE;

struct StableSite {
    const char* name;
    float x, y, z;
};

inline constexpr StableSite kStables[] = {
    // Corrected from the M1 test log: the table value (-365.2, 791.94) was ~12 m from where the player
    // actually uses the stable; refused at (-355.42, 780.53) with 15 m, used at (-359.94, 781.18, 116.21).
    {"Valentine", -360.0f, 781.0f, 116.0f},
    {"Strawberry", -1817.1f, -568.64f, 155.98f},
    {"Emerald Ranch", 1393.46f, 353.09f, 87.63f},
    {"Van Horn", 2968.86f, 792.97f, 51.4f},
    {"Saint Denis", 2512.28f, -1457.33f, 46.31f},
    {"Blackwater", -876.85f, -1365.55f, 43.53f},
    {"Tumbleweed", -5514.81f, -3040.25f, -2.39f},
};

}  // namespace hr::data
