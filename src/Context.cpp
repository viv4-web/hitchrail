#include "Context.h"

#include "HorseInfo.h"
#include "Log.h"
#include "StableRules.h"
#include "data/Stables.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace hr::Context {

// True while a multiplayer (Red Dead Online) session is started or the player is in one. The same test the Context has used since M1 (never
// true in Story Mode in any test so far). NETWORK_IS_GAME_IN_PROGRESS is only logged by logOnlineProbe, not used, until it is seen to be 0
// in Story Mode.
bool online() { return NETWORK::NETWORK_IS_SESSION_STARTED() || NETWORK::NETWORK_IS_IN_SESSION(); }

void logOnlineProbe() {
    HR_INFO("online check: NETWORK_IS_SESSION_STARTED=%d NETWORK_IS_IN_SESSION=%d (both used) NETWORK_IS_GAME_IN_PROGRESS=%d NETWORK_IS_SESSION_ACTIVE=%d (logged only)",
            NETWORK::NETWORK_IS_SESSION_STARTED() ? 1 : 0, NETWORK::NETWORK_IS_IN_SESSION() ? 1 : 0, NETWORK::NETWORK_IS_GAME_IN_PROGRESS() ? 1 : 0,
            NETWORK::NETWORK_IS_SESSION_ACTIVE() ? 1 : 0);
}

namespace {

// The raw facts behind a State, kept so any single change can be logged.
struct Flags {
    bool online = false;
    bool dead = false;
    bool controlOn = true;
    bool mission = false;
    bool wanted = false;
    bool onFoot = true;
    bool nearStable = false;
    char nearest[32] = "";
    char source[16] = "";
};

bool g_logPeds = false;  // set once per stable approach: list the nearby ped models at Debug level
State g_state;
Flags g_flags;
bool g_haveFlags = false;
ULONGLONG g_lastEval = 0;

void logChanges(const Flags& f, const State& s) {
    auto diff = [&](const char* label, bool was, bool now) {
        if (!g_haveFlags || was != now) HR_DEBUG("context: %s %s -> %s", label, was ? "true" : "false", now ? "true" : "false");
    };
    diff("online", g_flags.online, f.online);
    diff("dead", g_flags.dead, f.dead);
    diff("controlOn", g_flags.controlOn, f.controlOn);
    diff("mission", g_flags.mission, f.mission);
    diff("wanted", g_flags.wanted, f.wanted);
    diff("onFoot", g_flags.onFoot, f.onFoot);
    if ((!g_haveFlags || !g_flags.nearStable) && f.nearStable) {  // once per approach
        g_logPeds = true;
        HR_INFO("Stable approach: %s, position source '%s' at (%.2f, %.2f, %.2f); player (%.2f, %.2f, %.2f), %.1f m",
                s.nearestStable, s.source, s.stableX, s.stableY, s.stableZ, s.x, s.y, s.z, s.nearestDistance);
    }
    if (g_haveFlags && g_flags.nearStable != f.nearStable)
        HR_DEBUG("context: nearStable %s -> %s; player (%.2f, %.2f, %.2f), %s '%s' at (%.2f, %.2f, %.2f), %.1f m",
                 g_flags.nearStable ? "true" : "false", f.nearStable ? "true" : "false", s.x, s.y, s.z, s.source, s.nearestStable,
                 s.stableX, s.stableY, s.stableZ, s.nearestDistance);
    else if (!g_haveFlags)
        HR_DEBUG("context: nearStable %s (first reading)", f.nearStable ? "true" : "false");
    if (!g_haveFlags || std::strcmp(g_flags.source, f.source) != 0)
        HR_DEBUG("context: stable position source is '%s' for %s: (%.2f, %.2f, %.2f); player (%.2f, %.2f, %.2f), %.1f m",
                f.source, f.nearest, s.stableX, s.stableY, s.stableZ, s.x, s.y, s.z, s.nearestDistance);
    if (!g_haveFlags || std::strcmp(g_flags.nearest, f.nearest) != 0)
        HR_DEBUG("context: nearest stable '%s' (%.0f m)", f.nearest, s.nearestDistance);
    g_flags = f;
    g_haveFlags = true;
}

// Look for the stable-hand ped within kPedSearchRange of the player. GET_PED_NEARBY_PEDS takes an array whose first slot
// is its capacity and fills the following slots with ped handles (8-byte script slots). A ped counts only with a known
// model and within kPedAnchorRange of a table stable point (StableRules.h); *site is that stable's table index.
bool findStablehand(Ped player, const Vector3& pos, float* ox, float* oy, float* oz, Ped* handle, int* site) {
    constexpr int kMax = 32;
    alignas(8) std::int64_t buf[kMax + 1] = {};
    buf[0] = kMax;
    const int n = PED::GET_PED_NEARBY_PEDS(player, reinterpret_cast<Any*>(buf), -1, 0);
    float bestD = stable::kPedSearchRange;
    bool found = false;
    for (int i = 0; i < n && i < kMax; ++i) {
        const Ped p = static_cast<Ped>(buf[i + 1]);
        if (p == 0 || p == player || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
        const Hash model = ENTITY::GET_ENTITY_MODEL(p);
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, true, false);
        const float d = stable::dist2d(pos.x, pos.y, c.x, c.y);
        int idx = -1;
        if (!stable::pedCounts(model, c.x, c.y, &idx)) continue;
        if (d < bestD) {
            bestD = d;
            *ox = c.x; *oy = c.y; *oz = c.z;
            *handle = p;
            *site = idx;
            found = true;
        }
    }
    return found;
}

// Once per stable approach (Debug): every ped within 60 m with its model hash, whether or not the stable-hand was
// found, so the real stable-hand model can be identified from a player's log. Runs right after the approach is
// detected, whatever the distance to the stable.
void dumpNearbyPeds(Ped player, const Vector3& pos) {
    constexpr int kMax = 32;
    alignas(8) std::int64_t buf[kMax + 1] = {};
    buf[0] = kMax;
    const int n = PED::GET_PED_NEARBY_PEDS(player, reinterpret_cast<Any*>(buf), -1, 0);
    HR_DEBUG("context: stable approach ped dump: GET_PED_NEARBY_PEDS returned %d (player at %.2f, %.2f, %.2f)", n, pos.x, pos.y, pos.z);
    for (int i = 0; i < n && i < kMax; ++i) {
        const Ped p = static_cast<Ped>(buf[i + 1]);
        if (p == 0 || p == player || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, true, false);
        const float dx = pos.x - c.x, dy = pos.y - c.y;
        const float d = std::sqrt(dx * dx + dy * dy);
        if (d > 60.0f) continue;
        const Hash m = ENTITY::GET_ENTITY_MODEL(p);
        const char* name = horse::pedModelName(m);
        HR_DEBUG("context: ped model 0x%08X (%s) at %.1f m (%.2f, %.2f, %.2f)", m, name ? name : "unknown model", d, c.x, c.y, c.z);
    }
}

// GET_MISSION_FLAG went false -> true at 21:24:57 in the M1 test while the player was in free roam near the
// stable, so a single reading proves nothing. The flag only counts once it has been true for 5 s in a row.
// Every change of the raw flag is logged at Info with the position, so the cause can be found from logs.
ULONGLONG g_missionEdgeMs = 0;

bool debouncedMission(bool raw) {
    static bool prevRaw = false;
    static ULONGLONG since = 0;
    const ULONGLONG now = GetTickCount64();
    if (raw != prevRaw) {
        prevRaw = raw;
        since = now;
        g_missionEdgeMs = now;
        const Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true, false);
        HR_INFO("context: raw GET_MISSION_FLAG %s at player (%.2f, %.2f, %.2f)", raw ? "false -> true" : "true -> false", p.x, p.y, p.z);
    }
    return raw && now - since >= 5000;
}

}  // namespace

