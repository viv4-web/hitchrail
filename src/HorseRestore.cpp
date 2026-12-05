#include "HorseRestore.h"

#include "Config.h"
#include "Context.h"
#include "Appearance.h"
#include "HorseInfo.h"
#include "HorseSnapshot.h"
#include "Log.h"
#include "Rotation.h"
#include "StableOps.h"
#include "Storage.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace hr::HorseRestore {

namespace {

// Loading: waiting for the model. Settling: the horse exists; for about 2 s the look is checked against the record (and
// fixed by trying the outfit presets), the temp-horse state is retried, and the getters are logged.
enum class Phase { Idle, Loading, Settling, Finished };
Phase g_phase = Phase::Idle;
storage::HorseRecord g_rec;
unsigned g_model = 0;
ULONGLONG g_since = 0;
bool g_ok = false;
std::string g_msg;
bool g_resultPending = false;

constexpr ULONGLONG kLoadTimeoutMs = 8000, kSettleMs = 2000;
constexpr float kSpawnOffset = 2.5f;  // metres from the stablehand toward the player
constexpr int kMaxPresets = 24, kPresetFrames = 3, kTempRetryEvery = 10, kTempAttempts = 6;

struct Settle {
    Ped horse = 0;
    ULONGLONG start = 0;
    int frame = 0;
    int tempAttempts = 0;
    bool tempOk = false;
    bool logged0 = false;
    std::vector<appearance::Asset> stored;
    int mphase = 0;  // 0 first compare, 1 trying presets, 2 applying the best, 3 final compare, 4 done
    int step = 0;
    int nPresets = 0, preset = 0, bestPreset = -1, bestScore = 0, initScore = 0, appliedPreset = -1;
};
Settle g_s;

void finish(bool ok, const std::string& msg) {
    g_phase = Phase::Finished;
    g_ok = ok;
    g_msg = msg;
    g_resultPending = true;
    if (g_s.horse != 0 && ENTITY::DOES_ENTITY_EXIST(g_s.horse)) ENTITY::RESET_ENTITY_ALPHA(g_s.horse);  // never leave a horse invisible
    if (g_model) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_model);
    if (ok) HR_INFO("Take out: done. %s", msg.c_str());
    else HR_WARN("Take out: failed, record kept. %s", msg.c_str());
}

bool deleteSpawned(Ped horse) {
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return true;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, true, true);
    alignas(8) std::int64_t h = horse;
    PED::DELETE_PED(reinterpret_cast<Ped*>(&h));
    const bool gone = !ENTITY::DOES_ENTITY_EXIST(horse);
    HR_DEBUG("take out: deleted the spawned horse %d (gone: %d)", horse, gone ? 1 : 0);
    return gone;
}

// All the getters that tell a former horse from an owned one, a stolen one and a stall copy (log1 evidence:
// a real former horse is temp=it, owner-of-mount 255, animal owner = the player ped).
void logGetters(const char* when, Ped horse) {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Ped saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player), active = PLAYER::_GET_ACTIVE_HORSE_FOR_PLAYER(player),
              temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player), owned = PLAYER::GET_MOUNT_OWNED_BY_PLAYER(player);
    const Player ownerOfMount = PLAYER::_GET_PLAYER_OWNER_OF_MOUNT(horse);
    const Ped animalOwner = PED::_GET_ACTIVE_ANIMAL_OWNER(horse);
    const bool goal = temp == horse && ownerOfMount == 255 && animalOwner == me;
    HR_INFO("take out: getters %s: horse=%d saddle=%d active=%d temp=%d owned=%d owner-of-mount=%d animal-owner=%d (player ped %d) -> %s", when, horse, saddle,
            active, temp, owned, ownerOfMount, animalOwner, me, goal ? "GOAL (as a real former horse)" : "not the former-horse state");
    if (saddle == horse || owned == horse)  // owner-of-mount == player id 0 is ambiguous, so it is not used here
        HR_WARN("take out: the game may treat this horse as an OWNED slot (saddle=%d owned=%d owner-of-mount=%d)", saddle, owned, ownerOfMount);
}

void dress(Ped horse) {
    for (const std::string& c : rotation::nonTackText(g_rec.components)) {  // never saddle or tack
        unsigned h = 0;
        if (!horse::parseHash(c, h) || h == 0) {
            HR_WARN("take out: skipping component '%s' (not a hash)", c.c_str());
            continue;
        }
        PED::_APPLY_SHOP_ITEM_TO_PED(horse, h, true, false, false);
    }
    for (const appearance::Asset& a : g_s.stored) PED::_SET_META_PED_TAG(horse, a.drawable, a.albedo, a.normal, a.material, a.palette, a.tint0, a.tint1, a.tint2);
    PED::_UPDATE_PED_VARIATION(horse, false, true, true, true, false);
}

