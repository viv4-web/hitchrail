#include "StoryGate.h"

#include "Config.h"
#include "Context.h"
#include "HorseInfo.h"
#include "Log.h"
#include "data/PedModels.h"
#include "natives/natives.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace hr::StoryGate {

namespace {
bool g_logged = false;
rotation::Story g_last = rotation::Story::Unknown;
bool g_lastIgnore = false;
ULONGLONG g_probeAt = 0;  // when the delayed candidate log runs (0 = none pending)

bool startsWithNoCase(const char* s, const char* prefix) {
    for (; *prefix; ++s, ++prefix)
        if (!*s || ((*s | 0x20) != (*prefix | 0x20))) return false;
    return true;
}
}  // namespace

rotation::Story state() {
    // No detector is known (docs/NATIVES.md, "Story gate"). Unknown counts as locked since rot5. logCandidates() writes what could
    // become the detector; a build that finds a value that flips between the BEFORE and AFTER saves returns Open here.
    return rotation::Story::Unknown;
}

static bool ignoring() { return config().logLevel == log::Level::Debug && config().ignoreStoryGate; }

bool locked() { return rotation::storyLocked(state(), ignoring()); }

bool ignored() { return ignoring(); }

// Candidate values for the detector, one block in the log. Nothing here changes the game. No unlock or stat hash for the stables or
// the Hosea mission was found in public sources (the stable mods change the shop catalogue file, not a script flag), so none is
// invented: the horse-model probe below asks UNLOCK_IS_UNLOCKED / _VISIBLE / _IS_NEW with the horse model hashes, which is a guess
// that the breeds locked to a chapter use their model hash as unlock hash. If it reports 0 for all, the guess is wrong.
void logCandidates(const char* why) {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    HR_INFO("story state: ######## %s ########", why);
    HR_INFO("story state: gate=%s ignore-override=%d locked=%d", rotation::storyName(state()), ignoring() ? 1 : 0, locked() ? 1 : 0);
    // 1. In-game date and time: moves forward with the story (a proxy at best: the player can wait days before the mission).
    HR_INFO("story state: clock: year %d month %d day %d, %02d:%02d", CLOCK::GET_CLOCK_YEAR(), CLOCK::GET_CLOCK_MONTH(), CLOCK::GET_CLOCK_DAY_OF_MONTH(),
            CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES());
    // 2. Mission state.
    HR_INFO("story state: mission: GET_MISSION_FLAG=%d IS_MINIGAME_IN_PROGRESS=%d _IS_MISSION_CREATOR_ACTIVE=%d control=%d wanted=%d", MISC::GET_MISSION_FLAG(),
            MISC::IS_MINIGAME_IN_PROGRESS(), MISC::_IS_MISSION_CREATOR_ACTIVE(), PLAYER::IS_PLAYER_CONTROL_ON(player), PLAYER::GET_PLAYER_WANTED_LEVEL(player));
    // 3. Who is the player (Arthur in chapters 1 to 6, John in the epilogue).
    const Hash pm = ENTITY::GET_ENTITY_MODEL(me);
    const char* pn = horse::pedModelName(pm);
    HR_INFO("story state: player model 0x%08X (%s)", pm, pn ? pn : "unknown");
    // 4. The game's own save/story name is not readable by a native; the stable: nearest stable and whether its worker has a blip.
    const Context::State cs = Context::evaluate(config().stableRadius);
    HR_INFO("story state: nearest stable %s at %.0f m, stablehand ped %d (source %s)", cs.nearestStable, cs.nearestDistance, cs.stablehand, cs.source);
    if (cs.stablehand != 0) {
        const Blip b = MAP::GET_BLIP_FROM_ENTITY(cs.stablehand);
        HR_INFO("story state: stablehand blip handle %d exists=%d", b, MAP::DOES_BLIP_EXIST(b));
    } else {
        HR_INFO("story state: stablehand blip: no stablehand ped within reach, not read");
    }
    // 5. Horse-model unlock probe.
    int total = 0, unlocked = 0, visible = 0, isNew = 0;
    std::vector<std::string> hits;
    for (unsigned i = 0; i < data::kPedModelCount; ++i) {
        const data::PedModel& m = data::kPedModels[i];
        if (!startsWithNoCase(m.name, "A_C_Horse")) continue;
        ++total;
        const bool u = UNLOCK::UNLOCK_IS_UNLOCKED(m.hash) != 0, v = UNLOCK::UNLOCK_IS_VISIBLE(m.hash) != 0, n = UNLOCK::_UNLOCK_IS_NEW(m.hash) != 0;
        unlocked += u;
        visible += v;
        isNew += n;
        if (u || v || n) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "%s=%s%s%s", m.name, u ? "U" : "", v ? "V" : "", n ? "N" : "");
            hits.push_back(buf);
        }
    }
    HR_INFO("story state: horse-model unlock probe: %d horse models, unlocked=%d visible=%d new=%d (U unlocked, V visible, N new)", total, unlocked, visible, isNew);
    std::string line;
    int perLine = 0;
    for (const std::string& h : hits) {
        line += (line.empty() ? "" : ", ") + h;
        if (++perLine == 4) {
            HR_INFO("story state: probe: %s", line.c_str());
            line.clear();
            perLine = 0;
        }
    }
    if (!line.empty()) HR_INFO("story state: probe: %s", line.c_str());
    HR_INFO("story state: ######## end ########");
}

void onScriptStart() {
    g_logged = false;
    g_probeAt = 0;
    if (config().logLevel != log::Level::Debug) return;
    logCandidates("script start");
    g_probeAt = GetTickCount64() + 10000;  // the world is not ready at the first frame: again 10 s later
}

void tick() {
    if (config().logLevel != log::Level::Debug) return;
    if (g_probeAt != 0 && GetTickCount64() >= g_probeAt) {
        g_probeAt = 0;
        logCandidates("10 s after script start");
    }
    const rotation::Story s = state();
    const bool ign = ignoring();
    if (g_logged && s == g_last && ign == g_lastIgnore) return;
    HR_DEBUG("story gate: %s%s, %s (%s)", rotation::storyName(s), ign ? " (ignored: Ignore story gate is on)" : "", locked() ? "LOCKED" : "not locked",
             g_logged ? "changed" : "session load");
    g_logged = true;
    g_last = s;
    g_lastIgnore = ign;
}

}  // namespace hr::StoryGate
