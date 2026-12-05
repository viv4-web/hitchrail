#include "ReleaseProbe.h"

#include "Log.h"
#include "natives/natives.h"

#include <windows.h>

#include <string>

namespace hr::ReleaseProbe {

namespace {

PersChar g_persChar = 0;     // the horse's PERSCHAR, when the lookup found one
bool g_havePersChar = false;
ULONGLONG g_deletedAt = 0;   // GetTickCount64() at afterDelete, 0 when no settle logs are due
int g_settleDone = 0;        // 0: none logged, 1: +2 s logged, 2: +8 s logged
constexpr ULONGLONG kSettle1Ms = 2000, kSettle2Ms = 8000;

// "Found" for a PERSCHAR lookup: not 0, not -1, and the game says it is valid. The lookup's miss value is not
// documented, so the raw value is always logged.
bool persCharFound(PersChar pc) {
    if (pc == 0 || pc == -1) return false;
    return PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(pc) != 0;
}

// The player-level getters, plus the horse-level ones while the entity still exists.
void state(const char* when, int horse, bool horseAlive) {
    const Player player = PLAYER::PLAYER_ID();
    HR_INFO("probe: [%s] player: _GET_SADDLE_HORSE_FOR_PLAYER=%d GET_MOUNT_OWNED_BY_PLAYER=%d _GET_ACTIVE_HORSE_FOR_PLAYER=%d _GET_TEMP_PLAYER_HORSE=%d", when,
            PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player), PLAYER::GET_MOUNT_OWNED_BY_PLAYER(player), PLAYER::_GET_ACTIVE_HORSE_FOR_PLAYER(player),
            PLAYER::_GET_TEMP_PLAYER_HORSE(player));
    if (horseAlive) {
        const PersChar pc = PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(horse);
        HR_INFO("probe: [%s] horse %d: _GET_PLAYER_OWNER_OF_MOUNT=%d (player %d) _GET_PERSCHAR_INDEX_FROM_PED_INDEX=%d", when, horse,
                PLAYER::_GET_PLAYER_OWNER_OF_MOUNT(horse), player, pc);
    }
    if (g_havePersChar) {
        HR_INFO("probe: [%s] perschar %d: _IS_PERSISTENT_CHARACTER_VALID=%d _IS_PERSISTENT_CHARACTER_DEAD=%d _GET_PERSCHAR_PED_INDEX=%d", when, g_persChar,
                PERSCHAR::_IS_PERSISTENT_CHARACTER_VALID(g_persChar), PERSCHAR::_IS_PERSISTENT_CHARACTER_DEAD(g_persChar),
                PERSCHAR::_GET_PERSCHAR_PED_INDEX(g_persChar));
    }
}

}  // namespace

void run(int horse) {
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    g_persChar = 0;
    g_havePersChar = false;
    g_deletedAt = 0;
    g_settleDone = 0;

    HR_INFO("probe: ---- release probe on horse %d (player %d, ped %d) ----", horse, player, me);
    const PersChar pc = PERSCHAR::_GET_PERSCHAR_INDEX_FROM_PED_INDEX(horse);
    if (persCharFound(pc)) {
        g_persChar = pc;
        g_havePersChar = true;
    }
    state("before", horse, true);

    // 1. _CLEAR_ACTIVE_ANIMAL_OWNER(horse, true): "clear" is the only argument the DB has; true is the guess.
    PED::_CLEAR_ACTIVE_ANIMAL_OWNER(horse, true);
    HR_INFO("probe: step 1 _CLEAR_ACTIVE_ANIMAL_OWNER(%d, true) called", horse);
    state("after 1", horse, true);

    // 2. SET_PED_OWNS_ANIMAL(player ped, horse, false)
    PED::SET_PED_OWNS_ANIMAL(me, horse, false);
    HR_INFO("probe: step 2 SET_PED_OWNS_ANIMAL(%d, %d, false) called", me, horse);
    state("after 2", horse, true);

    // 3. _SET_PLAYER_OWNS_MOUNT(player, 0): the native takes a mount, not a flag; 0 (no mount) is how "false" is
    //    passed. Passing the horse would claim it, as Retrieve does.
    PLAYER::_SET_PLAYER_OWNS_MOUNT(player, 0);
    HR_INFO("probe: step 3 _SET_PLAYER_OWNS_MOUNT(%d, 0) called", player);
    state("after 3", horse, true);

    // 4. PERSCHAR: only when the lookup found one (see persCharFound).
    HR_INFO("probe: step 4 _GET_PERSCHAR_INDEX_FROM_PED_INDEX(%d) = %d -> %s", horse, pc, g_havePersChar ? "found, deleting" : "not found, _DELETE_PERSCHAR skipped");
    if (g_havePersChar) {
        PERSCHAR::_DELETE_PERSCHAR(g_persChar);
        HR_INFO("probe: step 4 _DELETE_PERSCHAR(%d) called", g_persChar);
        state("after 4", horse, ENTITY::DOES_ENTITY_EXIST(horse) != 0);
    }
    HR_INFO("probe: steps done, the horse is deleted next");
}

void afterDelete(int horse) {
    state("after delete", horse, ENTITY::DOES_ENTITY_EXIST(horse) != 0);
    g_deletedAt = GetTickCount64();
    g_settleDone = 0;
}

void tick() {
    if (g_deletedAt == 0) return;
    const ULONGLONG waited = GetTickCount64() - g_deletedAt;
    if (g_settleDone == 0 && waited >= kSettle1Ms) {
        state("settled +2s", 0, false);
        g_settleDone = 1;
    } else if (g_settleDone == 1 && waited >= kSettle2Ms) {
        state("settled +8s", 0, false);
        g_settleDone = 2;
        g_deletedAt = 0;
        HR_INFO("probe: ---- end of probe logs ----");
    }
}

void reclaim(int horse) {
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return;
    const Player player = PLAYER::PLAYER_ID();
    PLAYER::_SET_PED_AS_SADDLE_HORSE_FOR_PLAYER(player, horse);
    PLAYER::_SET_PLAYER_OWNS_MOUNT(player, horse);
    PED::SET_PED_OWNS_ANIMAL(PLAYER::PLAYER_PED_ID(), horse, true);
    HR_WARN("probe: the horse could not be deleted; ownership claimed again (best effort). A deleted PERSCHAR cannot be restored.");
    state("after reclaim", horse, true);
}

}  // namespace hr::ReleaseProbe