// Every ped within kPedSearchRange of the player with its model hash, at Info level. Called when the menu key is refused for
// "not near a stable" and from "Log nearby horses", so a stable whose stablehand has an unknown model shows up in the log.
void logNearbyPeds(const char* why) {
    const Ped player = PLAYER::PLAYER_PED_ID();
    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(player, true, false);
    constexpr int kMax = 32;
    alignas(8) std::int64_t buf[kMax + 1] = {};
    buf[0] = kMax;
    const int n = PED::GET_PED_NEARBY_PEDS(player, reinterpret_cast<Any*>(buf), -1, 0);
    HR_INFO("peds (%s): GET_PED_NEARBY_PEDS returned %d, player at (%.2f, %.2f, %.2f)", why, n, pos.x, pos.y, pos.z);
    for (unsigned m : data::kStablehandModels) {
        const char* kn = horse::pedModelName(m);
        HR_INFO("peds (%s): known stablehand model 0x%08X (%s)", why, m, kn ? kn : "unknown model");
    }
    for (int i = 0; i < n && i < kMax; ++i) {
        const Ped p = static_cast<Ped>(buf[i + 1]);
        if (p == 0 || p == player || !ENTITY::DOES_ENTITY_EXIST(p)) continue;
        const Vector3 c = ENTITY::GET_ENTITY_COORDS(p, true, false);
        const float d = stable::dist2d(pos.x, pos.y, c.x, c.y);
        if (d > stable::kPedSearchRange) continue;
        const Hash m = ENTITY::GET_ENTITY_MODEL(p);
        const char* name = horse::pedModelName(m);
        int site = -1;
        HR_INFO("peds (%s): model 0x%08X (%s) at %.1f m (%.2f, %.2f, %.2f)%s", why, m, name ? name : "unknown model", d, c.x, c.y, c.z,
                stable::pedCounts(m, c.x, c.y, &site) ? " <- counts as a stablehand" : "");
    }
}

unsigned long long lastMissionEdgeMs() { return g_missionEdgeMs; }

