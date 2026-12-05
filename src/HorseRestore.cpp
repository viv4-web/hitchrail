#include "HorseRestore.h"

#include "HorseInfo.h"
#include "Log.h"
#include "StableOps.h"
#include "Storage.h"
#include "natives/natives.h"

#include <windows.h>

#include <cstdint>
#include <cmath>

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

void finish(bool ok, const std::string& msg) {
    g_phase = Phase::Finished;
    g_ok = ok;
    g_msg = msg;
    g_resultPending = true;
    if (g_model) STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_model);
    if (ok) HR_INFO("Retrieve: done. %s", msg.c_str());
    else HR_WARN("Retrieve: failed, record kept. %s", msg.c_str());
}

bool deleteSpawned(Ped horse) {
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return true;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, true, true);
    alignas(8) std::int64_t h = horse;
    PED::DELETE_PED(reinterpret_cast<Ped*>(&h));
    const bool gone = !ENTITY::DOES_ENTITY_EXIST(horse);
    HR_DEBUG("retrieve: deleted the spawned horse %d (gone: %d)", horse, gone ? 1 : 0);
    if (!gone) HR_ERROR("retrieve: could not delete the spawned horse %d; it may exist twice (also in the stable file)", horse);
    return gone;
}

// Spawn, dress and claim. Returns "" on success, otherwise the reason (the spawned horse is already deleted).
std::string spawnAndClaim() {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const float heading = ENTITY::GET_ENTITY_HEADING(me);
    const Vector3 at = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me, 0.0f, 4.0f, 0.0f);
    alignas(8) float gz[2] = {at.z, 0.0f};  // 8-byte slot, in case the native writes a full script slot
    const BOOL ground = MISC::GET_GROUND_Z_FOR_3D_COORD(at.x, at.y, at.z + 2.0f, &gz[0], false);
    const float groundZ = gz[0];
    const float z = ground ? groundZ : at.z;
    HR_DEBUG("retrieve: spawn point (%.2f, %.2f, %.2f) 4 m in front of the player (GET_GROUND_Z_FOR_3D_COORD=%d groundZ=%.2f), heading %.0f",
             at.x, at.y, z, ground, groundZ, heading + 180.0f);

    const Ped horse = PED::CREATE_PED(g_model, at.x, at.y, z, heading + 180.0f, false, true, false, false);
    HR_DEBUG("retrieve: CREATE_PED(%s) -> %d", horse::hashString(g_model).c_str(), horse);
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return "The game would not spawn the horse";

    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, true, true);
    PED::_SET_RANDOM_OUTFIT_VARIATION(horse, true);  // a ped made with CREATE_PED stays invisible until it has an outfit
    HR_DEBUG("retrieve: _SET_RANDOM_OUTFIT_VARIATION(%d, true)", horse);

    unsigned outfit = 0;
    if (g_rec.stats.is_object() && g_rec.stats.contains("outfit") && g_rec.stats["outfit"].is_string())
        horse::parseHash(g_rec.stats["outfit"].get<std::string>(), outfit);
    if (outfit != 0) {
        PED::_EQUIP_META_PED_OUTFIT(horse, outfit);
        HR_DEBUG("retrieve: _EQUIP_META_PED_OUTFIT(%d, %s)", horse, horse::hashString(outfit).c_str());
    }
    for (const std::string& c : g_rec.components) {
        unsigned h = 0;
        if (!horse::parseHash(c, h) || h == 0) {
            HR_WARN("retrieve: skipping component '%s' (not a hash)", c.c_str());
            continue;
        }
        PED::_APPLY_SHOP_ITEM_TO_PED(horse, h, true, false, false);
        HR_DEBUG("retrieve: _APPLY_SHOP_ITEM_TO_PED(%d, %s, immediately, sp, false)", horse, c.c_str());
    }
    PED::_UPDATE_PED_VARIATION(horse, false, true, true, true, false);
    HR_DEBUG("retrieve: _UPDATE_PED_VARIATION(%d)", horse);

    // Make it the player's own horse: saddle horse (whistle) plus ownership.
    PLAYER::_SET_PED_AS_SADDLE_HORSE_FOR_PLAYER(player, horse);
    PLAYER::_SET_PLAYER_OWNS_MOUNT(player, horse);
    PED::SET_PED_OWNS_ANIMAL(me, horse, true);
    PLAYER::_SET_PLAYER_MOUNT_STATE_ACTIVE(player, true);
    HR_DEBUG("retrieve: claimed: _SET_PED_AS_SADDLE_HORSE_FOR_PLAYER, _SET_PLAYER_OWNS_MOUNT, SET_PED_OWNS_ANIMAL, _SET_PLAYER_MOUNT_STATE_ACTIVE(true)");

    const Ped saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
    const Ped owned = PLAYER::GET_MOUNT_OWNED_BY_PLAYER(player);
    const Player owner = PLAYER::_GET_PLAYER_OWNER_OF_MOUNT(horse);
    HR_DEBUG("retrieve: check: _GET_SADDLE_HORSE_FOR_PLAYER=%d GET_MOUNT_OWNED_BY_PLAYER=%d _GET_PLAYER_OWNER_OF_MOUNT=%d (horse %d, player %d)",
             saddle, owned, owner, horse, player);
    if (saddle != horse) {
        return deleteSpawned(horse) ? "The game did not accept the horse as yours" : "The game did not accept the horse as yours, and it could not be removed again";
    }
    return "";
}

}  // namespace

bool busy() { return g_phase == Phase::Loading; }

bool start(const storage::HorseRecord& record, std::string& why) {
    if (g_phase == Phase::Loading) {
        why = "Another horse is being brought out";
        return false;
    }
    if (!StableOps::testBuildAllowed(why)) {
        HR_INFO("Retrieve refused: %s", why.c_str());
        return false;
    }
    unsigned model = 0;
    if (!horse::parseHash(record.model, model) || model == 0) {
        why = "This record has no usable model";
        HR_WARN("retrieve: record '%s' has model '%s'", record.id.c_str(), record.model.c_str());
        return false;
    }
    g_rec = record;
    g_model = model;
    g_phase = Phase::Loading;
    g_since = GetTickCount64();
    g_resultPending = false;
    HR_INFO("Retrieve: start '%s' (%s), model %s", record.name.c_str(), record.id.c_str(), record.model.c_str());
    HR_DEBUG("retrieve: REQUEST_MODEL(%s)", record.model.c_str());
    STREAMING::REQUEST_MODEL(model, false);
    return true;
}

void tick() {
    if (g_phase != Phase::Loading) return;
    if (STREAMING::HAS_MODEL_LOADED(g_model)) {
        HR_DEBUG("retrieve: HAS_MODEL_LOADED -> 1 after %llu ms", static_cast<unsigned long long>(GetTickCount64() - g_since));
        const std::string err = spawnAndClaim();
        if (!err.empty()) {
            finish(false, err);
            return;
        }
        // Spawned and claimed: now the record goes. If that fails the horse is removed again, so no horse is duplicated.
        const std::string full = storage::serialize([&] { storage::Data d; d.horses.push_back(g_rec); return d; }());
        if (!Storage::remove(g_rec.id)) {
            const Ped saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(PLAYER::PLAYER_ID());
            finish(false, deleteSpawned(saddle) ? "Could not update the stable file" : "Could not update the stable file; the horse is out and also still stored");
            return;
        }
        HR_INFO("Retrieve: full record\n%s", full.c_str());
        finish(true, g_rec.name + " is waiting for you");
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
