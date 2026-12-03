#include "Context.h"

#include "Log.h"
#include "data/Stables.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace hr::Context {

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
};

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
    diff("nearStable", g_flags.nearStable, f.nearStable);
    if (!g_haveFlags || std::strcmp(g_flags.nearest, f.nearest) != 0)
        HR_DEBUG("context: nearest stable '%s' (%.0f m)", f.nearest, s.nearestDistance);
    g_flags = f;
    g_haveFlags = true;
}

}  // namespace

State evaluate(float stableRadius) {
    State s;
    Flags f;

    f.online = NETWORK::NETWORK_IS_SESSION_STARTED() || NETWORK::NETWORK_IS_IN_SESSION();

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
    for (const data::StableSite& site : data::kStables) {
        // Horizontal distance only: the stable-hand sits on a slope or a porch, and height says little.
        const float dx = pos.x - site.x, dy = pos.y - site.y;
        const float d = std::sqrt(dx * dx + dy * dy);
        if (best < 0.0f || d < best) {
            best = d;
            s.nearestStable = site.name;
        }
    }
    s.nearestDistance = best;
    f.nearStable = best >= 0.0f && best <= stableRadius;
    std::snprintf(f.nearest, sizeof f.nearest, "%s", s.nearestStable);

    if (f.online) s.reason = Reason::Online;
    else if (f.dead) s.reason = Reason::Dead;
    else if (!f.controlOn) s.reason = Reason::Cutscene;
    else if (f.mission) s.reason = Reason::Mission;
    else if (f.wanted) s.reason = Reason::Wanted;
    else if (!f.onFoot) s.reason = Reason::NotOnFoot;
    else if (!f.nearStable) s.reason = Reason::NotNearStable;
    else s.reason = Reason::Ok;

    logChanges(f, s);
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
        case Reason::NotNearStable: return "Go to a stable";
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
