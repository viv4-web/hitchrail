#include "NameProbe.h"

#include "Config.h"
#include "HorseInfo.h"
#include "HorseLog.h"
#include "Log.h"
#include "ProbeText.h"
#include "ScriptHook.h"
#include "StableOps.h"
#include "natives/natives.h"

#include <windows.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace hr::NameProbe {

namespace {

constexpr int kAttributes = 10;       // indices 0..9, as HorseSnapshot reads them
constexpr int kCores = 3;             // health, stamina, deadeye (RDR3 DB: eAttributeCore)
constexpr int kKeyboardMaxLen = 64;   // characters the test keyboard allows; the game gets +1, as ScriptHookRDR2DotNet's GetUserInput does
constexpr ULONGLONG kKeyboardCapMs = 180000;

// ---- helpers ----------------------------------------------------------------------------------------------------

// Text for the game must outlive the call: a small ring, as in Menu.cpp.
const char* keep(const std::string& s) {
    static std::string ring[16];
    static unsigned next = 0;
    ring[next % 16] = s;
    return ring[next++ % 16].c_str();
}

// MISC::VAR_STRING(10, "LITERAL_STRING", text), called by hand as in Menu.cpp.
const char* varString(const std::string& text) {
    sh::nativeInit(0xFA925AC00EB830B9ull);
    sh::nativePush64(sh::arg<int>(10));
    sh::nativePush64(sh::arg<const char*>("LITERAL_STRING"));
    sh::nativePush64(sh::arg<const char*>(keep(text)));
    return sh::ret<const char*>(sh::nativeCall());
}

// Reads a C string a native handed back without trusting the pointer: every page is checked with VirtualQuery first, and the text is
// cut at maxLen. A bad pointer gives a message instead of a crash.
std::string safeCString(const char* p, size_t maxLen, bool* ok = nullptr) {
    if (ok) *ok = false;
    if (!p) return "(null)";
    std::string out;
    const char* q = p;
    while (out.size() < maxLen) {
        MEMORY_BASIC_INFORMATION mbi;
        if (VirtualQuery(q, &mbi, sizeof mbi) != sizeof mbi || mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) != 0 || mbi.Protect == 0)
            return out.empty() ? std::string("(unreadable pointer)") : out + "...(unreadable)";
        const char* end = static_cast<const char*>(mbi.BaseAddress) + mbi.RegionSize;
        while (q < end && out.size() < maxLen) {
            if (*q == '\0') {
                if (ok) *ok = true;
                return out;
            }
            out += *q++;
        }
    }
    return out + "...(cut)";
}

bool exists(int horse) { return horse != 0 && ENTITY::DOES_ENTITY_EXIST(horse); }

std::string nameReaders(int horse) {
    const std::string raw = safeCString(PLAYER::GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_RAW_STRING(horse), 128);
    char b[160];
    std::snprintf(b, sizeof b, "overrideRawString=%s overrideHash=%s forLocalPlayerHash=%s", probe::quoted(raw).c_str(),
                  horse::hashString(PLAYER::GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_HASH(horse)).c_str(),
                  horse::hashString(PLAYER::GET_TARGET_CHARACTER_NAME_FOR_LOCAL_PLAYER(horse)).c_str());
    return b;
}

// ---- delayed read-backs ---------------------------------------------------------------------------------------------
struct Later {
    ULONGLONG at;
    int horse;
    std::string tag;
    bool full;  // logState, or only the sex and name readers
};
std::vector<Later> g_later;

void later(int horse, const std::string& tag, ULONGLONG afterMs, bool full) { g_later.push_back({GetTickCount64() + afterMs, horse, tag, full}); }