State evaluate(float stableRadius) {
    State s;
    Flags f;

    f.online = online();

    const Player player = PLAYER::PLAYER_ID();
    const Ped ped = PLAYER::PLAYER_PED_ID();

    f.dead = ENTITY::IS_ENTITY_DEAD(ped);
    f.controlOn = PLAYER::IS_PLAYER_CONTROL_ON(player);
    f.mission = MISC::GET_MISSION_FLAG();
    f.wanted = PLAYER::GET_PLAYER_WANTED_LEVEL(player) > 0 || LAW::IS_LAW_INCIDENT_ACTIVE(player);
    f.onFoot = PED::IS_PED_ON_FOOT(ped) && !PED::IS_PED_ON_MOUNT(ped) && !PED::IS_PED_IN_ANY_VEHICLE(ped, false);

    const Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true, false);
    s.x = pos.x;
    s.y = pos.y;
    s.z = pos.z;

    float best = -1.0f;
    float bx = 0, by = 0, bz = 0;
    float hx = 0, hy = 0;
    for (const data::StableSite& site : data::kStables) {
        // Horizontal distance only: the stable-hand sits on a slope or a porch, and height says little.
        const float d = stable::dist2d(pos.x, pos.y, site.x, site.y);
        if (best < 0.0f || d < best) {
            best = d;
            s.nearestStable = site.name;
            bx = site.x; by = site.y; bz = site.z;
            hx = site.sx != 0.0f ? site.sx : site.x;
            hy = site.sy != 0.0f ? site.sy : site.y;
        }
    }
    s.handX = hx; s.handY = hy; s.handZ = bz;
    s.deskDistance = stable::dist2d(pos.x, pos.y, hx, hy);
    s.source = "table";
    // Within reach of a table point: look for the stable-hand ped (known model, anchored to a table point) and measure to it
    // when found. No ped found: the table point and the normal StableRadius stay in force.
    if (stable::worthSearching(pos.x, pos.y)) {
        float px = 0, py = 0, pz = 0;
        Ped hand = 0;
        int site = -1;
        if (findStablehand(ped, pos, &px, &py, &pz, &hand, &site)) {
            s.stablehand = hand;
            s.handX = px; s.handY = py; s.handZ = pz;
            s.nearestStable = data::kStables[site].name;
            const data::StableSite& st = data::kStables[site];  // the table side of deskDistance belongs to the stable the ped is at
            hx = st.sx != 0.0f ? st.sx : st.x;
            hy = st.sy != 0.0f ? st.sy : st.y;
            s.source = "stablehand";
            bx = px; by = py; bz = pz;
            best = stable::dist2d(pos.x, pos.y, px, py);
            s.deskDistance = stable::deskDistance(pos.x, pos.y, true, px, py, hx, hy);
        }
    }
    s.stableX = bx; s.stableY = by; s.stableZ = bz;
    s.nearestDistance = best;
    f.nearStable = best >= 0.0f && best <= stableRadius;
    std::snprintf(f.nearest, sizeof f.nearest, "%s", s.nearestStable);
    std::snprintf(f.source, sizeof f.source, "%s", s.source);
    f.mission = debouncedMission(f.mission);

    if (f.online) s.reason = Reason::Online;
    else if (f.dead) s.reason = Reason::Dead;
    else if (!f.controlOn) s.reason = Reason::Cutscene;
    else if (f.mission) s.reason = Reason::Mission;
    else if (f.wanted) s.reason = Reason::Wanted;
    else if (!f.onFoot) s.reason = Reason::NotOnFoot;
    else if (!f.nearStable) s.reason = Reason::NotNearStable;
    else s.reason = Reason::Ok;
    s.atDesk = s.reason == Reason::Ok && s.deskDistance >= 0.0f && s.deskDistance <= kDeskRange;

    logChanges(f, s);
    if (g_logPeds) {
        g_logPeds = false;
        dumpNearbyPeds(ped, pos);
    }
    g_state = s;  // a fresh evaluation also refreshes the cache, so update() never serves something older
    g_lastEval = GetTickCount64();
    return s;
}

const State& update(float stableRadius) {
    const ULONGLONG now = GetTickCount64();
    if (g_lastEval == 0 || now - g_lastEval >= 250) evaluate(stableRadius);
    return g_state;
}

const char* message(Reason reason) {
    switch (reason) {
        case Reason::Ok: return "";
        case Reason::Online: return "Hitchrail is for Story Mode only";
        case Reason::Dead: return "Not while dead";
        case Reason::Cutscene: return "Not during a cutscene";
        case Reason::Mission: return "Not during a mission";
        case Reason::Wanted: return "Not while wanted";
        case Reason::NotOnFoot: return "Dismount first";
        case Reason::NotNearStable: return "Go to a stablehand";
    }
    return "";
}

const char* name(Reason reason) {
    switch (reason) {
        case Reason::Ok: return "Ok";
        case Reason::Online: return "Online";
        case Reason::Dead: return "Dead";
        case Reason::Cutscene: return "Cutscene";
        case Reason::Mission: return "Mission";
        case Reason::Wanted: return "Wanted";
        case Reason::NotOnFoot: return "NotOnFoot";
        case Reason::NotNearStable: return "NotNearStable";
    }
    return "?";
}

}  // namespace hr::Context
