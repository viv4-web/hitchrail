#include "StableOps.h"

#include "Config.h"
#include "Context.h"
#include "HorseInfo.h"
#include "HorseKeeper.h"
#include "HorseSnapshot.h"
#include "NameMemory.h"
#include "NameProbe.h"
#include "Log.h"
#include "Rotation.h"
#include "Storage.h"
#include "StoryGate.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace hr::StableOps {

namespace {

constexpr float kTargetRadius = 15.0f;     // metres: the horse must be this close to the player
constexpr ULONGLONG kWalkMs = 3000, kFadeMs = 1000, kOutCheckMs = 1000, kAutoCheckMs = 250;

std::deque<std::string> g_notices;
void notify(const std::string& t) { g_notices.push_back(t); }

std::string fingerprintOf(const storage::HorseRecord& r) { return rotation::fingerprint(r.model, r.gender == 1, r.components); }

std::string stateOf(const storage::HorseRecord& r) {
    return r.stats.is_object() && r.stats.contains("state") && r.stats["state"].is_string() ? r.stats["state"].get<std::string>() : rotation::kStateStored;
}

bool setState(const std::string& id, const char* state) {
    const storage::HorseRecord* r = Storage::find(id);
    if (!r) return false;
    storage::HorseRecord copy = *r;
    if (!copy.stats.is_object()) copy.stats = nlohmann::json::object();
    copy.stats["state"] = state;
    return Storage::upsert(copy);
}

float dist(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// The three getters, read now.
rotation::Facts readFacts(Ped h) {
    const Player player = PLAYER::PLAYER_ID();
    rotation::Facts f;
    f.handle = h;
    f.saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
    f.temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player);
    f.exists = h != 0 && ENTITY::DOES_ENTITY_EXIST(h);
    f.alive = f.exists && !ENTITY::IS_ENTITY_DEAD(h);
    f.components = f.exists ? PED::_GET_NUM_COMPONENTS_IN_PED(h) : 0;
    return f;
}

const char* verdictName(rotation::Verdict v) {
    switch (v) {
        case rotation::Verdict::Ok: return "Ok";
        case rotation::Verdict::Saddled: return "Saddled";
        case rotation::Verdict::NotFormer: return "NotFormer";
        case rotation::Verdict::NotReady: return "NotReady";
    }
    return "?";
}

void debugLine(const char* what, const rotation::Facts& f) {
    HR_DEBUG("rotation: %s: handle=%d saddle=%d temp=%d exists=%d alive=%d components=%d -> %s", what, f.handle, f.saddle, f.temp, f.exists, f.alive,
             f.components, verdictName(rotation::check(f)));
}

std::string labelOf(Ped h) { return h != 0 && ENTITY::DOES_ENTITY_EXIST(h) ? horse::coatLabel(ENTITY::GET_ENTITY_MODEL(h)) : "Horse"; }

enum class Phase { Idle, Walking, Fading };
struct Job {
    Phase phase = Phase::Idle;
    Ped horse = 0;
    std::string recordId, name;
    bool reuse = false;  // the record already existed as "out"
    ULONGLONG since = 0;
};
Job g_job;

// ---- "out" records: record id -> the horse that was taken out ---------------------------------------------------
struct Reapply { int horse = 0; nlohmann::json stats; ULONGLONG at = 0; };
Reapply g_reapply;
std::set<int> g_made;  // handles of horses Hitchrail created (exp2 honour hunt)
std::map<std::string, rotation::OutTracker> g_out;
ULONGLONG g_lastOutCheck = 0;

void outUpkeep() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_lastOutCheck < kOutCheckMs) return;
    g_lastOutCheck = now;
    std::vector<std::string> outIds;
    for (const storage::HorseRecord& r : Storage::data().horses)
        if (stateOf(r) == rotation::kStateOut) outIds.push_back(r.id);
    for (const std::string& id : outIds) {
        if (g_job.phase != Phase::Idle && id == g_job.recordId) continue;  // a store job is working on this record
        const storage::HorseRecord* rec = Storage::find(id);
        if (!rec) continue;
        const std::string name = rec->name;
        auto it = g_out.find(id);
        if (it == g_out.end()) {  // a new session or another profile's record: no horse can be out
            if (setState(id, rotation::kStateStored)) HR_INFO("Out: '%s' (%s) has no horse in this session, back to stored", name.c_str(), id.c_str());
            continue;
        }
        const Player player = PLAYER::PLAYER_ID();
        const int saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
        const bool exists = it->second.handle != 0 && ENTITY::DOES_ENTITY_EXIST(it->second.handle);
        switch (rotation::outStep(it->second, saddle, exists)) {
            case rotation::OutAction::Keep: break;
            case rotation::OutAction::DropRecord: {
                // The game owns the horse now. Saddling it registered it as a new horse (rot2 test: bonding level 1, sell price $48
                // instead of $120): put the stored attributes back, and log them before and after.
                const nlohmann::json stats = rec->stats;
                const int owned = it->second.handle;
                const storage::HorseRecord keptRec = *rec;  // the record is dropped below; the keeper and the name memory work from this copy
                NameProbe::logOwnership(owned, "saddled, before Hitchrail writes anything");
                NameProbe::logState(owned, "after saddling, values the game gave it (before Hitchrail writes)");
                HorseSnapshot::applyAttributes(owned, stats, "after saddling");
                NameProbe::logState(owned, "after saddling, after Hitchrail attribute write");
                g_reapply = {owned, stats, GetTickCount64() + 2500};  // the game may overwrite them while it registers the horse
                // exp2: the game keeps no Hitchrail name, so it is remembered by look; the keeper puts name, look, sex, state and ranks back.
                Storage::rememberName(names::lookFingerprint(keptRec.model, keptRec.assets), keptRec.givenName);
                HorseKeeper::schedule(owned, HorseKeeper::fromRecord(keptRec), "after saddling", {500, 2500, 5000});
                NameProbe::logOwnership(owned, "saddled, record dropped");
                if (Storage::remove(id)) {
                    HR_INFO("Out: '%s' (%s) became your saddle horse (handle %d); the game owns it now, record dropped", name.c_str(), id.c_str(), it->second.handle);
                    g_out.erase(it);
                    notify(name + " is yours now");
                } else {
                    HR_ERROR("Out: could not drop the record of '%s'; it stays so it exists once in the game and once here", name.c_str());
                }
                break;
            }
            case rotation::OutAction::BackToStored:
                if (setState(id, rotation::kStateStored)) {
                    HR_INFO("Out: '%s' (%s) is gone from the world and was never saddled, back to stored", name.c_str(), id.c_str());
                    g_out.erase(it);
                    notify(name + " is back at Hitchrail");
                }
                break;
        }
    }
    for (auto it = g_out.begin(); it != g_out.end();) {  // forget trackers whose record is gone
        if (g_job.phase != Phase::Idle && it->first == g_job.recordId) { ++it; continue; }
        const storage::HorseRecord* rec = Storage::find(it->first);
        it = (rec && stateOf(*rec) == rotation::kStateOut) ? std::next(it) : g_out.erase(it);
    }
}

