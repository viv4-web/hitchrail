#include "HorseLog.h"

#include "Config.h"
#include "Context.h"
#include "HorseInfo.h"
#include "Log.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace hr::HorseLog {

namespace {

Ped g_prevSaddle = 0;
bool g_havePrev = false;
int g_blockNo = 0;  // numbering restarts for every logNearby call

float dist(const Vector3& a, const Vector3& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

bool isHorse(Ped p) {
    return p != 0 && ENTITY::DOES_ENTITY_EXIST(p) && PED::_IS_THIS_MODEL_A_HORSE(ENTITY::GET_ENTITY_MODEL(p));
}

void logComponents(Ped h, const char* tag) {
    const int metaType = PED::_GET_META_PED_TYPE(h);
    const int n = PED::_GET_NUM_COMPONENTS_IN_PED(h);
    const int nCat = PED::_GET_NUM_COMPONENT_CATEGORIES_IN_PED(h);
    HR_INFO("horselog: %s components: _GET_META_PED_TYPE=%d _GET_NUM_COMPONENTS_IN_PED=%d _GET_NUM_COMPONENT_CATEGORIES_IN_PED=%d outfit=%s", tag, metaType, n,
            nCat, horse::hashString(PED::_GET_PED_META_OUTFIT_HASH(h)).c_str());
    for (int i = 0; i < n && i < 64; ++i) {
        alignas(8) std::int64_t status = 0, wearable = 0;
        const Hash c = PED::_GET_SHOP_ITEM_COMPONENT_AT_INDEX(h, i, true, reinterpret_cast<BOOL*>(&status), reinterpret_cast<Hash*>(&wearable));
        if (c == 0) {
            HR_INFO("horselog: %s   component[%d]=0x00000000 (empty)", tag, i);
            continue;
        }
        // The old category read (_GET_CATEGORY_OF_COMPONENT_AT_INDEX, p2=0) returned 0 for every component, so try
        // p2=1 as well, and ask the shop-item side for the category of this component hash.
        const Hash catIdx0 = PED::_GET_CATEGORY_OF_COMPONENT_AT_INDEX(h, i, 0);
        const Hash catIdx1 = PED::_GET_CATEGORY_OF_COMPONENT_AT_INDEX(h, i, 1);
        const Hash catShop = PED::_GET_SHOP_ITEM_COMPONENT_CATEGORY(c, metaType, false);
        const Hash catShopMp = PED::_GET_SHOP_ITEM_COMPONENT_CATEGORY(c, metaType, true);
        const BOOL using_ = PED::_IS_META_PED_USING_COMPONENT(h, c);
        HR_INFO("horselog: %s   component[%d]=%s wearable=%s status=%d usingComponent=%d category: atIndex(p2=0)=%s atIndex(p2=1)=%s shopItem=%s shopItemMp=%s",
                tag, i, horse::hashString(c).c_str(), horse::hashString(static_cast<unsigned>(wearable)).c_str(), static_cast<int>(status), using_,
                horse::hashString(catIdx0).c_str(), horse::hashString(catIdx1).c_str(), horse::hashString(catShop).c_str(),
                horse::hashString(catShopMp).c_str());
    }
    for (int i = 0; i < nCat && i < 64; ++i)
        HR_INFO("horselog: %s   category[%d]=%s", tag, i, horse::hashString(PED::_GET_PED_COMPONENT_CATEGORY_BY_INDEX(h, i)).c_str());
    // Asset layers (drawable/albedo/normal/material per index), another way to tell the parts apart.
    for (int i = 0; i < 32; ++i) {
        alignas(8) std::int64_t dr = 0, al = 0, no = 0, ma = 0;
        if (!PED::GET_META_PED_ASSET_GUIDS(h, i, reinterpret_cast<Hash*>(&dr), reinterpret_cast<Hash*>(&al), reinterpret_cast<Hash*>(&no), reinterpret_cast<Hash*>(&ma))) break;
        HR_INFO("horselog: %s   asset[%d] drawable=%s albedo=%s normal=%s material=%s", tag, i, horse::hashString(static_cast<unsigned>(dr)).c_str(),
                horse::hashString(static_cast<unsigned>(al)).c_str(), horse::hashString(static_cast<unsigned>(no)).c_str(),
                horse::hashString(static_cast<unsigned>(ma)).c_str());
    }
}

void logBlock(Ped h, int no, const char* why) {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Hash model = ENTITY::GET_ENTITY_MODEL(h);
    const Vector3 hp = ENTITY::GET_ENTITY_COORDS(h, true, false), pp = ENTITY::GET_ENTITY_COORDS(me, true, false);
    const float d = dist(hp, pp);
    char tag[96];
    std::snprintf(tag, sizeof tag, "horse #%d %s %.1f m", no, horse::label(model).c_str(), d);
    HR_INFO("horselog: ==== %s (handle %d, %s) ====", tag, h, why);

    const Ped saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player), active = PLAYER::_GET_ACTIVE_HORSE_FOR_PLAYER(player),
              temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player), owned = PLAYER::GET_MOUNT_OWNED_BY_PLAYER(player);
    HR_INFO("horselog: %s player: _GET_SADDLE_HORSE_FOR_PLAYER=%d _GET_ACTIVE_HORSE_FOR_PLAYER=%d _GET_TEMP_PLAYER_HORSE=%d GET_MOUNT_OWNED_BY_PLAYER=%d (player %d)",
            tag, saddle, active, temp, owned, player);
    HR_INFO("horselog: %s this horse is: saddle=%d active=%d temp=%d owned=%d", tag, h == saddle, h == active, h == temp, h == owned);

