#include "HorseRestore.h"

#include "Config.h"
#include "Context.h"
#include "HorseInfo.h"
#include "Log.h"
#include "Rotation.h"
#include "StableOps.h"
#include "Storage.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <cstdint>

namespace hr::HorseRestore {

namespace {

enum class Phase { Idle, Loading, Finished };
Phase g_phase = Phase::Idle;
storage::HorseRecord g_rec;
unsigned g_model = 0;
ULONGLONG g_since = 0;
bool g_ok = false;
std::string g_msg;
bool g_resultPending = false;

constexpr ULONGLONG kLoadTimeoutMs = 8000;
constexpr float kSpawnOffset = 2.5f;  // metres from the stablehand toward the player

void finish(bool ok, const std::string& msg) {
    g_phase = Phase::Finished;
    g_ok = ok;
    g_msg = msg;
    g_resultPending = true;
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

// Spawn, dress, make it the temp horse. Returns "" on success (and the horse in `out`), otherwise the reason (the
// spawned horse is already deleted).
std::string spawn(Ped& out) {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Context::State cs = Context::evaluate(config().stableRadius);
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(me, true, false);
    // Beside the stablehand (or the table point): a little toward the player, so the horse is not inside the building.
    float dx = pp.x - cs.stableX, dy = pp.y - cs.stableY;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > 0.01f) { dx /= len; dy /= len; } else { dx = 0.0f; dy = 1.0f; }
    const float sx = cs.stableX + dx * kSpawnOffset, sy = cs.stableY + dy * kSpawnOffset;
    alignas(8) float gz[2] = {cs.stableZ, 0.0f};
    const BOOL ground = MISC::GET_GROUND_Z_FOR_3D_COORD(sx, sy, cs.stableZ + 2.0f, &gz[0], false);
    const float sz = ground ? gz[0] : cs.stableZ;
    const float heading = std::atan2(-dx, dy) * 57.29578f;  // facing the player
    HR_DEBUG("take out: spawn point (%.2f, %.2f, %.2f) beside the %s (GET_GROUND_Z_FOR_3D_COORD=%d), heading %.0f", sx, sy, sz,
             cs.stablehand != 0 ? "stablehand" : "table point", ground, heading);

    const Ped horse = PED::CREATE_PED(g_model, sx, sy, sz, heading, false, true, false, false);
    HR_DEBUG("take out: CREATE_PED(%s) -> %d", horse::hashString(g_model).c_str(), horse);
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return "The game would not spawn the horse";

    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, true, true);
    PED::_SET_RANDOM_OUTFIT_VARIATION(horse, true);  // a ped made with CREATE_PED stays invisible until it has an outfit

    unsigned outfit = 0;
    if (g_rec.stats.is_object() && g_rec.stats.contains("outfit") && g_rec.stats["outfit"].is_string()) horse::parseHash(g_rec.stats["outfit"].get<std::string>(), outfit);
    if (outfit != 0) {
        PED::_EQUIP_META_PED_OUTFIT(horse, outfit);
        HR_DEBUG("take out: _EQUIP_META_PED_OUTFIT(%d, %s)", horse, horse::hashString(outfit).c_str());
    }
    // Never saddle or tack: old records (before the tack list) still have those hashes in them.
    for (const std::string& c : rotation::nonTackText(g_rec.components)) {
        unsigned h = 0;
        if (!horse::parseHash(c, h) || h == 0) {
            HR_WARN("take out: skipping component '%s' (not a hash)", c.c_str());
            continue;
        }
        PED::_APPLY_SHOP_ITEM_TO_PED(horse, h, true, false, false);
        HR_DEBUG("take out: _APPLY_SHOP_ITEM_TO_PED(%d, %s)", horse, c.c_str());
    }
    PED::_UPDATE_PED_VARIATION(horse, false, true, true, true, false);

    // Unowned and unsaddled: no _SET_PED_AS_SADDLE_HORSE_FOR_PLAYER, no ownership. Only the temp horse, so the game
    // treats it like a horse the player just took the saddle off.
    const BOOL temp = PLAYER::SET_PED_AS_TEMP_PLAYER_HORSE(player, horse);
    const Ped tempNow = PLAYER::_GET_TEMP_PLAYER_HORSE(player), saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
    HR_DEBUG("rotation: take out: SET_PED_AS_TEMP_PLAYER_HORSE(player, %d) -> %d: handle=%d saddle=%d temp=%d", horse, temp, horse, saddle, tempNow);
    if (saddle == horse) return deleteSpawned(horse) ? "The game made the horse your saddle horse, so it was removed" : "The horse became your saddle horse and could not be removed";
    if (tempNow != horse) HR_WARN("take out: the game did not report the new horse as the temp horse (temp=%d); the horse stays, check the log", tempNow);

    TASK::TASK_GO_TO_ENTITY(horse, me, 8000, 3.0f, 1.0f, 0.0f, 0);
    HR_DEBUG("take out: TASK_GO_TO_ENTITY(%d -> player)", horse);
    out = horse;
    return "";
}

}  // namespace

bool busy() { return g_phase == Phase::Loading; }

bool start(const storage::HorseRecord& record, std::string& why) {
    if (g_phase == Phase::Loading) {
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
    HR_INFO("Take out: start '%s' (%s), model %s", record.name.c_str(), record.id.c_str(), record.model.c_str());
    STREAMING::REQUEST_MODEL(model, false);
    return true;
}

void tick() {
    if (g_phase != Phase::Loading) return;
    if (STREAMING::HAS_MODEL_LOADED(g_model)) {
        HR_DEBUG("take out: HAS_MODEL_LOADED -> 1 after %llu ms", static_cast<unsigned long long>(GetTickCount64() - g_since));
        Ped horse = 0;
        const std::string err = spawn(horse);
        if (!err.empty()) {
            finish(false, err);
            return;
        }
        // The record stays, marked "out", until the horse becomes the saddle horse or disappears (StableOps).
        StableOps::markOut(g_rec.id, horse);
        // Let the game clean the horse up again when the player leaves it (it is not kept alive by this script).
        alignas(8) std::int64_t h = horse;
        ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Entity*>(&h));
        finish(true, g_rec.name + " is ready");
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