// Positions kept in a record: stats.pos = where the horse stood when it was stored, stats.unsaddled = where it stood when the saddle
// came off (seen by the auto-store watch), each [x, y, z]. The re-created-horse rule uses them (Rotation.h).
nlohmann::json posJson(const Vector3& v) { return nlohmann::json::array({v.x, v.y, v.z}); }

bool readPos(const nlohmann::json& stats, const char* key, Vector3& out) {
    if (!stats.is_object() || !stats.contains(key) || !stats[key].is_array() || stats[key].size() != 3) return false;
    for (int i = 0; i < 3; ++i)
        if (!stats[key][i].is_number()) return false;
    out.x = stats[key][0].get<float>();
    out.y = stats[key][1].get<float>();
    out.z = stats[key][2].get<float>();
    return true;
}

// Distance from `at` to the nearest stored position of the record, -1 if it has none.
float distanceToRecord(const storage::HorseRecord& r, const Vector3& at) {
    float best = -1.0f;
    for (const char* key : {"pos", "unsaddled"}) {
        Vector3 p{};
        if (!readPos(r.stats, key, p)) continue;
        const float d = dist(p, at);
        if (best < 0.0f || d < best) best = d;
    }
    return best;
}

Ped g_unsaddledHorse = 0;  // the horse whose unsaddled position is known
Vector3 g_unsaddledAt{};