void logSexAndName(int horse, const std::string& tag) {
    if (!exists(horse)) {
        HR_INFO("probe: [%s] horse %d no longer exists", tag.c_str(), horse);
        return;
    }
    HR_INFO("probe: [%s] horse %d: IS_PED_MALE=%d sexFeature(0x%X)=%.3f | %s", tag.c_str(), horse, PED::IS_PED_MALE(horse), probe::kSexFeature,
            PED::_GET_CHAR_EXPRESSION(horse, probe::kSexFeature), nameReaders(horse).c_str());
}

// ---- the keyboard ---------------------------------------------------------------------------------------------------
struct Keyboard {
    std::string purpose;
    bool active = false;
    ULONGLONG start = 0;
    int last = -1;
    bool sawEditing = false;
};
Keyboard g_kb;
std::vector<std::string> g_notices;
struct KbResult {
    std::string purpose, text;
    bool ok = false;
};
std::vector<KbResult> g_kbResults;

void kbDone(const char* why) {
    HR_INFO("probe: keyboard done (%s) after %llu ms", why, static_cast<unsigned long long>(GetTickCount64() - g_kb.start));
    g_kb = Keyboard{};
}

void keyboardTick() {
    if (!g_kb.active) return;
    const ULONGLONG ms = GetTickCount64() - g_kb.start;
    const int st = MISC::UPDATE_ONSCREEN_KEYBOARD();
    if (st != g_kb.last) {
        HR_INFO("probe: keyboard status %d (%s) after %llu ms", st, probe::keyboardStatusName(st), static_cast<unsigned long long>(ms));
        g_kb.last = st;
    }
    if (st == 0) g_kb.sawEditing = true;
    if (st == 1) {
        // GET_ONSCREEN_KEYBOARD_RESULT is valid only on the tick UPDATE_ONSCREEN_KEYBOARD returned 1 (RDR3 DB comment), so read it right here.
        const std::string text = safeCString(MISC::GET_ONSCREEN_KEYBOARD_RESULT(), 512);
        HR_INFO("probe: keyboard result %s: %d bytes, %d characters (UTF-8 code points), bytes %s", probe::quoted(text).c_str(), static_cast<int>(text.size()),
                probe::codePoints(text), probe::hexBytes(text).c_str());
        if (g_kb.purpose == "test") g_notices.push_back("Keyboard returned " + std::to_string(probe::codePoints(text)) + " characters, see Hitchrail.log");
        else g_kbResults.push_back({g_kb.purpose, text, true});
        kbDone("finished");
    } else if (st == 2) {
        if (g_kb.purpose == "test") g_notices.push_back("Keyboard cancelled");
        else g_kbResults.push_back({g_kb.purpose, "", false});
        kbDone("cancelled");
    } else if (st == 3 && (g_kb.sawEditing || ms > 1500)) {
        if (g_kb.purpose == "test") g_notices.push_back(g_kb.sawEditing ? "Keyboard closed" : "The keyboard never opened, see Hitchrail.log");
        else g_kbResults.push_back({g_kb.purpose, "", false});
        kbDone(g_kb.sawEditing ? "went inactive after editing" : "never became active");
    } else if (ms > kKeyboardCapMs) {
        MISC::CANCEL_ONSCREEN_KEYBOARD();
        if (g_kb.purpose == "test") g_notices.push_back("Keyboard timed out");
        else g_kbResults.push_back({g_kb.purpose, "", false});
        kbDone("timed out, cancelled");
    }
}

// The test horse: a horse Hitchrail took out that nobody has saddled. Never the player's own horse.
int testHorse(std::string& why) {
    const int h = StableOps::testHorse();
    if (!exists(h)) {
        why = "No test horse: take a stored horse out first and do not saddle it";
        return 0;
    }
    const Player player = PLAYER::PLAYER_ID();
    if (h == PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player)) {  // not the owned-mount getter: take-out makes the player own the horse on purpose
        why = "That horse is already yours; the probe changes only an unsaddled test horse";
        return 0;
    }
    return h;
}

}  // namespace

