#include "HorseKeeper.h"

#include "Appearance.h"
#include "Config.h"
#include "HorseInfo.h"
#include "HorseSnapshot.h"
#include "Log.h"
#include "NameMemory.h"
#include "NameProbe.h"
#include "ProbeText.h"
#include "Rotation.h"
#include "natives/natives.h"

#include <windows.h>

#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace hr::HorseKeeper {

namespace {

constexpr int kCores = 2;  // health, stamina (the horse deadeye core is 0 in every exp1 log)
constexpr size_t kMaxJobs = 8;

struct Job {
    int horse = 0;
    Keep keep;
    std::string when;
    ULONGLONG start = 0;
    std::vector<unsigned> delays;
    size_t next = 0;
};
std::vector<Job> g_jobs;
std::map<int, std::string> g_names;  // text the game may keep a pointer to: node addresses are stable, entries are only ever replaced

bool on() { return config().debugMenu; }

void dress(int horse, const Keep& k, const std::vector<appearance::Asset>& stored) {
    for (const std::string& c : rotation::nonTackText(k.components)) {
        unsigned h = 0;
        if (!horse::parseHash(c, h) || h == 0) continue;
        PED::_APPLY_SHOP_ITEM_TO_PED(horse, h, true, false, false);
    }
    for (const appearance::Asset& a : stored) PED::_SET_META_PED_TAG(horse, a.drawable, a.albedo, a.normal, a.material, a.palette, a.tint0, a.tint1, a.tint2);
    PED::_UPDATE_PED_VARIATION(horse, false, true, true, true, false);
}

void keepName(int horse, const Keep& k, const std::string& w) {
    if (k.givenName.empty()) return;
    setPromptName(horse, k.givenName, w.c_str());
}

void keepLook(int horse, const Keep& k, const std::string& w, bool lastStep) {
    const std::vector<appearance::Asset> stored = appearance::decodeAll(k.assets);
    if (stored.empty()) return;
    appearance::Diff d = appearance::compare(stored, HorseSnapshot::readAssets(horse));
    if (d.same()) {
        HR_INFO("keep[%s]: look: same (%d layer(s))", w.c_str(), d.matched);
        return;
    }
    const int liveBefore = d.matched + static_cast<int>(d.extra.size());
    HR_INFO("keep[%s]: look: DIFFERENT (%d matched, %d missing, %d extra, %d live layer(s)); dressing again", w.c_str(), d.matched, static_cast<int>(d.missing.size()),
            static_cast<int>(d.extra.size()), liveBefore);
    dress(horse, k, stored);
    d = appearance::compare(stored, HorseSnapshot::readAssets(horse));
    HR_INFO("keep[%s]: look right after dressing: %d matched, %d missing, %d extra", w.c_str(), d.matched, static_cast<int>(d.missing.size()), static_cast<int>(d.extra.size()));
    if (!d.same() && lastStep && d.matched == 0) {
        // The Hungarian Halfbred of the exp1 test had 0 live layers and no preset helped within 0.3 s. Try the presets here, late, and log each.
        const int n = std::min(PED::GET_NUM_META_PED_OUTFITS(horse), 24);
        for (int p = 0; p < n; ++p) {
            PED::_EQUIP_META_PED_OUTFIT_PRESET(horse, p, false);
            dress(horse, k, stored);
            const appearance::Diff e = appearance::compare(stored, HorseSnapshot::readAssets(horse));
            HR_INFO("keep[%s]: look: preset %d of %d -> %d matched, %d missing, %d extra", w.c_str(), p, n, e.matched, static_cast<int>(e.missing.size()), static_cast<int>(e.extra.size()));
            if (e.same()) break;
        }
    }
}

void keepGender(int horse, const Keep& k, const std::string& w) {
    if (!k.hasGender) return;
    const bool want = k.gender == 1;
    const bool male = PED::IS_PED_MALE(horse) != 0;
    const float f = PED::_GET_CHAR_EXPRESSION(horse, probe::kSexFeature);
    if (male == want) {
        HR_INFO("keep[%s]: gender: %s as stored (IS_PED_MALE=%d, feature %.3f)", w.c_str(), want ? "male" : "female", male ? 1 : 0, f);
        return;
    }
    PED::_SET_CHAR_EXPRESSION(horse, probe::kSexFeature, probe::sexValue(want));
    PED::_UPDATE_PED_VARIATION(horse, false, true, true, true, false);
    HR_INFO("keep[%s]: gender: stored %s, IS_PED_MALE was %d (feature %.3f); wrote feature %.1f + update variation -> IS_PED_MALE=%d feature %.3f", w.c_str(),
            want ? "male" : "female", male ? 1 : 0, f, probe::sexValue(want), PED::IS_PED_MALE(horse) ? 1 : 0, PED::_GET_CHAR_EXPRESSION(horse, probe::kSexFeature));
}

void keepState(int horse, const Keep& k, const std::string& w) {
    const nlohmann::json& s = k.stats;
    if (!s.is_object() || !s.contains("cores") || !s["cores"].is_array()) {
        HR_INFO("keep[%s]: state: the record has no cores/health/dirt (stored by an older build), left as the game made it", w.c_str());
        return;
    }
    const nlohmann::json& c = s["cores"];
    for (int i = 0; i < kCores && i < static_cast<int>(c.size()); ++i) {
        if (!c[i].is_number_integer()) continue;
        const int want = names::restoreValue(c[i].get<int>(), 100), cur = ATTRIBUTE::_GET_ATTRIBUTE_CORE_VALUE(horse, i);
        if (cur == want) continue;
        ATTRIBUTE::_SET_ATTRIBUTE_CORE_VALUE(horse, i, want);
        HR_INFO("keep[%s]: core %d: was %d, stored %d -> %d", w.c_str(), i, cur, c[i].get<int>(), ATTRIBUTE::_GET_ATTRIBUTE_CORE_VALUE(horse, i));
    }
    if (s.contains("health") && s["health"].is_number_integer()) {
        const int max = ENTITY::GET_ENTITY_MAX_HEALTH(horse, false), cur = ENTITY::GET_ENTITY_HEALTH(horse);
        const int want = names::restoreValue(s["health"].get<int>(), max);
        if (want > 0 && cur > 0 && !ENTITY::IS_ENTITY_DEAD(horse) && cur != want) {  // never write 0 (that kills the horse) and never touch a dead one
            ENTITY::SET_ENTITY_HEALTH(horse, want, 0);
            HR_INFO("keep[%s]: health: was %d of %d, stored %d -> %d", w.c_str(), cur, max, s["health"].get<int>(), ENTITY::GET_ENTITY_HEALTH(horse));
        }
    }
    if (s.contains("dirt") && s["dirt"].is_number()) {
        const float want = names::restoreDirt(s["dirt"].get<float>()), cur = PED::_GET_PED_DIRT_LEVEL(horse, false);
        if (std::fabs(cur - want) > 0.01f) {
            PED::_SET_PED_DIRT_CLEANED(horse, want, -1, true, true);
            HR_INFO("keep[%s]: dirt: was %.3f, stored %.3f -> %.3f (composite layer %.3f)", w.c_str(), cur, s["dirt"].get<float>(), PED::_GET_PED_DIRT_LEVEL(horse, false),
                    PED::_GET_PED_DIRT_LEVEL(horse, true));
        }
    }
}

void keepRanks(int horse, const Keep& k, const std::string& w) {
    const nlohmann::json& s = k.stats;
    if (!s.is_object() || !s.contains("attributes") || !s["attributes"].is_array()) return;
    const nlohmann::json& a = s["attributes"];
    for (int i = 0; i < HorseSnapshot::kAttributesRestored && i < static_cast<int>(a.size()); ++i) {
        if (!a[i].is_array() || a[i].size() != 2 || !a[i][0].is_number_integer()) continue;
        const int want = a[i][0].get<int>(), cur = ATTRIBUTE::GET_ATTRIBUTE_RANK(horse, i);
        if (!names::rankAboveStored(cur, want)) continue;
        const int bonus = ATTRIBUTE::GET_ATTRIBUTE_BONUS_RANK(horse, i), base = ATTRIBUTE::GET_ATTRIBUTE_BASE_RANK(horse, i);
        ATTRIBUTE::SET_ATTRIBUTE_BONUS_RANK(horse, i, 0);
        int now = ATTRIBUTE::GET_ATTRIBUTE_RANK(horse, i);
        HR_INFO("keep[%s]: rank %d: %d above stored %d (base %d, bonus getter %d); SET_ATTRIBUTE_BONUS_RANK(0) -> %d", w.c_str(), i, cur, want, base, bonus, now);
        if (names::rankAboveStored(now, want)) {
            ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK(horse, i, want);
            const int now2 = ATTRIBUTE::GET_ATTRIBUTE_RANK(horse, i);
            HR_INFO("keep[%s]: rank %d: still %d; SET_ATTRIBUTE_BASE_RANK(%d) -> %d", w.c_str(), i, now, want, now2);
        }
    }
}

}  // namespace