// Write the positions into the record just before its horse is deleted.
void stampPositions(const std::string& id, Ped horse) {
    const storage::HorseRecord* r = Storage::find(id);
    if (!r || !ENTITY::DOES_ENTITY_EXIST(horse)) return;
    storage::HorseRecord copy = *r;
    if (!copy.stats.is_object()) copy.stats = nlohmann::json::object();
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(horse, true, false);
    copy.stats["pos"] = posJson(at);
    const bool unsaddled = g_unsaddledHorse == horse;
    if (unsaddled) copy.stats["unsaddled"] = posJson(g_unsaddledAt);
    if (Storage::upsert(copy)) HR_INFO("Store: positions kept in record '%s': stored at (%.1f, %.1f, %.1f)%s", id.c_str(), at.x, at.y, at.z, unsaddled ? ", unsaddled position too" : "");
    else HR_WARN("Store: could not keep the positions in record '%s'", id.c_str());
}

// rot3 emptied the temp slot (SET_PED_AS_TEMP_PLAYER_HORSE(player, 0)) before deleting a stored horse. The rot3 log shows it did
// not help: the slot went 937986 -> 0, the horse was deleted, and the game still re-created it after save + reload. It is also the
// one rot3 change to the Store path that runs before every take-out, so it is gone. Only a read of the slot is logged now.
void logTempSlot(const char* when, Ped horse) {
    const Ped slot = PLAYER::_GET_TEMP_PLAYER_HORSE(PLAYER::PLAYER_ID());
    HR_INFO("Store: temp slot %s: _GET_TEMP_PLAYER_HORSE=%d (the horse is %d)", when, slot, horse);
}

// ---- The store job --------------------------------------------------------------------------------------------
void rollback(const char* why) {
    if (g_job.horse != 0 && ENTITY::DOES_ENTITY_EXIST(g_job.horse)) {
        ENTITY::RESET_ENTITY_ALPHA(g_job.horse);
        TASK::CLEAR_PED_TASKS(g_job.horse, false, false);
    }
    // A reused record was never changed (it stays "out" until the horse is gone), so only a new record is removed.
    const bool undone = g_job.reuse ? true : Storage::remove(g_job.recordId);
    HR_WARN("Store: %s; record '%s' %s", why, g_job.recordId.c_str(), undone ? "rolled back" : "COULD NOT be rolled back");
    notify(undone ? g_job.name + " could not be stored: " + why : g_job.name + " could not be stored (" + why + "); it is also in your Hitchrail file");
    g_job = Job{};
}

void finishStore() {
    const rotation::Facts f = readFacts(g_job.horse);
    debugLine("store, at the moment of deleting", f);
    if (rotation::check(f) != rotation::Verdict::Ok) {
        rollback("the horse no longer passes the ownership test");
        return;
    }
    // The record must be in the file before the horse is deleted; the notice follows only when the horse is really gone.
    if (rotation::storeEnd(Storage::find(g_job.recordId) != nullptr, false) == rotation::StoreEnd::NoRecord) {
        rollback(rotation::storeEndFailure(rotation::StoreEnd::NoRecord));
        return;
    }
    stampPositions(g_job.recordId, g_job.horse);
    // A reused record is marked "stored" BEFORE the delete, so "stored" is only said when the saved record says stored and the horse is gone.
    if (g_job.reuse && !setState(g_job.recordId, rotation::kStateStored)) {
        rollback("the record could not be marked stored");
        return;
    }
    logTempSlot("before the delete", g_job.horse);
    HorseSnapshot::removeFromWorld(g_job.horse);
    const bool gone = !ENTITY::DOES_ENTITY_EXIST(g_job.horse);
    const rotation::StoreEnd end = rotation::storeEnd(Storage::find(g_job.recordId) != nullptr, gone);
    if (end != rotation::StoreEnd::Stored) {
        if (g_job.reuse) setState(g_job.recordId, rotation::kStateOut);  // the horse is still in the world: the record says out again
        rollback(rotation::storeEndFailure(end));
        return;
    }
    logTempSlot("after the delete", g_job.horse);
    if (g_job.reuse) g_out.erase(g_job.recordId);
    HR_INFO("Store: '%s' stored at Hitchrail (record '%s', record saved, horse gone)", g_job.name.c_str(), g_job.recordId.c_str());
    notify(g_job.name + " stored at Hitchrail");
    g_job = Job{};
}

