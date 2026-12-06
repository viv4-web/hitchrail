#include "StoryGate.h"

#include "Config.h"
#include "Context.h"
#include "HorseInfo.h"
#include "GlobalsDump.h"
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

namespace {
// Two script globals found by diffing dumps (docs/NATIVES.md, "0.1.0-rot8"; rule changed in 1.0.0-rc1). Their indices belong to one game
// build: on any other RDR2.exe version nothing is read and the story gate is skipped (never locks), see rotation::gateLocked.
constexpr int kFlagA = 249;
constexpr int kFlagB = 35740;
constexpr int kFlagRef = 35253;  // logged beside them for reference, not used in the decision
constexpr const char* kTestedVersion = "1.0.1491.50";
constexpr ULONGLONG kCacheMs = 500;

struct Reading {
    bool versionOk = false;
    rotation::FlagRead a, b, ref;
    rotation::Story story = rotation::Story::Unknown;
};

const std::string& exeVersion() {
    static const std::string v = [] {
        wchar_t path[MAX_PATH];
        const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) return std::string();
        return log::fileVersion(path);
    }();
    return v;
}

rotation::FlagRead readFlag(int index) {
    rotation::FlagRead f;
    unsigned long long v = 0;
    if (GlobalsDump::readGlobal(index, v)) {
        f.ok = true;
        f.value = v;
    }
    return f;
}

Reading readNow() {
    Reading r;
    r.versionOk = exeVersion() == kTestedVersion;
    if (!r.versionOk) return r;  // indices may have moved: do not read
    r.a = readFlag(kFlagA);
    r.b = readFlag(kFlagB);
    r.ref = readFlag(kFlagRef);
    r.story = rotation::storyFromFlags(r.a, r.b);
    return r;
}

Reading g_cache;
ULONGLONG g_cacheAt = 0;
const Reading& cached() {
    const ULONGLONG now = GetTickCount64();
    if (g_cacheAt == 0 || now - g_cacheAt >= kCacheMs) {
        g_cache = readNow();
        g_cacheAt = now;
    }
    return g_cache;
}

std::string flagText(const rotation::FlagRead& f) {
    if (!f.ok) return "unreadable";
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%llx", f.value);
    return buf;
}
}  // namespace

rotation::Story state() {
    // What the gate sees: the detector's answer in On mode (Shadow and Off give Unknown).
    const rotation::Detector mode = config().storyGateDetector;
    if (mode != rotation::Detector::On) return rotation::Story::Unknown;
    return rotation::gateStory(mode, cached().story);
}

// The Debug-only override works only with DebugMenu=1 in the ini.
static bool ignoring() { return config().debugMenu && config().ignoreStoryGate; }

bool locked() {
    const rotation::Detector mode = config().storyGateDetector;
    if (mode == rotation::Detector::Off) return false;  // nothing is read, nothing locks
    const Reading& r = cached();
    return rotation::gateLocked(mode, r.versionOk, r.story, ignoring());
}

bool ignored() { return ignoring(); }

void logShadow(const char* why) {
    const rotation::Detector mode = config().storyGateDetector;
    if (mode == rotation::Detector::Off) return;
    g_cacheAt = 0;  // a fresh reading for the log line
    const Reading& r = cached();
    const char* actually = ignoring() ? "ignored" : locked() ? "locked" : "open";
    if (!r.versionOk) {
        // One WARN per session (script restarts after a save load do not repeat it).
        static bool warned = false;
        if (!warned) {
            warned = true;
            HR_WARN("untested game version, story gate skipped (RDR2.exe %s, tested %s)", exeVersion().empty() ? "?" : exeVersion().c_str(), kTestedVersion);
        }
        HR_INFO("story gate %s: RDR2.exe %s is not the tested %s, not read, gate skipped (gate actually: %s) [%s]", rotation::detectorName(mode),
                exeVersion().empty() ? "?" : exeVersion().c_str(), kTestedVersion, actually, why);
        return;
    }
    // Unknown reading (unreadable, 249 above 1, one of each...): one WARN per distinct pair of values, so a stuck value cannot flood the log.
    if (r.story == rotation::Story::Unknown) {
        static bool haveWarned = false;
        static rotation::FlagRead wa, wb;
        const bool same = haveWarned && wa.ok == r.a.ok && wa.value == r.a.value && wb.ok == r.b.ok && wb.value == r.b.value;
        if (!same) {
            haveWarned = true;
            wa = r.a;
            wb = r.b;
            HR_WARN("story gate: unexpected reading %d=%s %d=%s -> unknown, treated as locked [%s]", kFlagA, flagText(r.a).c_str(), kFlagB,
                    flagText(r.b).c_str(), why);
        }
    }
    HR_INFO("story gate %s: %d=%s %d=%s -> %s (gate actually: %s) [%d=%s reference] [%s]", mode == rotation::Detector::On ? "on" : "shadow", kFlagA,
            flagText(r.a).c_str(), kFlagB, flagText(r.b).c_str(), rotation::storyName(r.story), actually, kFlagRef, flagText(r.ref).c_str(), why);
}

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
    // rot8 log: the first script start of a session had no "10 s after script start" line, because the player left that save (pause menu,
    // load) before 10 s of script time had passed. If that is what happens, this line says so.
    if (g_probeAt != 0) HR_INFO("story gate: the previous script run ended before its 10 s check (the 10 s line is missing on purpose)");
    g_logged = false;
    g_probeAt = 0;
    g_cacheAt = 0;
    logShadow("script start");
    g_probeAt = GetTickCount64() + 10000;  // the world is not ready at the first frame: again 10 s later
    if (config().logLevel != log::Level::Debug) return;
    logCandidates("script start");
}

void tick() {
    if (g_probeAt != 0 && GetTickCount64() >= g_probeAt) {
        g_probeAt = 0;
        logShadow("10 s after script start");
        if (config().logLevel == log::Level::Debug) logCandidates("10 s after script start");
    }
    if (config().logLevel != log::Level::Debug) return;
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