Keep fromRecord(const storage::HorseRecord& r) {
    Keep k;
    k.id = r.id;
    k.label = r.name;
    k.model = r.model;
    k.givenName = r.givenName;
    k.components = r.components;
    k.assets = r.assets;
    k.gender = r.gender;
    k.hasGender = r.hasGender;
    k.stats = r.stats;
    return k;
}

bool setPromptName(int horse, const std::string& name, const char* when) {
    if (!on() || name.empty() || horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return false;
    std::string& slot = g_names[horse];
    slot = name;
    PED::_SET_PED_PROMPT_NAME(horse, slot.c_str());
    HR_INFO("keep[%s]: name \"%s\" set as lock-on text; the game reads back %s", when ? when : "", name.c_str(), probe::quoted(NameProbe::readGameName(horse)).c_str());
    return true;
}

void applyNow(int horse, const Keep& k, const char* when, bool last) {
    if (!on()) return;
    if (horse == 0 || !ENTITY::DOES_ENTITY_EXIST(horse)) return;
    const std::string w = when ? when : "";
    HR_INFO("keep[%s]: ---- %s (horse %d) ----", w.c_str(), k.label.c_str(), horse);
    keepName(horse, k, w);
    keepLook(horse, k, w, last);
    keepGender(horse, k, w);
    keepState(horse, k, w);
    keepRanks(horse, k, w);
}

void schedule(int horse, const Keep& k, const char* when, const std::vector<unsigned>& delaysMs) {
    if (!on() || horse == 0) return;
    for (size_t i = 0; i < g_jobs.size();)
        if (g_jobs[i].horse == horse) g_jobs.erase(g_jobs.begin() + static_cast<std::ptrdiff_t>(i));
        else ++i;
    if (g_jobs.size() >= kMaxJobs) g_jobs.erase(g_jobs.begin());
    Job j;
    j.horse = horse;
    j.keep = k;
    j.when = when ? when : "";
    j.start = GetTickCount64();
    j.delays = delaysMs;
    g_jobs.push_back(std::move(j));
}

void tick() {
    if (g_jobs.empty()) return;
    const ULONGLONG now = GetTickCount64();
    for (size_t i = 0; i < g_jobs.size();) {
        Job& j = g_jobs[i];
        if (!ENTITY::DOES_ENTITY_EXIST(j.horse)) {
            HR_INFO("keep[%s]: horse %d is gone, schedule dropped", j.when.c_str(), j.horse);
            g_names.erase(j.horse);
            g_jobs.erase(g_jobs.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        if (j.next < j.delays.size() && now - j.start >= j.delays[j.next]) {
            const std::string w = j.when + " +" + std::to_string(j.delays[j.next]) + "ms";
            const int horse = j.horse;
            const Keep k = j.keep;
            ++j.next;
            applyNow(horse, k, w.c_str(), j.next >= j.delays.size());
            NameProbe::logState(horse, w.c_str());
            continue;  // g_jobs may have changed: re-check from the same index
        }
        if (j.next >= j.delays.size()) {
            g_jobs.erase(g_jobs.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }
}

void onScriptStart() {
    g_jobs.clear();
    g_names.clear();
}

}  // namespace hr::HorseKeeper
