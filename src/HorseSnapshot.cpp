#include "HorseSnapshot.h"

#include "HorseInfo.h"
#include "Log.h"
#include "NameMemory.h"
#include "NameProbe.h"
#include "Storage.h"
#include "ProbeText.h"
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
constexpr int kMaxAssets = 48;

}  // namespace

std::vector<appearance::Asset> readAssets(int horse) {
    std::vector<appearance::Asset> out;
    for (int i = 0; i < kMaxAssets; ++i) {
        alignas(8) std::int64_t dr = 0, al = 0, no = 0, ma = 0, pal = 0, t0 = 0, t1 = 0, t2 = 0;
        if (!PED::GET_META_PED_ASSET_GUIDS(horse, i, reinterpret_cast<Hash*>(&dr), reinterpret_cast<Hash*>(&al), reinterpret_cast<Hash*>(&no), reinterpret_cast<Hash*>(&ma))) break;
        PED::GET_META_PED_ASSET_TINT(horse, i, reinterpret_cast<Hash*>(&pal), reinterpret_cast<int*>(&t0), reinterpret_cast<int*>(&t1), reinterpret_cast<int*>(&t2));
        appearance::Asset a;
        a.drawable = static_cast<unsigned>(dr); a.albedo = static_cast<unsigned>(al); a.normal = static_cast<unsigned>(no); a.material = static_cast<unsigned>(ma);
        a.palette = static_cast<unsigned>(pal); a.tint0 = static_cast<int>(t0); a.tint1 = static_cast<int>(t1); a.tint2 = static_cast<int>(t2);
        if (!appearance::isEmpty(a)) out.push_back(a);
    }
    return out;
}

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

    // The exact look: every asset layer with its tints. Components alone are not enough (a one-component record gave a random coat).
    for (const appearance::Asset& a : readAssets(saddle)) rec.assets.push_back(appearance::encode(a));
    HR_INFO("snapshot: %d asset layer(s) stored", static_cast<int>(rec.assets.size()));
    for (const std::string& a : rec.assets) HR_DEBUG("snapshot: asset %s", a.c_str());

    // Gender: IS_PED_MALE. No native in the pinned DB sets it (restore is by model only).
    const BOOL male = PED::IS_PED_MALE(saddle);
    HR_DEBUG("snapshot: IS_PED_MALE=%d", male);

    // Bonding: the pinned DB has only setters (_SET_MOUNT_BONDING_LEVEL, COMPENDIUM_HORSE_BONDING), so the level cannot be read.
    // The attribute ranks and points are kept: in the rot2 test the take-out horse had lower ranks than the original.
    nlohmann::json attrs = nlohmann::json::array();
    for (int a = 0; a < kAttributeCount; ++a) {
        const int rank = ATTRIBUTE::GET_ATTRIBUTE_RANK(saddle, a), points = ATTRIBUTE::GET_ATTRIBUTE_POINTS(saddle, a);
        attrs.push_back({rank, points});
        HR_DEBUG("snapshot: attribute %d rank=%d points=%d", a, rank, points);
    }

    NameProbe::logState(saddle, "store, snapshot");  // exp1: read-only; the values the horse has when it goes into the stable

    // Name: the record's `name` stays the breed label; `givenName` is what the game holds for the horse (GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_RAW_STRING,
    // exp1: returned "QZNAMETWO" for a horse named at a game stable), else the name remembered for this look (Storage::recallName).
    if (rec.components.empty() && rec.assets.empty() && outfit == 0) {
        r.error = "Could not read this horse's look, so it was not stored";
        HR_WARN("snapshot: no components and no outfit hash read; refusing to store");
        return r;
    }
    rec.id = horse::makeId(stampNow(), static_cast<unsigned>(GetTickCount64() ^ (static_cast<unsigned>(std::rand()) << 8)));
    rec.name = horse::coatLabel(model);
    rec.model = horse::hashString(model);
    rec.gender = male ? 1 : 0;
    rec.storedAt = isoNow();
    const std::string fp = names::lookFingerprint(rec.model, rec.assets);
    const std::string gameName = NameProbe::readGameName(saddle), remembered = Storage::recallName(fp);
    rec.givenName = names::chooseName(gameName, remembered);
    HR_INFO("snapshot: name: the game says %s, remembered %s -> %s", probe::quoted(gameName).c_str(), probe::quoted(remembered).c_str(), probe::quoted(rec.givenName).c_str());
    rec.stats = nlohmann::json{{"outfit", horse::hashString(outfit)}, {"nameSource", gameName.empty() ? (remembered.empty() ? "none" : "memory") : "game"}, {"male", male != 0},
                               {"state", rotation::kStateStored}, {"attributes", attrs}};
    // State, to be put back at take-out (exp1: a new horse gets the game's own cores and health, not these). Cores 0 and 1 are health and stamina.
    rec.stats["cores"] = nlohmann::json::array({ATTRIBUTE::_GET_ATTRIBUTE_CORE_VALUE(saddle, 0), ATTRIBUTE::_GET_ATTRIBUTE_CORE_VALUE(saddle, 1)});
    rec.stats["health"] = ENTITY::GET_ENTITY_HEALTH(saddle);
    rec.stats["healthMax"] = ENTITY::GET_ENTITY_MAX_HEALTH(saddle, false);
    rec.stats["dirt"] = PED::_GET_PED_DIRT_LEVEL(saddle, false);

    r.ok = true;
    r.record = std::move(rec);
    return r;
}

void applyAttributes(int horse, const nlohmann::json& stats, const char* when) {
    if (!stats.is_object() || !stats.contains("attributes") || !stats["attributes"].is_array()) {
        HR_DEBUG("attributes %s: the record has none (stored before rot3)", when);
        return;
    }
    const nlohmann::json& a = stats["attributes"];
    for (int i = 0; i < kAttributesRestored && i < static_cast<int>(a.size()); ++i) {
        if (!a[i].is_array() || a[i].size() != 2 || !a[i][0].is_number_integer() || !a[i][1].is_number_integer()) continue;
        const int wantRank = a[i][0].get<int>(), wantPoints = a[i][1].get<int>();
        const int rank = ATTRIBUTE::GET_ATTRIBUTE_RANK(horse, i), points = ATTRIBUTE::GET_ATTRIBUTE_POINTS(horse, i);
        if (rank == wantRank && points == wantPoints) {
            HR_INFO("attributes %s: %d rank=%d points=%d (as stored)", when, i, rank, points);
            continue;
        }
        ATTRIBUTE::SET_ATTRIBUTE_POINTS(horse, i, wantPoints);
        HR_INFO("attributes %s: %d was rank=%d points=%d, stored rank=%d points=%d; SET_ATTRIBUTE_POINTS -> rank=%d points=%d", when, i, rank, points, wantRank,
                wantPoints, ATTRIBUTE::GET_ATTRIBUTE_RANK(horse, i), ATTRIBUTE::GET_ATTRIBUTE_POINTS(horse, i));
    }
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