void logState(int horse, const char* when) {
    if (!config().debugMenu) return;  // exp1 is debug-only: normal users get no extra log lines
    const std::string w = when ? when : "";
    if (!exists(horse)) {
        HR_INFO("probe: [%s] horse %d does not exist", w.c_str(), horse);
        return;
    }
    const Hash model = ENTITY::GET_ENTITY_MODEL(horse);
    HR_INFO("probe: [%s] ==== horse %d %s ====", w.c_str(), horse, horse::label(model).c_str());
    logSexAndName(horse, w);

    // Cores (0..100) and entity health. A new horse made by CREATE_PED may start full: compare the store line with the take-out lines.
    char cores[160];
    int n = 0;
    for (int c = 0; c < kCores; ++c)
        n += std::snprintf(cores + n, sizeof cores - n, "core%d=%d(overpowered=%d,bonusRank=%d) ", c, ATTRIBUTE::_GET_ATTRIBUTE_CORE_VALUE(horse, c),
                           ATTRIBUTE::_IS_ATTRIBUTE_CORE_OVERPOWERED(horse, c), ATTRIBUTE::GET_ATTRIBUTE_BONUS_RANK(horse, c));
    HR_INFO("probe: [%s] cores: %s| entityHealth=%d max=%d | dirt: layer0=%.3f layer1=%.3f damageCleanliness=%d", w.c_str(), cores, ENTITY::GET_ENTITY_HEALTH(horse),
            ENTITY::GET_ENTITY_MAX_HEALTH(horse, false), PED::_GET_PED_DIRT_LEVEL(horse, false), PED::_GET_PED_DIRT_LEVEL(horse, true),
            PED::_GET_PED_DAMAGE_CLEANLINESS(horse));

    // Attributes in two lines of five: points, rank, base rank, max rank, max points.
    for (int half = 0; half < 2; ++half) {
        char line[400];
        int len = 0;
        for (int a = half * 5; a < half * 5 + 5 && a < kAttributes; ++a)
            len += std::snprintf(line + len, sizeof line - len, "[%d] pts=%d rank=%d base=%d maxRank=%d maxPts=%d  ", a, ATTRIBUTE::GET_ATTRIBUTE_POINTS(horse, a),
                                 ATTRIBUTE::GET_ATTRIBUTE_RANK(horse, a), ATTRIBUTE::GET_ATTRIBUTE_BASE_RANK(horse, a), ATTRIBUTE::GET_MAX_ATTRIBUTE_RANK(horse, a),
                                 ATTRIBUTE::GET_MAX_ATTRIBUTE_POINTS(horse, a));
        HR_INFO("probe: [%s] attributes: %s", w.c_str(), line);
    }

    // Body morphs, read only.
    char morphs[900];
    int m = 0;
    for (int i = 0; i < probe::kHorseMorphCount; ++i)
        m += std::snprintf(morphs + m, sizeof morphs - m, "%s=%.2f ", probe::kHorseMorphs[i].label, PED::_GET_CHAR_EXPRESSION(horse, probe::kHorseMorphs[i].id));
    HR_INFO("probe: [%s] morphs: %s", w.c_str(), morphs);
}

void probeNearby() {
    const std::vector<int> horses = HorseLog::nearbyHorses();
    HR_INFO("probe: ######## Probe horses: %d horse(s) ########", static_cast<int>(horses.size()));
    const Player player = PLAYER::PLAYER_ID();
    const int saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player), temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player), out = StableOps::testHorse();
    for (int h : horses) {
        std::string tag = "probe";
        if (h == saddle) tag += " saddle horse";
        if (h == temp) tag += " temp horse";
        if (h == out) tag += " test horse (out)";
        logState(h, tag.c_str());
    }
    HR_INFO("probe: ######## end Probe horses ########");
}

