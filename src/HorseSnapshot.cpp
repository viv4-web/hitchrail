#include "HorseSnapshot.h"

#include "HorseInfo.h"
#include "Log.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace hr::HorseSnapshot {

namespace {

std::string fmtNow(const char* fmt) {
    SYSTEMTIME t;
    GetSystemTime(&t);
    char b[32];
    std::snprintf(b, sizeof b, fmt, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return b;
}
std::string stampNow() { return fmtNow("%04d%02d%02dT%02d%02d%02dZ"); }
std::string isoNow() { return fmtNow("%04d-%02d-%02dT%02d:%02d:%02dZ"); }

constexpr int kMaxComponents = 64;
constexpr int kAttributeProbe = 10;  // attribute indices 0..9 are logged (meaning unknown, looking for the bond)

}  // namespace

bool horseIsOut() {
    const Player player = PLAYER::PLAYER_ID();
    const Ped horse = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse) || ENTITY::IS_ENTITY_DEAD(horse)) return false;
    // A borrowed horse is not "yours", so it does not block Retrieve (Store would refuse it, a swap could not work).
    return horse != PLAYER::_GET_TEMP_PLAYER_HORSE(player);
}

Result take() {
    Result r;
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();

    const Ped saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player);
    const Ped owned = PLAYER::GET_MOUNT_OWNED_BY_PLAYER(player);
    const Ped active = PLAYER::_GET_ACTIVE_HORSE_FOR_PLAYER(player);
    const Ped temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player);
    HR_DEBUG("snapshot: _GET_SADDLE_HORSE_FOR_PLAYER=%d GET_MOUNT_OWNED_BY_PLAYER=%d _GET_ACTIVE_HORSE_FOR_PLAYER=%d _GET_TEMP_PLAYER_HORSE=%d",
             saddle, owned, active, temp);

    if (saddle == 0 || !ENTITY::DOES_ENTITY_EXIST(saddle)) {
        r.error = "You have no horse out to store";
        return r;
    }
    if (ENTITY::IS_ENTITY_DEAD(saddle)) {
        r.error = "That horse is dead and can't be stored";
        return r;
    }
    const Player owner = PLAYER::_GET_PLAYER_OWNER_OF_MOUNT(saddle);
    HR_DEBUG("snapshot: _GET_PLAYER_OWNER_OF_MOUNT(%d)=%d (player %d), IS_ENTITY_DEAD=0", saddle, owner, player);
    if (saddle == temp || (owner != player && saddle != owned)) {
        r.error = "That isn't your own horse (borrowed or unowned)";
        return r;
    }
    const Hash model = ENTITY::GET_ENTITY_MODEL(saddle);
    const BOOL isHorse = PED::_IS_THIS_MODEL_A_HORSE(model);
    HR_DEBUG("snapshot: model %s (%s), _IS_THIS_MODEL_A_HORSE=%d", horse::hashString(model).c_str(), horse::label(model).c_str(), isHorse);
    if (!isHorse) {
        r.error = "That isn't a horse";
        return r;
    }

    const Vector3 hp = ENTITY::GET_ENTITY_COORDS(saddle, true, false), pp = ENTITY::GET_ENTITY_COORDS(me, true, false);
    const float d = std::sqrt((hp.x - pp.x) * (hp.x - pp.x) + (hp.y - pp.y) * (hp.y - pp.y) + (hp.z - pp.z) * (hp.z - pp.z));
    HR_DEBUG("snapshot: horse at (%.2f, %.2f, %.2f), player at (%.2f, %.2f, %.2f), %.1f m", hp.x, hp.y, hp.z, pp.x, pp.y, pp.z, d);
    if (d > kMaxDistance) {
        char b[96];
        std::snprintf(b, sizeof b, "Your horse is %.0f m away, bring it within %.0f m", d, kMaxDistance);
        r.error = b;
        return r;
    }

    // Outfit (coat / look preset) and components (saddle, blanket, mane, tail, bedroll, stirrups, horn, ...).
    const Hash outfit = PED::_GET_PED_META_OUTFIT_HASH(saddle);
    HR_DEBUG("snapshot: _GET_PED_META_OUTFIT_HASH=%s", horse::hashString(outfit).c_str());
    const int n = PED::_GET_NUM_COMPONENTS_IN_PED(saddle);
    HR_DEBUG("snapshot: _GET_NUM_COMPONENTS_IN_PED=%d", n);
    storage::HorseRecord rec;
    for (int i = 0; i < n && i < kMaxComponents; ++i) {
        alignas(8) std::int64_t status = 0, wearable = 0;
        const Hash c = PED::_GET_SHOP_ITEM_COMPONENT_AT_INDEX(saddle, i, true, reinterpret_cast<BOOL*>(&status), reinterpret_cast<Hash*>(&wearable));
        const Hash cat = PED::_GET_CATEGORY_OF_COMPONENT_AT_INDEX(saddle, i, 0);
        HR_DEBUG("snapshot: component[%d]=%s category=%s status=%d wearableState=%s%s", i, horse::hashString(c).c_str(), horse::hashString(cat).c_str(),
                 static_cast<int>(status), horse::hashString(static_cast<unsigned>(wearable)).c_str(), c == 0 ? " (skipped)" : "");
        if (c != 0) rec.components.push_back(horse::hashString(c));
    }

    // Gender: IS_PED_MALE. No native in the pinned DB sets it (restore is by model only).
    const BOOL male = PED::IS_PED_MALE(saddle);
    HR_DEBUG("snapshot: IS_PED_MALE=%d", male);

    // Bonding: the pinned DB has only setters (_SET_MOUNT_BONDING_LEVEL, COMPENDIUM_HORSE_BONDING). Log the
    // attribute ranks and points of the first indices so a bond value can be spotted in a real log (M4).
    for (int a = 0; a < kAttributeProbe; ++a)
        HR_DEBUG("snapshot: attribute %d rank=%d points=%d (bond candidate, log only)", a, ATTRIBUTE::GET_ATTRIBUTE_RANK(saddle, a), ATTRIBUTE::GET_ATTRIBUTE_POINTS(saddle, a));

    // Name: no native in the pinned DB reads a horse's player-given name (SET_PED_NAME_DEBUG is write-only and
    // debug-only), so the record carries the breed label as its name.
    if (rec.components.empty() && outfit == 0) {
        // Nothing readable came back (the natives are untested): do not write a bare record and delete the horse.
        r.error = "Could not read this horse's look, so it was not stored";
        HR_WARN("snapshot: no components and no outfit hash read; refusing to store");
        return r;
    }
    rec.id = horse::makeId(stampNow(), static_cast<unsigned>(GetTickCount64() ^ (static_cast<unsigned>(std::rand()) << 8)));
    rec.name = horse::label(model);
    rec.model = horse::hashString(model);
    rec.gender = male ? 1 : 0;
    rec.storedAt = isoNow();
    rec.stats = nlohmann::json{{"outfit", horse::hashString(outfit)}, {"nameSource", "model"}, {"male", male != 0}};

    r.ok = true;
    r.record = std::move(rec);
    r.horse = saddle;
    return r;
}

bool removeFromWorld(int horse) {
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) {
        HR_DEBUG("remove: horse %d is already gone", horse);
        return true;
    }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(horse, true, true);
    alignas(8) std::int64_t h = horse;
    PED::DELETE_PED(reinterpret_cast<Ped*>(&h));
    const bool gone = !ENTITY::DOES_ENTITY_EXIST(horse);
    HR_DEBUG("remove: DELETE_PED(%d) -> handle now %d, DOES_ENTITY_EXIST=%d", horse, static_cast<int>(h), gone ? 0 : 1);
    return gone;
}

}  // namespace hr::HorseSnapshot