    const Ped rider = PED::_GET_RIDER_OF_MOUNT(h, false);
    HR_INFO("horselog: %s model=%s model-hash=%s pos=(%.2f, %.2f, %.2f) dead=%d mountedByPlayer=%d (GET_MOUNT(player)=%d IS_PED_ON_MOUNT=%d) rider=%d male=%d", tag,
            horse::label(model).c_str(), horse::hashString(model).c_str(), hp.x, hp.y, hp.z, ENTITY::IS_ENTITY_DEAD(h) ? 1 : 0,
            PED::GET_MOUNT(me) == h, PED::GET_MOUNT(me), PED::IS_PED_ON_MOUNT(me), rider, PED::IS_PED_MALE(h));

    const Player owner = PLAYER::_GET_PLAYER_OWNER_OF_MOUNT(h);
    const Ped animalOwner = PED::_GET_ACTIVE_ANIMAL_OWNER(h);
    HR_INFO("horselog: %s _GET_PLAYER_OWNER_OF_MOUNT=%d (255 = no owner) _GET_ACTIVE_ANIMAL_OWNER=%d (player ped %d)", tag, owner, animalOwner, me);

    // Owner and stolen flags (for the stolen-horse test at Valentine). The game has no "stolen" native that was found, so these are the
    // candidates side by side: who owns it, whether the persistence system owns it, taming state, wild flag, whether it was lassoed or
    // is controlled by a player, and whether it is the last horse the player rode. Compare an owned, a former and a stolen horse.
    HR_INFO("horselog: %s OWNER/STOLEN FLAGS: ownerPlayer=%d (255 = none) animalOwnerIsPlayerPed=%d animalOwner=%d ownedByPlayer(GET_MOUNT_OWNED_BY_PLAYER)=%d "
            "persistenceSystem=%d tamingState=%d wild=%d lassoed=%d controlledByPlayer=%d lastMountOfPlayer=%d",
            tag, owner, animalOwner == me, animalOwner, h == owned, ENTITY::_IS_ENTITY_OWNED_BY_PERSISTENCE_SYSTEM(h), PED::_GET_HORSE_TAMING_STATE(h),
            FLOCK::_GET_ANIMAL_IS_WILD(h), PED::IS_PED_LASSOED(h), PED::_IS_ANIMAL_CONTROLLED_BY_A_PLAYER(h), PED::_GET_LAST_MOUNT(me) == h);

    logComponents(h, tag);
    HR_INFO("horselog: ==== end %s ====", tag);
}

// Horses within kRadius of the player, plus the player's saddle / active / temp horse wherever it is.
std::vector<Ped> collect() {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Vector3 pp = ENTITY::GET_ENTITY_COORDS(me, true, false);
    std::vector<Ped> out;
    auto add = [&](Ped p) {
        if (!isHorse(p)) return;
        for (Ped q : out)
            if (q == p) return;
        out.push_back(p);
    };
    for (Ped p : {PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player), PLAYER::_GET_ACTIVE_HORSE_FOR_PLAYER(player), PLAYER::_GET_TEMP_PLAYER_HORSE(player),
                  PLAYER::GET_MOUNT_OWNED_BY_PLAYER(player), PED::GET_MOUNT(me)})
        add(p);
    constexpr int kMax = 64;
    alignas(8) std::int64_t buf[kMax + 1] = {};
    buf[0] = kMax;
    const int n = PED::GET_PED_NEARBY_PEDS(me, reinterpret_cast<Any*>(buf), -1, 0);
    for (int i = 0; i < n && i < kMax; ++i) {
        const Ped p = static_cast<Ped>(buf[i + 1]);
        if (p == 0 || p == me || !isHorse(p)) continue;
        if (dist(ENTITY::GET_ENTITY_COORDS(p, true, false), pp) <= kRadius) add(p);
    }
    return out;
}

}  // namespace

void logNearby(const char* why) {
    const std::vector<Ped> horses = collect();
    HR_INFO("horselog: ######## %s: %d horse(s) ########", why, static_cast<int>(horses.size()));
    g_blockNo = 0;
    for (Ped h : horses) logBlock(h, ++g_blockNo, why);
    HR_INFO("horselog: ######## end %s ########", why);
    Context::logNearbyPeds(why);
}

std::vector<int> nearbyHorses() { return collect(); }

void tick() {
    if (config().logLevel != log::Level::Debug) return;
    const Ped saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(PLAYER::PLAYER_ID());
    if (!g_havePrev) {
        g_prevSaddle = saddle;
        g_havePrev = true;
        return;
    }
    if (saddle == g_prevSaddle) return;
    const Ped old = g_prevSaddle;
    g_prevSaddle = saddle;
    HR_INFO("horselog: ######## saddle horse changed: old=%d new=%d ########", old, saddle);
    g_blockNo = 0;
    if (isHorse(old)) logBlock(old, ++g_blockNo, "old saddle horse");
    else HR_INFO("horselog: old saddle horse %d no longer exists", old);
    if (isHorse(saddle)) logBlock(saddle, ++g_blockNo, "new saddle horse");
    else HR_INFO("horselog: new saddle horse %d does not exist", saddle);
    HR_INFO("horselog: ######## end saddle change ########");
}

}  // namespace hr::HorseLog