std::string setLockOnName() {
    std::string why;
    const int h = testHorse(why);
    if (!h) return why;
    static int pass = 0;
    const bool second = (pass++ % 2) == 1;
    const std::string name = second ? "Hitchrail Test 2" : "Hitchrail Test 1";
    HR_INFO("probe: setLockOnName on test horse %d, variant %d (%s)", h, second ? 2 : 1, second ? "_SET_PED_PROMPT_NAME_2 with VAR_STRING" : "_SET_PED_PROMPT_NAME with a plain string");
    logSexAndName(h, "lock-on name, before");
    if (second) PED::_SET_PED_PROMPT_NAME_2(h, varString(name));
    else PED::_SET_PED_PROMPT_NAME(h, keep(name));
    logSexAndName(h, "lock-on name, right after");
    later(h, "lock-on name, +1 s", 1000, false);
    later(h, "lock-on name, +5 s", 5000, false);
    return "Lock-on name set to \"" + name + "\": aim at the horse and read its label";
}

std::string testGender(bool male) {
    std::string why;
    const int h = testHorse(why);
    if (!h) return why;
    HR_INFO("probe: testGender(%s) on test horse %d", male ? "male, feature 0.0" : "female, feature 1.0", h);
    logState(h, male ? "gender test male, before" : "gender test female, before");
    PED::_SET_CHAR_EXPRESSION(h, probe::kSexFeature, probe::sexValue(male));
    PED::_UPDATE_PED_VARIATION(h, false, true, true, true, false);  // the call the RDR3 DB comment says is needed afterwards; same arguments as dress()
    logSexAndName(h, "gender test, right after");
    later(h, "gender test, +1 s", 1000, false);
    later(h, "gender test, +3 s", 3000, false);
    later(h, "gender test, +10 s", 10000, true);
    return std::string("Sex set to ") + (male ? "male" : "female") + " on the test horse: look at it, then see Hitchrail.log";
}

bool openKeyboard(const std::string& purpose, const std::string& title, const std::string& defaultText, int maxChars) {
    if (g_kb.active) return false;
    // exp1: the title row stayed empty with title in windowTitle. Variants (alternating for the "test" purpose): 0 = windowTitle, 1 = p2.
    static int variant = 0;
    const int v = purpose == "test" ? (variant++ % 2) : 0;
    HR_INFO("probe: DISPLAY_ONSCREEN_KEYBOARD(purpose %s, title in %s, default %s, maxInputLength %d)", purpose.c_str(), v == 0 ? "windowTitle" : "p2", probe::quoted(defaultText).c_str(),
            maxChars + 1);
    static std::string kbTitle, kbDefault;  // the game may read these while the keyboard is open: not the 16-slot ring
    kbTitle = title;
    kbDefault = defaultText;
    if (v == 0) MISC::DISPLAY_ONSCREEN_KEYBOARD(0, kbTitle.c_str(), "", kbDefault.c_str(), "", "", "", maxChars + 1);
    else MISC::DISPLAY_ONSCREEN_KEYBOARD(0, "", kbTitle.c_str(), kbDefault.c_str(), "", "", "", maxChars + 1);
    g_kb = Keyboard{};
    g_kb.purpose = purpose;
    g_kb.active = true;
    g_kb.start = GetTickCount64();
    return true;
}

std::string startKeyboard() {
    if (!openKeyboard("test", "Hitchrail name test", "", kKeyboardMaxLen)) return "The keyboard is already open";
    return "Type a test name and press Enter";
}