void jobTick() {
    if (g_job.phase == Phase::Idle) return;
    const ULONGLONG now = GetTickCount64();
    const rotation::Facts f = readFacts(g_job.horse);
    const bool ridden = f.exists && PED::_GET_RIDER_OF_MOUNT(g_job.horse, false) != 0;
    if (rotation::check(f) != rotation::Verdict::Ok || ridden) {
        debugLine("store, on the way", f);
        rollback(ridden ? "someone mounted the horse" : "the horse no longer passes the ownership test");
        return;
    }
    if (g_job.phase == Phase::Walking) {
        if (now - g_job.since >= kWalkMs) {
            g_job.phase = Phase::Fading;
            g_job.since = now;
            HR_DEBUG("store: fading %d", g_job.horse);
        }
        return;
    }
    const ULONGLONG t = now - g_job.since;
    if (t >= kFadeMs) {
        finishStore();
        return;
    }
    ENTITY::SET_ENTITY_ALPHA(g_job.horse, static_cast<int>(255 - 255 * t / kFadeMs), false);
}

// ---- Auto-store -----------------------------------------------------------------------------------------------
rotation::AutoState g_auto;
ULONGLONG g_lastAuto = 0;
// The window runs from the last SCRIPT start (onScriptStart), not from the DLL load: Script Hook restarts the script on every save
// load while the DLL stays loaded. rot3 measured from the DLL load, so in the rot3 test (reload 14 min after the game started) the
// window was long over and the check never ran: the log has no "re-created check" line at all.
ULONGLONG g_startedAt = GetTickCount64();
constexpr ULONGLONG kRecreatedWindowMs = 180000;  // the game's copy appears when the save loads; later temp horses are never touched
int g_lastCheckedStored = -1;
std::set<int> g_seenSaddle;  // every saddle horse handle seen this session
int g_lastTempChecked = 0;
ULONGLONG g_lastRecreatedCheck = 0;

// A temp horse that is not ours (never the saddle horse this session, not taken out by us) and matches a STORED record is the
// game's re-created copy of a horse Hitchrail holds: remove it, so a horse is never in the game and at Hitchrail at once.
void recreatedTick() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_lastRecreatedCheck < 500) return;
    g_lastRecreatedCheck = now;
    std::string why;
    if (!gateAllows(why) || busy() || NETWORK::NETWORK_IS_SESSION_STARTED()) return;
    const Player player = PLAYER::PLAYER_ID();
    const Ped temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player);
    if (now - g_startedAt > kRecreatedWindowMs) return;
    int storedCount = 0;
    for (const storage::HorseRecord& r : Storage::data().horses)
        if (stateOf(r) == rotation::kStateStored) ++storedCount;
    if (temp == 0 || (temp == g_lastTempChecked && storedCount == g_lastCheckedStored) || !ENTITY::DOES_ENTITY_EXIST(temp)) return;
    const rotation::Facts f = readFacts(temp);
    if (rotation::check(f) == rotation::Verdict::NotReady) return;  // components not there yet: look again next time
    g_lastTempChecked = temp;
    g_lastCheckedStored = storedCount;
    bool trackedOut = false;
    for (const auto& [id, tr] : g_out)
        if (tr.handle == temp) trackedOut = true;
    const bool seen = g_seenSaddle.count(temp) != 0;
    const bool ridden = PED::_GET_RIDER_OF_MOUNT(temp, false) != 0;
    debugLine("new temp horse", f);
    if (trackedOut || seen || ridden) {
        HR_DEBUG("re-created check: horse %d skipped (trackedOut=%d seenAsSaddle=%d ridden=%d)", temp, trackedOut, seen, ridden);
        return;
    }
    HorseSnapshot::Result snap = HorseSnapshot::take(temp);
    if (!snap.ok) {
        HR_INFO("re-created check: temp horse %d could not be read (%s), left alone", temp, snap.error.c_str());
        return;
    }
    const std::string fp = fingerprintOf(snap.record);
    const storage::HorseRecord* match = nullptr;
    rotation::Match kind = rotation::Match::None;
    float shownDist = -1.0f;
    const Vector3 tempAt = ENTITY::GET_ENTITY_COORDS(temp, true, false);
    for (const storage::HorseRecord& r : Storage::data().horses) {
        if (stateOf(r) != rotation::kStateStored) continue;
        const float d = distanceToRecord(r, tempAt);
        const rotation::Match m = rotation::recreatedMatch(snap.record.model, fp, r.model, fingerprintOf(r), d);
        if (m == rotation::Match::None) continue;
        const bool better = !match ? true : (m == rotation::Match::Exact && kind != rotation::Match::Exact);
        if (rotation::isCopy(m) ? better : !match) {  // a skipped record is only remembered for the log while nothing matches
            match = rotation::isCopy(m) ? &r : nullptr;
            kind = m;
            shownDist = d;
        }
    }
    const std::string how = std::string(rotation::matchName(kind)) + (shownDist >= 0.0f ? ", " + std::to_string(static_cast<int>(shownDist)) + " m from the stored position" : "");
    HR_INFO("re-created check: temp horse %d (%s, model %s) at (%.1f, %.1f, %.1f), %.0f s after the script started, never the saddle horse, not ridden: %s", temp,
            snap.record.name.c_str(), snap.record.model.c_str(), tempAt.x, tempAt.y, tempAt.z, static_cast<double>(now - g_startedAt) / 1000.0,
            match ? ("matches the stored record '" + match->id + "' (" + how + ")").c_str() : ("left alone: " + how).c_str());
    if (!rotation::removeRecreatedTemp(kind, trackedOut, seen, ridden, rotation::check(f))) return;
    const std::string name = match->name, id = match->id;
    logTempSlot("before removing the copy", temp);
    if (HorseSnapshot::removeFromWorld(temp)) {
        HR_INFO("Re-created horse %d removed: '%s' is stored at Hitchrail (record '%s', %s match), the game brought back its own copy from the save", temp, name.c_str(), id.c_str(), rotation::matchName(kind));
        notify(name + " is stored at Hitchrail. The extra copy from your save was removed.");
    } else {
        HR_ERROR("Re-created horse %d matches stored record '%s' but could not be removed; it exists twice", temp, id.c_str());
    }
}

