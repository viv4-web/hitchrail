#include "HorseSnapshot.h"

#include "HorseInfo.h"
#include "Log.h"
#include "Rotation.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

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

Result take(int horse) {
    Result r;
    const Ped saddle = horse;
    if (saddle == 0 || !ENTITY::DOES_ENTITY_EXIST(saddle)) {
        r.error = "That horse is gone";
        return r;
    }
    const Hash model = ENTITY::GET_ENTITY_MODEL(saddle);
    const BOOL isHorse = PED::_IS_THIS_MODEL_A_HORSE(model);
    HR_DEBUG("snapshot: model %s (%s), _IS_THIS_MODEL_A_HORSE=%d", horse::hashString(model).c_str(), horse::label(model).c_str(), isHorse);
    if (!isHorse) {
        r.error = "That isn't a horse";
        return r;
    }

    // Outfit and components. Saddle and tack are left out: by shop category (log1: 0xEFB31921, 0xBAA7E618, 0x17CEB41A,
    // 0x80451C25) and by the known component hashes, see Rotation.h.
    const Hash outfit = PED::_GET_PED_META_OUTFIT_HASH(saddle);
    const int metaType = PED::_GET_META_PED_TYPE(saddle);
    const int n = PED::_GET_NUM_COMPONENTS_IN_PED(saddle);
    HR_DEBUG("snapshot: outfit=%s _GET_META_PED_TYPE=%d _GET_NUM_COMPONENTS_IN_PED=%d", horse::hashString(outfit).c_str(), metaType, n);
    std::vector<std::pair<unsigned, unsigned>> comps;
    for (int i = 0; i < n && i < kMaxComponents; ++i) {
        alignas(8) std::int64_t status = 0, wearable = 0;
        const Hash c = PED::_GET_SHOP_ITEM_COMPONENT_AT_INDEX(saddle, i, true, reinterpret_cast<BOOL*>(&status), reinterpret_cast<Hash*>(&wearable));
        const Hash cat = c != 0 ? PED::_GET_SHOP_ITEM_COMPONENT_CATEGORY(c, metaType, false) : 0;
        const bool tack = c != 0 && (rotation::isTackCategory(cat) || rotation::isKnownTackComponent(c));
        HR_DEBUG("snapshot: component[%d]=%s category=%s%s", i, horse::hashString(c).c_str(), horse::hashString(cat).c_str(),
                 c == 0 ? " (empty)" : tack ? " (saddle/tack, left out)" : "");
        comps.emplace_back(c, cat);
    }
    storage::HorseRecord rec;
    rec.components = rotation::nonTack(comps);

    // Gender: IS_PED_MALE. No native in the pinned DB sets it (restore is by model only).
    const BOOL male = PED::IS_PED_MALE(saddle);
    HR_DEBUG("snapshot: IS_PED_MALE=%d", male);

    // Bonding: the pinned DB has only setters. Log the attribute ranks and points of the first indices (M4).
    for (int a = 0; a < kAttributeProbe; ++a)
        HR_DEBUG("snapshot: attribute %d rank=%d points=%d (bond candidate, log only)", a, ATTRIBUTE::GET_ATTRIBUTE_RANK(saddle, a), ATTRIBUTE::GET_ATTRIBUTE_POINTS(saddle, a));

    // Name: no native reads a horse's player-given name, so the record carries the breed label.
    if (rec.components.empty() && outfit == 0) {
        r.error = "Could not read this horse's look, so it was not stored";
        HR_WARN("snapshot: no components and no outfit hash read; refusing to store");
        return r;
    }
    rec.id = horse::makeId(stampNow(), static_cast<unsigned>(GetTickCount64() ^ (static_cast<unsigned>(std::rand()) << 8)));
    rec.name = horse::label(model);
    rec.model = horse::hashString(model);
    rec.gender = male ? 1 : 0;
    rec.storedAt = isoNow();
    rec.stats = nlohmann::json{{"outfit", horse::hashString(outfit)}, {"nameSource", "model"}, {"male", male != 0}, {"state", rotation::kStateStored}};

    r.ok = true;
    r.record = std::move(rec);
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