bool takeKeyboardResult(const std::string& purpose, std::string& text, bool& ok) {
    for (size_t i = 0; i < g_kbResults.size(); ++i)
        if (g_kbResults[i].purpose == purpose) {
            text = g_kbResults[i].text;
            ok = g_kbResults[i].ok;
            g_kbResults.erase(g_kbResults.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    return false;
}

std::string readGameName(int horse) {
    if (!exists(horse)) return "";
    bool ok = false;
    const std::string s = safeCString(PLAYER::GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_RAW_STRING(horse), 128, &ok);
    return ok ? s : std::string();  // an unreadable pointer is "no name", never the error text
}

void logOwnership(int horse, const char* when) {
    if (!config().debugMenu) return;
    const Player player = PLAYER::PLAYER_ID();
    const Ped me = PLAYER::PLAYER_PED_ID();
    if (!exists(horse)) {
        HR_INFO("honour: [%s] horse %d does not exist", when, horse);
        return;
    }
    HR_INFO("honour: [%s] horse %d %s: madeByHitchrail=%d saddle=%d active=%d temp=%d ownedMount=%d | ownerOfMount=%d animalOwner=%d (player ped %d) tamingState=%d | mountedByPlayer=%d "
            "isHorseOnPlayerMount=%d | name=%s | health=%d dead=%d",
            when, horse, horse::label(ENTITY::GET_ENTITY_MODEL(horse)).c_str(), StableOps::madeHere(horse) ? 1 : 0, PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player),
            PLAYER::_GET_ACTIVE_HORSE_FOR_PLAYER(player), PLAYER::_GET_TEMP_PLAYER_HORSE(player), PLAYER::GET_MOUNT_OWNED_BY_PLAYER(player), PLAYER::_GET_PLAYER_OWNER_OF_MOUNT(horse),
            PED::_GET_ACTIVE_ANIMAL_OWNER(horse), me, PED::_GET_HORSE_TAMING_STATE(horse), PED::GET_MOUNT(me) == horse ? 1 : 0, PED::IS_PED_ON_MOUNT(me) ? 1 : 0,
            probe::quoted(readGameName(horse)).c_str(), ENTITY::GET_ENTITY_HEALTH(horse), ENTITY::IS_ENTITY_DEAD(horse) ? 1 : 0);
}

void markHonour() {
    const Ped me = PLAYER::PLAYER_PED_ID();
    const Player player = PLAYER::PLAYER_ID();
    HR_INFO("honour: ######## MARK: Vivek saw honour change NOW ########");
    const int mount = PED::GET_MOUNT(me);
    if (mount != 0) logOwnership(mount, "mark, ridden horse");
    const int saddle = PLAYER::_GET_SADDLE_HORSE_FOR_PLAYER(player), temp = PLAYER::_GET_TEMP_PLAYER_HORSE(player);
    if (saddle != 0 && saddle != mount) logOwnership(saddle, "mark, saddle horse");
    if (temp != 0 && temp != mount && temp != saddle) logOwnership(temp, "mark, temp horse");
}

// Logs each time the player gets on or off a horse, with the ownership state at that moment.
void mountWatch() {
    if (!config().debugMenu) return;
    static int last = 0;
    const int now = PED::GET_MOUNT(PLAYER::PLAYER_PED_ID());
    if (now == last) return;
    if (now != 0) logOwnership(now, "player mounted");
    else logOwnership(last, "player dismounted");
    last = now;
}

bool keyboardActive() { return g_kb.active; }

void tick() {
    keyboardTick();
    mountWatch();
    if (!g_later.empty()) {
        const ULONGLONG now = GetTickCount64();
        for (size_t i = 0; i < g_later.size();) {
            if (g_later[i].at > now) {
                ++i;
                continue;
            }
            const Later l = g_later[i];
            g_later.erase(g_later.begin() + static_cast<std::ptrdiff_t>(i));
            if (l.full) logState(l.horse, l.tag.c_str());
            else logSexAndName(l.horse, l.tag);
        }
    }
}

bool takeNotice(std::string& text) {
    if (g_notices.empty()) return false;
    text = g_notices.front();
    g_notices.erase(g_notices.begin());
    return true;
}

void onScriptStart() {
    if (g_kb.active) MISC::CANCEL_ONSCREEN_KEYBOARD();
    g_kb = Keyboard{};
    g_later.clear();
    g_notices.clear();
    g_kbResults.clear();
}

}  // namespace hr::NameProbe