void logAssets(const char* what, const std::vector<appearance::Asset>& v) {
    HR_INFO("take out: %s: %d asset layer(s)", what, static_cast<int>(v.size()));
    for (const appearance::Asset& a : v) HR_INFO("take out:   %s   %s", what, appearance::encode(a).c_str());
}

// Compare the live horse's layers with the record's and log both lists and every difference (DIFFERENT / same look).
appearance::Diff compareAndLog(const char* when) {
    const std::vector<appearance::Asset> live = HorseSnapshot::readAssets(g_s.horse);
    const appearance::Diff d = appearance::compare(g_s.stored, live);
    logAssets("live", live);
    HR_INFO("take out: look %s: %d matched, %d missing, %d extra -> %s", when, d.matched, static_cast<int>(d.missing.size()), static_cast<int>(d.extra.size()),
            d.same() ? "same look" : "DIFFERENT");
    for (const std::string& m : d.missing) HR_INFO("take out:   missing (stored, not on the horse): %s", m.c_str());
    for (const std::string& e : d.extra) HR_INFO("take out:   extra (on the horse, not stored): %s", e.c_str());
    return d;
}

void equipPreset(int k) {
    PED::_EQUIP_META_PED_OUTFIT_PRESET(g_s.horse, k, false);
    dress(g_s.horse);
    g_s.appliedPreset = k;
}

// One frame of the look matching. The assets read right after an equip do not show it yet, so each try waits a few frames.
void matchStep() {
    if (g_s.mphase >= 4) return;
    if (g_s.stored.empty()) {
        HR_INFO("take out: this record has no asset list (stored before 0.1.0-rot2); the look is not checked");
        g_s.mphase = 4;
        return;
    }
    switch (g_s.mphase) {
        case 0: {
            if (g_s.frame < kPresetFrames) return;  // let the first dressing show
            const appearance::Diff d = compareAndLog("after spawn");
            if (d.same()) { g_s.mphase = 4; return; }
            g_s.initScore = g_s.bestScore = d.score();
            g_s.nPresets = std::min(PED::GET_NUM_META_PED_OUTFITS(g_s.horse), kMaxPresets);
            HR_INFO("take out: GET_NUM_META_PED_OUTFITS=%d, trying outfit presets 0..%d to match the stored look", g_s.nPresets, g_s.nPresets - 1);
            g_s.mphase = g_s.nPresets > 0 ? 1 : 4;
            g_s.preset = 0;
            g_s.step = 0;
            return;
        }
        case 1: {
            if (g_s.step == 0) {
                equipPreset(g_s.preset);
                g_s.step = 1;
                return;
            }
            if (g_s.step < kPresetFrames) { ++g_s.step; return; }
            const appearance::Diff d = appearance::compare(g_s.stored, HorseSnapshot::readAssets(g_s.horse));
            HR_INFO("take out: preset %d: %d matched, %d missing, %d extra (score %d)", g_s.preset, d.matched, static_cast<int>(d.missing.size()), static_cast<int>(d.extra.size()), d.score());
            if (d.score() > g_s.bestScore) { g_s.bestScore = d.score(); g_s.bestPreset = g_s.preset; }
            g_s.step = 0;
            if (d.same() || ++g_s.preset >= g_s.nPresets) g_s.mphase = d.same() ? 3 : 2;
            return;
        }
        case 2: {  // the loop ended: put the best preset back (or keep the last one if none improved)
            if (g_s.step == 0) {
                if (g_s.bestPreset >= 0 && g_s.bestPreset != g_s.appliedPreset) equipPreset(g_s.bestPreset);
                HR_INFO("take out: best preset %d (score %d, was %d)", g_s.bestPreset, g_s.bestScore, g_s.initScore);
                g_s.step = 1;
                return;
            }
            if (++g_s.step >= kPresetFrames) g_s.mphase = 3;
            return;
        }
        case 3:
            compareAndLog("final");
            g_s.mphase = 4;
            return;
    }
}