// Why a store (manual or auto) must not run now; "" when it may. A mission, a cutscene (player control off), a wanted level, Online and
// the 10 s around a mission start or end block both. A manual store also needs the player on foot at a stable; an auto-store runs after
// the player has ridden off, so those two do not count for it. (Ch2 test: the story swapped the player's horse during a mission and
// auto-store stored the story horse.)
std::string storeBlock(bool forAuto) {
    const Context::State s = Context::update(config().stableRadius);
    using R = Context::Reason;
    switch (s.reason) {
        case R::Online:
        case R::Dead:
        case R::Cutscene:
        case R::Mission:
        case R::Wanted: return Context::message(s.reason);
        case R::NotOnFoot:
        case R::NotNearStable:
            if (!forAuto) return Context::message(s.reason);
            break;
        case R::Ok: break;
    }
    if (rotation::inEdgeWindow(GetTickCount64(), Context::lastMissionEdgeMs())) return "A mission just started or ended";
    return "";
}

// Log a block once per reason every 5 s (the auto-store asks four times a second).
void logBlocked(const char* who, const std::string& why) {
    static std::string lastWhy;
    static ULONGLONG lastAt = 0;
    const ULONGLONG now = GetTickCount64();
    if (why == lastWhy && now - lastAt < 5000) return;
    lastWhy = why;
    lastAt = now;
    HR_INFO("Store blocked (%s): %s", who, why.c_str());
}

int g_vetted = 0;  // the auto-store candidate that was checked for "a transfer the player made"

// Called once when a new auto-store candidate appears (the saddle moved from it to another horse). Only a transfer the player made at
// a stable is accepted: on foot, control on, no mission or mission edge, both horses within 10 m. The getters look the same for a story
// swap (rot3 log: old horse 0.8 m, new saddle horse 1.0 m in both), so this cannot tell them apart by itself; the mission, cutscene
// and window checks and the stable zone are the guard, and anything outside a stable is never auto-stored.
void vetCandidate() {
    const Ped cand = g_auto.candidate;
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(me, true, false);
    const Ped saddleNow = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(PLAYER::PLAYER_ID());
    const bool oldEx = cand != 0 && ENTITY::DOES_ENTITY_EXIST(cand), newEx = saddleNow != 0 && ENTITY::DOES_ENTITY_EXIST(saddleNow);
    const float od = oldEx ? dist(ENTITY::GET_ENTITY_COORDS(cand, true, false), pp) : -1.0f;
    const float nd = newEx ? dist(ENTITY::GET_ENTITY_COORDS(saddleNow, true, false), pp) : -1.0f;
    const Context::State s = Context::update(config().stableRadius);
    std::string why;
    if (s.reason != Context::Reason::Ok) why = std::string("the player is not at a stable on foot with control on (") + Context::name(s.reason) + ")";
    else if (rotation::inEdgeWindow(GetTickCount64(), Context::lastMissionEdgeMs())) why = "a mission started or ended less than 10 s ago";
    else if (!rotation::playerTransfer(oldEx, od, newEx, nd)) why = "the old or the new saddle horse is not within 10 m of the player";
    if (why.empty()) {
        HR_INFO("auto-store: horse %d taken as a transfer the player made at %s (old horse %.1f m, new saddle horse %.1f m away)", cand, s.nearestStable, od, nd);
        return;
    }
    HR_INFO("auto-store: horse %d will NOT be auto-stored: %s (old horse %.1f m, new saddle horse %.1f m away)", cand, why.c_str(), od, nd);
    g_auto.candidate = 0;
    g_auto.announced = false;
}

void autoTick() {
    const Player player = PLAYER::PLAYER_ID();
    const Ped saddleNow = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
    if (saddleNow != 0) g_seenSaddle.insert(saddleNow);
    rotation::autoOnSaddle(g_auto, saddleNow);  // cheap, every frame
    if (g_auto.candidate != g_vetted) {
        g_vetted = g_auto.candidate;
        if (g_vetted != 0) {
            std::string gwhy;
            if (config().autoStore && gateAllows(gwhy)) vetCandidate();
        }
    }
    if (g_auto.candidate == 0) return;
    const ULONGLONG now = GetTickCount64();
    if (now - g_lastAuto < kAutoCheckMs) return;
    g_lastAuto = now;
    std::string why;
    std::string blocked = storeBlock(true);
    const bool enabled = config().autoStore && gateAllows(why) && !NETWORK::NETWORK_IS_SESSION_STARTED() && PLAYER::IS_PLAYER_CONTROL_ON(player) && blocked.empty();
    const Ped cand = g_auto.candidate;
    const rotation::Facts f = readFacts(cand);
    const float d = f.exists ? dist(ENTITY::GET_ENTITY_COORDS(cand, true, false), ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true, false)) : 0.0f;
    switch (rotation::autoStep(g_auto, now, enabled, f.exists, rotation::check(f), d)) {
        case rotation::AutoAction::None: break;
        case rotation::AutoAction::Forget:
            HR_DEBUG("auto-store: forgot horse %d (enabled=%d exists=%d)", cand, enabled, f.exists);
            if (!blocked.empty()) logBlocked("auto-store", blocked);
            break;
        case rotation::AutoAction::Announce:
            debugLine("auto-store announce", f);
            if (f.exists) {
                g_unsaddledHorse = cand;
                g_unsaddledAt = ENTITY::GET_ENTITY_COORDS(cand, true, false);
            }
            notify(labelOf(cand) + " is no longer yours. Hitchrail will take it in when you ride away, or use Store at Hitchrail now.");
            break;
        case rotation::AutoAction::Store: {
            debugLine("auto-store", f);
            std::string msg;
            if (busy()) break;  // try again on the next check
            if (!beginStore(cand, false, msg)) {
                notify(msg);
                HR_INFO("Auto-store of horse %d not done: %s", cand, msg.c_str());
            }
            g_auto.candidate = 0;
            break;
        }
    }
}

}  // namespace

bool gateAllows(std::string& message) {
    if (StoryGate::locked()) {
        message = rotation::storyLockedText();
        return false;
    }
    return true;
}