// Spawn, dress, owner and temp horse. Returns "" on success (the horse in g_s.horse), otherwise the reason (the spawned
// horse is already deleted).
std::string spawn() {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Context::State cs = Context::evaluate(config().stableRadius);
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(me, true, false);
    // At the stablehand (the ped if found, else the stablehand point of the stable table), a little toward the player.
    float dx = pp.x - cs.handX, dy = pp.y - cs.handY;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > 0.01f) { dx /= len; dy /= len; } else { dx = 0.0f; dy = 1.0f; }
    const float sx = cs.handX + dx * kSpawnOffset, sy = cs.handY + dy * kSpawnOffset;
    const float startZ = std::max(pp.z, cs.handZ) + 3.0f;
    alignas(8) float gz[2] = {pp.z, 0.0f};
    const BOOL ground = MISC::GET_GROUND_Z_FOR_3D_COORD(sx, sy, startZ, &gz[0], false);
    const float sz = ground ? gz[0] : pp.z;
    const float heading = std::atan2(-dx, dy) * 57.29578f;  // facing the player
    HR_INFO("take out: spawn point (%.2f, %.2f, %.2f) at the %s (%.2f, %.2f), ground=%d, heading %.0f", sx, sy, sz, cs.stablehand != 0 ? "stablehand" : "stablehand point",
            cs.handX, cs.handY, ground, heading);

    const Ped horse = PED::CREATE_PED(g_model, sx, sy, sz, heading, false, true, false, false);
    HR_DEBUG("take out: CREATE_PED(%s) -> %d", horse::hashString(g_model).c_str(), horse);
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return "The game would not spawn the horse";

    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, true, true);
    ENTITY::SET_ENTITY_ALPHA(horse, 0, false);  // invisible while the look is put together
    PED::_SET_RANDOM_OUTFIT_VARIATION(horse, true);  // a ped made with CREATE_PED stays invisible until it has an outfit

    g_s = Settle{};
    g_s.horse = horse;
    g_s.start = GetTickCount64();
    g_s.stored = appearance::decodeAll(g_rec.assets);
    unsigned outfit = 0;
    if (g_rec.stats.is_object() && g_rec.stats.contains("outfit") && g_rec.stats["outfit"].is_string()) horse::parseHash(g_rec.stats["outfit"].get<std::string>(), outfit);
    if (outfit != 0) PED::_EQUIP_META_PED_OUTFIT(horse, outfit);
    dress(horse);
    HR_DEBUG("take out: dressed %d: outfit %s, %d component(s), %d stored asset layer(s)", horse, horse::hashString(outfit).c_str(),
             static_cast<int>(g_rec.components.size()), static_cast<int>(g_s.stored.size()));

    // Unsaddled, no owned slot: no _SET_PED_AS_SADDLE_HORSE_FOR_PLAYER, no _SET_PLAYER_OWNS_MOUNT. What log1 showed for a real
    // former horse is temp = it, owner-of-mount 255, animal owner = the player ped. SET_PED_OWNS_ANIMAL gives the animal owner
    // (rot1 did not call it, and mounting the horse counted as theft), SET_PED_AS_TEMP_PLAYER_HORSE the temp horse.
    PED::SET_PED_OWNS_ANIMAL(me, horse, true);
    const BOOL temp = PLAYER::SET_PED_AS_TEMP_PLAYER_HORSE(player, horse);
    ++g_s.tempAttempts;
    HR_INFO("take out: SET_PED_OWNS_ANIMAL(player ped, %d, true); SET_PED_AS_TEMP_PLAYER_HORSE(player, %d) -> %d (attempt 1)", horse, horse, temp);
    logGetters("right after spawn", horse);
    if (PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player) == horse) return deleteSpawned(horse) ? "The game made the horse your saddle horse, so it was removed" : "The horse became your saddle horse and could not be removed";

    TASK::TASK_GO_TO_ENTITY(horse, me, 12000, 3.0f, 1.0f, 0.0f, 0);
    return "";
}