Target findTarget() {
    Target t;
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(me, true, false);
    const Ped temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player), saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
    auto isNear = [&](Ped h) { return h != 0 && ENTITY::DOES_ENTITY_EXIST(h) && dist(ENTITY::GET_ENTITY_COORDS(h, true, false), pp) <= kTargetRadius; };
    const rotation::TargetKind kind = rotation::pickTarget(isNear(temp), isNear(saddle));
    if (kind == rotation::TargetKind::Temp) {
        const rotation::Verdict v = rotation::check(readFacts(temp));
        t.horse = temp;
        t.ok = v == rotation::Verdict::Ok && PED::_GET_RIDER_OF_MOUNT(temp, false) == 0;
        if (!t.ok) t.message = v != rotation::Verdict::Ok ? rotation::refusalText(v) : "Get off the horse first.";
        return t;
    }
    if (kind == rotation::TargetKind::Saddle) {
        t.horse = saddle;
        t.message = rotation::refusalText(rotation::Verdict::Saddled);
    } else {
        t.message = rotation::refusalText(rotation::Verdict::NotFormer);
    }
    return t;
}

bool busy() { return g_job.phase != Phase::Idle; }

bool beginStore(int horseHandle, bool walk, std::string& message) {
    if (!gateAllows(message)) {
        HR_INFO("Store refused: %s", message.c_str());
        return false;
    }
    if (busy()) {
        message = "Another horse is being stored";
        return false;
    }
    {
        const std::string blocked = storeBlock(!walk);
        if (!blocked.empty()) {
            message = blocked;
            logBlocked(walk ? "manual store" : "auto-store", blocked);
            return false;
        }
    }
    // The three getters, read now, not cached.
    const rotation::Facts f = readFacts(horseHandle);
    debugLine("store, at the moment of storing", f);
    const rotation::Verdict v = rotation::check(f);
    if (v != rotation::Verdict::Ok) {
        message = rotation::refusalText(v);
        HR_INFO("Store refused: %s (%s)", message.c_str(), verdictName(v));
        return false;
    }
    if (PED::_GET_RIDER_OF_MOUNT(horseHandle, false) != 0) {
        message = "Get off the horse first.";
        HR_INFO("Store refused: the horse is being ridden");
        return false;
    }
    Job job;
    job.horse = horseHandle;
    job.name = labelOf(horseHandle);

    // A horse that was taken out from Hitchrail and is still "out" goes back into its own record: no new record, no duplicate.
    std::string outId;
    for (const auto& [id, tr] : g_out)
        if (tr.handle == horseHandle) outId = id;
    if (!outId.empty() && Storage::find(outId)) {
        job.reuse = true;
        job.recordId = outId;
    } else {
        if (Storage::full()) {
            message = "Hitchrail is full (" + std::to_string(Storage::count()) + " of " + std::to_string(config().maxHorses) + ")";
            HR_INFO("Store refused: %s", message.c_str());
            return false;
        }
        HorseSnapshot::Result snap = HorseSnapshot::take(horseHandle);
        if (!snap.ok) {
            message = snap.error;
            HR_INFO("Store refused: %s", message.c_str());
            return false;
        }
        const std::string fp = fingerprintOf(snap.record);
        snap.record.stats["fingerprint"] = horse::fingerprintId(fp);
        HR_INFO("Store: fingerprint %s = %s", snap.record.stats["fingerprint"].get<std::string>().c_str(), fp.c_str());
        for (const storage::HorseRecord& other : Storage::data().horses) {
            if (fingerprintOf(other) != fp) continue;
            message = "This horse is already " + std::string(stateOf(other) == rotation::kStateOut ? "out from" : "stored at") + " Hitchrail (" + other.name + ", " +
                      horse::dateOnly(other.storedAt) + ")";
            HR_INFO("Store refused: same fingerprint as record '%s' (%s)", other.id.c_str(), stateOf(other).c_str());
            return false;
        }
        if (!Storage::upsert(snap.record)) {
            message = "Could not save the Hitchrail file, your horse stays with you";
            HR_ERROR("Store failed: the record could not be written, horse kept");
            return false;
        }
        job.recordId = snap.record.id;
        job.name = snap.record.name;
        HR_INFO("Store: full record\n%s", storage::serialize([&] { storage::Data d; d.horses.push_back(snap.record); return d; }()).c_str());
    }
    job.since = GetTickCount64();
    g_job = job;
    if (!walk) {
        g_job.phase = Phase::Fading;
        g_job.since = 0;  // already past the fade: finish at once
        finishStore();
        return true;
    }
    g_job.phase = Phase::Walking;
    // Toward the stablehand (or the table point). The task is a nicety: if it does nothing the horse just stands and fades.
    const Context::State s = Context::evaluate(config().stableRadius);
    if (s.stablehand != 0) TASK::TASK_GO_TO_ENTITY(horseHandle, s.stablehand, static_cast<int>(kWalkMs), 2.0f, 1.0f, 0.0f, 0);
    else TASK::TASK_FOLLOW_NAV_MESH_TO_COORD(horseHandle, s.handX, s.handY, s.handZ, 1.0f, static_cast<int>(kWalkMs), 1.0f, 0, 0.0f);
    HR_DEBUG("store: horse %d walks toward %s (%.2f, %.2f, %.2f)", horseHandle, s.stablehand != 0 ? "the stablehand" : "the stablehand point", s.handX, s.handY, s.handZ);
    message.clear();  // "stored at Hitchrail" is said by finishStore, when the record is saved and the horse is gone
    return true;
}

void tick() {
    jobTick();
    if (!StoryGate::locked()) outUpkeep();  // locked: Hitchrail touches no record
    autoTick();
    recreatedTick();
    if (g_reapply.horse != 0 && GetTickCount64() >= g_reapply.at) {
        if (ENTITY::DOES_ENTITY_EXIST(g_reapply.horse)) {
            HorseSnapshot::applyAttributes(g_reapply.horse, g_reapply.stats, "2 s after saddling");
            NameProbe::logState(g_reapply.horse, "2 s after saddling, after Hitchrail attribute write");
        }
        g_reapply = Reapply{};
    }
}

void onScriptStart() {
    g_startedAt = GetTickCount64();
    g_seenSaddle.clear();
    g_unsaddledHorse = 0;
    g_vetted = 0;
    g_lastTempChecked = 0;
    g_lastCheckedStored = -1;
    g_lastRecreatedCheck = 0;
    g_auto = rotation::AutoState{};
    g_reapply = Reapply{};
    g_out.clear();  // no horse of an earlier session is still out: outUpkeep sends an "out" record back to stored
    HR_INFO("StableOps: script (re)started, the re-created-horse check runs for the next %d s", static_cast<int>(kRecreatedWindowMs / 1000));
}

bool takeNotice(std::string& text) {
    if (g_notices.empty()) return false;
    text = g_notices.front();
    g_notices.pop_front();
    return true;
}

void markOut(const std::string& recordId, int handle) {
    setState(recordId, rotation::kStateOut);
    rotation::OutTracker t;
    t.handle = handle;
    g_out[recordId] = t;
    g_made.insert(handle);
    HR_INFO("Out: record '%s' is out with horse %d", recordId.c_str(), handle);
}

bool formerHorsePending() {
    const Player player = PLAYER::PLAYER_ID();
    const Ped temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player);
    if (temp == 0 || !ENTITY::DOES_ENTITY_EXIST(temp) || temp == PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player)) return false;
    for (const auto& [id, tr] : g_out)
        if (tr.handle == temp) return false;  // a horse taken out earlier, not a former saddle horse
    return true;
}

int testHorse() {
    for (const auto& kv : g_out) {
        const int h = kv.second.handle;
        if (h != 0 && ENTITY::DOES_ENTITY_EXIST(h)) return h;
    }
    return 0;
}

int outHandle(const std::string& recordId) {
    const auto it = g_out.find(recordId);
    return it != g_out.end() && it->second.handle != 0 && ENTITY::DOES_ENTITY_EXIST(it->second.handle) ? it->second.handle : 0;
}

bool madeHere(int handle) { return g_made.count(handle) != 0; }

bool isOut(const std::string& recordId) {
    const storage::HorseRecord* r = Storage::find(recordId);
    return r && stateOf(*r) == rotation::kStateOut;
}

int clearAll() {
    if (busy()) return -1;
    std::vector<std::string> ids;
    for (const storage::HorseRecord& r : Storage::data().horses) ids.push_back(r.id);
    int n = 0;
    for (const std::string& id : ids)
        if (Storage::remove(id)) ++n;
    g_out.clear();
    HR_INFO("Clear: %d record(s) of profile '%s' deleted (Debug)", n, Storage::profileName().c_str());
    return n;
}

}  // namespace hr::StableOps