// Each frame while settling.
void settleTick() {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const ULONGLONG t = GetTickCount64() - g_s.start;
    ++g_s.frame;
    if (!ENTITY::DOES_ENTITY_EXIST(g_s.horse)) {
        HR_WARN("take out: the horse %d vanished while settling", g_s.horse);
        finish(false, "The horse disappeared");
        return;
    }
    // The temp horse did not stick in rot1 (temp stayed 0): ask again a few times, a frame or more later.
    if (!g_s.tempOk && PLAYER::_GET_TEMP_PLAYER_HORSE(player) == g_s.horse) {
        g_s.tempOk = true;
        HR_INFO("take out: _GET_TEMP_PLAYER_HORSE reports the horse after %d attempt(s), frame %d", g_s.tempAttempts, g_s.frame);
    } else if (!g_s.tempOk && g_s.frame % kTempRetryEvery == 0 && g_s.tempAttempts < kTempAttempts) {
        PED::SET_PED_OWNS_ANIMAL(me, g_s.horse, true);
        const BOOL r = PLAYER::SET_PED_AS_TEMP_PLAYER_HORSE(player, g_s.horse);
        ++g_s.tempAttempts;
        HR_INFO("take out: temp horse is %d, asking again: SET_PED_AS_TEMP_PLAYER_HORSE -> %d (attempt %d)", PLAYER::_GET_TEMP_PLAYER_HORSE(player), r, g_s.tempAttempts);
    }
    matchStep();
    if (t >= 10000 && g_s.mphase >= 1 && g_s.mphase < 3 && g_s.bestPreset >= 0 && g_s.bestPreset != g_s.appliedPreset) {
        equipPreset(g_s.bestPreset);  // the time cap hit mid-search: keep the best preset found so far
        HR_WARN("take out: look matching hit the 10 s cap, applied the best preset %d (score %d, was %d)", g_s.bestPreset, g_s.bestScore, g_s.initScore);
    }
    if (t < kSettleMs || g_s.mphase < 4) {
        if (t < 10000) return;  // the look matching gets up to 10 s
    }
    logGetters("2 s later", g_s.horse);
    ENTITY::RESET_ENTITY_ALPHA(g_s.horse);
    // Let the game clean the horse up again when the player leaves it (it is no longer kept alive by this script).
    alignas(8) std::int64_t h = g_s.horse;
    ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Entity*>(&h));
    if (!g_s.tempOk) HR_WARN("take out: the game never reported the horse as the temp horse (%d attempts); mounting it may cost honour, see the getters above", g_s.tempAttempts);
    finish(true, g_rec.name + " is ready");
}

}  // namespace

bool busy() { return g_phase == Phase::Loading || g_phase == Phase::Settling; }

bool start(const storage::HorseRecord& record, std::string& why) {
    if (busy()) {
        why = "Another horse is being taken out";
        return false;
    }
    if (!StableOps::gateAllows(why)) {
        HR_INFO("Take out refused: %s", why.c_str());
        return false;
    }
    if (StableOps::isOut(record.id)) {
        why = record.name + " is already out";
        HR_INFO("Take out refused: '%s' is already out", record.id.c_str());
        return false;
    }
    if (StableOps::formerHorsePending()) {
        why = "Store the horse you just took your saddle off first.";
        HR_INFO("Take out refused: a former saddle horse is still the temp horse");
        return false;
    }
    {
        const Player pl = PLAYER::PLAYER_ID();
        HR_DEBUG("rotation: take out start: saddle=%d temp=%d", PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(pl), PLAYER::_GET_TEMP_PLAYER_HORSE(pl));
    }
    unsigned model = 0;
    if (!horse::parseHash(record.model, model) || model == 0) {
        why = "This record has no usable model";
        HR_WARN("take out: record '%s' has model '%s'", record.id.c_str(), record.model.c_str());
        return false;
    }
    g_rec = record;
    g_model = model;
    g_phase = Phase::Loading;
    g_since = GetTickCount64();
    g_resultPending = false;
    HR_INFO("Take out: start '%s' (%s), model %s, %d asset layer(s) in the record", record.name.c_str(), record.id.c_str(), record.model.c_str(), static_cast<int>(record.assets.size()));
    STREAMING::REQUEST_MODEL(model, false);
    return true;
}

void tick() {
    if (g_phase == Phase::Settling) {
        settleTick();
        return;
    }
    if (g_phase != Phase::Loading) return;
    if (STREAMING::HAS_MODEL_LOADED(g_model)) {
        HR_DEBUG("take out: HAS_MODEL_LOADED -> 1 after %llu ms", static_cast<unsigned long long>(GetTickCount64() - g_since));
        const std::string err = spawn();
        if (!err.empty()) {
            finish(false, err);
            return;
        }
        // The record stays, marked "out", until the horse becomes the saddle horse or disappears (StableOps).
        StableOps::markOut(g_rec.id, g_s.horse);
        g_phase = Phase::Settling;
        return;
    }
    if (GetTickCount64() - g_since > kLoadTimeoutMs) {
        finish(false, "The horse model did not load in time");
        return;
    }
    STREAMING::REQUEST_MODEL(g_model, false);
}

bool takeResult(bool& ok, std::string& message) {
    if (!g_resultPending) return false;
    g_resultPending = false;
    g_phase = Phase::Idle;
    ok = g_ok;
    message = g_msg;
    return true;
}

}  // namespace hr::HorseRestore
