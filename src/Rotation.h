#pragma once
// The rules of the "rotation" model, with no game calls so they are unit-tested on the build host
// (tests/rotation_test.cpp). Hitchrail stores only TEMPORARY horses: the one the player just took the saddle off
// (the game's own owned horses are never touched). The game side (StableOps, HorseRestore) reads the facts and
// asks this header what to do.
//
// Evidence (log1 captures, backup save, 2026-12-05): an owned saddle horse is _GET_SADDLE_HORSE_FOR_PLAYER, and the
// moment the saddle moves to another horse the former horse becomes _GET_TEMP_PLAYER_HORSE. Stall and display copies
// are neither. Stolen NPC horses are neither until ridden (a mounted stolen horse is briefly the temp horse while the
// saddle is 0).

#include "HorseInfo.h"

#include <algorithm>
#include <string>
#include <vector>

namespace hr::rotation {

// ---- Ownership test -------------------------------------------------------------------------------------
struct Facts {
    int handle = 0;
    int saddle = 0;       // _GET_SADDLE_HORSE_FOR_PLAYER
    int temp = 0;         // _GET_TEMP_PLAYER_HORSE
    bool exists = false;
    bool alive = false;
    int components = 0;   // _GET_NUM_COMPONENTS_IN_PED (0 for a moment while the saddle moves)
};

enum class Verdict { Ok, Saddled, NotFormer, NotReady };

// Storable only if handle == temp horse AND handle != saddle horse AND it exists, is alive and has components.
inline Verdict check(const Facts& f) {
    if (f.handle != 0 && f.handle == f.saddle) return Verdict::Saddled;
    if (f.handle == 0 || f.handle != f.temp) return Verdict::NotFormer;
    if (!f.exists || !f.alive || f.components <= 0) return Verdict::NotReady;
    return Verdict::Ok;
}

inline const char* refusalText(Verdict v) {
    switch (v) {
        case Verdict::Ok: return "";
        case Verdict::Saddled: return "Move your saddle to another horse first.";
        case Verdict::NotFormer: return "Only your temporary horse can be stored.";
        case Verdict::NotReady: return "That horse can't be stored right now.";
    }
    return "";
}

// ---- Store target ---------------------------------------------------------------------------------------------
// Which horse the manual "Store at Hitchrail" looks at: the temp (former) horse when it is within range, even when the saddled horse is
// also in range; only when there is no temp horse in range the saddled horse is named (and refused with "Move your saddle..."), and
// with neither in range the answer is the "Only your temporary horse can be stored." refusal (1.0.1; before: "Only the horse you just took your saddle off..."). (rc1 log: saddle horse 1.6 m and temp
// horse 6.1 m away: the temp horse was stored.)
enum class TargetKind { None, Temp, Saddle };
inline TargetKind pickTarget(bool tempNear, bool saddleNear) { return tempNear ? TargetKind::Temp : saddleNear ? TargetKind::Saddle : TargetKind::None; }

// ---- Saddle / tack ----------------------------------------------------------------------------------------
// Shop categories of the saddle and tack components (log1: _GET_SHOP_ITEM_COMPONENT_CATEGORY): saddle, blanket, stirrups, bedroll-type gear.
inline constexpr unsigned kTackCategories[] = {0xEFB31921, 0xBAA7E618, 0x17CEB41A, 0x80451C25};
// The component hashes that carried those categories in the log1 captures. Old records (stored before categories were
// read) have no categories, so these are dropped by hash. 0xC76C46D9 appeared twice on the horse.
inline constexpr unsigned kKnownTackComponents[] = {0x18BB6B30, 0xC76C46D9, 0x41D52CD8, 0xC019F804};

inline bool isTackCategory(unsigned cat) {
    for (unsigned c : kTackCategories)
        if (c == cat) return true;
    return false;
}
inline bool isKnownTackComponent(unsigned hash) {
    for (unsigned c : kKnownTackComponents)
        if (c == hash) return true;
    return false;
}

// Components that are not saddle or tack, as "0x........" text. `withCategory` pairs a component hash with its shop
// category (0 when unknown). Empty hashes are dropped.
inline std::vector<std::string> nonTack(const std::vector<std::pair<unsigned, unsigned>>& withCategory) {
    std::vector<std::string> out;
    for (const auto& [hash, cat] : withCategory)
        if (hash != 0 && !isTackCategory(cat) && !isKnownTackComponent(hash)) out.push_back(horse::hashString(hash));
    return out;
}

// Same for stored text: drops the known tack hashes, keeps anything that is not a hash.
inline std::vector<std::string> nonTackText(const std::vector<std::string>& components) {
    std::vector<std::string> out;
    for (const std::string& c : components) {
        unsigned h = 0;
        if (horse::parseHash(c, h) && (h == 0 || isKnownTackComponent(h))) continue;
        out.push_back(c);
    }
    return out;
}

// Identity for the no-duplicates check: model + gender + the sorted components that are not saddle or tack. Hashes
// are parsed and re-printed ("0x2fd9844a" == "0X2FD9844A"). Two different horses of one breed with the same look have
// the same fingerprint (a known false positive).
inline std::string fingerprint(const std::string& model, bool male, const std::vector<std::string>& components) {
    auto norm = [](const std::string& t) {
        unsigned h = 0;
        return horse::parseHash(t, h) ? horse::hashString(h) : t;
    };
    std::vector<std::string> c;
    for (const std::string& x : nonTackText(components)) c.push_back(norm(x));
    std::sort(c.begin(), c.end());
    std::string out = norm(model) + "|" + (male ? "M" : "F") + "|";
    for (size_t i = 0; i < c.size(); ++i) out += (i ? "," : "") + c[i];
    return out;
}

// ---- "out" records ----------------------------------------------------------------------------------------
inline constexpr const char* kStateStored = "stored";
inline constexpr const char* kStateOut = "out";

// A record is "out" from Take out until the horse becomes the saddle horse (record dropped: the game owns it now) or
// disappears while still not saddled (record goes back to "stored"). The check runs about once a second; a horse
// must be missing on kOutMisses checks in a row, so a streaming hiccup does not send it back.
enum class OutAction { Keep, DropRecord, BackToStored };
inline constexpr int kOutMisses = 2;

struct OutTracker {
    int handle = 0;
    int misses = 0;
};

inline OutAction outStep(OutTracker& t, int saddle, bool exists) {
    if (t.handle != 0 && t.handle == saddle) return OutAction::DropRecord;
    if (exists) {
        t.misses = 0;
        return OutAction::Keep;
    }
    return ++t.misses >= kOutMisses ? OutAction::BackToStored : OutAction::Keep;
}

// An "out" record with no tracked horse (a new session, or a profile switched back) cannot have a horse: stored again.
inline bool outRecordIsOrphan(bool trackedHandle) { return !trackedHandle; }

// ---- Auto-store ---------------------------------------------------------------------------------------------
inline constexpr float kAutoStoreDistance = 50.0f;   // metres from the player
inline constexpr unsigned kAutoGiveUpMs = 15000;       // a candidate that never passes the test is forgotten

enum class AutoAction { None, Announce, Store, Forget };

struct AutoState {
    int lastSaddle = 0;       // the last non-zero saddle horse seen
    int candidate = 0;        // the former saddle horse being watched
    bool announced = false;
    unsigned long long waitingSince = 0;  // ms, when the candidate first failed the test
};

// Feed the saddle horse every frame. When it changes from A to a different horse B, A becomes the candidate. Only
// former saddle horses ever become candidates: a stolen horse that was never saddled does not.
inline void autoOnSaddle(AutoState& s, int saddle) {
    if (saddle == 0) return;  // briefly 0 while the saddle moves; keep lastSaddle
    if (s.lastSaddle != 0 && s.lastSaddle != saddle) {
        s.candidate = s.lastSaddle;
        s.announced = false;
        s.waitingSince = 0;
    }
    s.lastSaddle = saddle;
}

// Decide for the candidate. `enabled` includes the Debug gate, the Settings toggle and the story gate.
inline AutoAction autoStep(AutoState& s, unsigned long long nowMs, bool enabled, bool exists, Verdict v, float distance) {
    if (s.candidate == 0) return AutoAction::None;
    if (!enabled || !exists || v == Verdict::Saddled) {
        s.candidate = 0;
        s.announced = false;
        return AutoAction::Forget;
    }
    if (v != Verdict::Ok) {  // not the temp horse yet, or no components for a moment
        if (s.waitingSince == 0) s.waitingSince = nowMs;
        if (nowMs - s.waitingSince > kAutoGiveUpMs) {
            s.candidate = 0;
            s.announced = false;
            return AutoAction::Forget;
        }
        return AutoAction::None;
    }
    s.waitingSince = 0;
    if (!s.announced) {
        s.announced = true;
        return AutoAction::Announce;
    }
    return distance > kAutoStoreDistance ? AutoAction::Store : AutoAction::None;
}

// ---- A temp horse the game re-created from the save ----------------------------------------------------------
// rot2 and rot3 tests: after Store + save + reload a white Arabian stood at the stable and was _GET_TEMP_PLAYER_HORSE (owner-of-mount
// 255, animal owner = the player ped): the game keeps its last temp horse in the save and spawns it again, while Hitchrail held
// the same horse. Emptying the temp slot before the delete (rot3) did not stop it: the slot went 937986 -> 0, the horse was deleted,
// and the copy still came back at the spot where the horse had been unsaddled.
//
// The rule (rot4b, Vivek's answer to the model-only risk): in the first minutes after a script (re)start, a temp horse that this
// session never saw as the saddle horse, that is not one of our "out" horses and that nobody rides is the game's re-created copy
// when its MODEL equals the model of a stored record AND it stands within kRecreatedRadius metres of the position stored in that
// record (where the horse was stored, and where it was unsaddled when that is known). A record without a position (stored before
// rot4b) needs the model AND the look (the fingerprint) to match. Anything else is left alone; the log says why.
inline constexpr float kRecreatedRadius = 50.0f;

enum class Match { None, Exact, ModelPosition, TooFar, LookDiffers };

// distance < 0 means the record has no position.
inline Match recreatedMatch(const std::string& tempModel, const std::string& tempFingerprint, const std::string& recordModel, const std::string& recordFingerprint,
                            float distanceToStoredPosition) {
    auto norm = [](const std::string& t) {
        unsigned h = 0;
        return horse::parseHash(t, h) ? horse::hashString(h) : t;
    };
    if (norm(tempModel) != norm(recordModel)) return Match::None;
    const bool sameLook = tempFingerprint == recordFingerprint;
    if (distanceToStoredPosition < 0.0f) return sameLook ? Match::Exact : Match::LookDiffers;
    if (distanceToStoredPosition > kRecreatedRadius) return Match::TooFar;
    return sameLook ? Match::Exact : Match::ModelPosition;
}

inline bool isCopy(Match m) { return m == Match::Exact || m == Match::ModelPosition; }

inline const char* matchName(Match m) {
    switch (m) {
        case Match::Exact: return "exact";
        case Match::ModelPosition: return "model+position";
        case Match::TooFar: return "skipped (too far)";
        case Match::LookDiffers: return "skipped (no stored position, look differs)";
        case Match::None: return "no match";
    }
    return "?";
}

inline bool removeRecreatedTemp(Match match, bool trackedOut, bool seenAsSaddleThisSession, bool ridden, Verdict v) {
    return isCopy(match) && !trackedOut && !seenAsSaddleThisSession && !ridden && v == Verdict::Ok;
}

// ---- Story gate ----------------------------------------------------------------------------------------
// The game's stables open in Chapter 2 (the Hosea stable mission, "Exit Pursued by a Bruised Ego"). rot5: Hitchrail stays inactive
// unless the game says Open. Unknown (no detector found yet, see docs/NATIVES.md) counts as locked; the Debug-only "Ignore story
// gate" is the only way past it.
enum class Story { Unknown, Closed, Open };

// ---- Where and when a store may run ------------------------------------------------------------------------
// Ch2 test (rot3 build): leaving camp, the story swapped the player's horse during a mission (GET_MISSION_FLAG true, debounced
// 17:37:51, store 17:38:36) and auto-store put the story horse into Hitchrail. rot5: no store while a mission runs or within
// kEdgeWindowMs of a mission start or end, none while player control is off, and an auto-store candidate is only accepted when the
// saddle moved while the player stood within kTransferRange of both horses at a stable.
inline constexpr unsigned long long kEdgeWindowMs = 10000;
inline constexpr float kTransferRange = 10.0f;

// ---- When "stored at Hitchrail" may be said --------------------------------------------------------------
// rot5 test: the only "...stored at Hitchrail..." text on screen was the auto-store ANNOUNCE ("It will be stored at Hitchrail when you
// leave"); no store ran (no "Store" line in the log, record count 0, horse still there). rot6: the announce no longer says "stored",
// and the "stored" notice follows only a finished store: the record is in the file AND the horse is gone from the world.
enum class StoreEnd { Stored, NoRecord, HorseStays };
inline StoreEnd storeEnd(bool recordSaved, bool horseGone) {
    if (!recordSaved) return StoreEnd::NoRecord;  // never delete a horse that has no record
    return horseGone ? StoreEnd::Stored : StoreEnd::HorseStays;
}
inline const char* storeEndFailure(StoreEnd e) {
    switch (e) {
        case StoreEnd::NoRecord: return "the horse has no saved record";
        case StoreEnd::HorseStays: return "the horse could not be removed from the world";
        case StoreEnd::Stored: break;
    }
    return "";
}

inline bool inEdgeWindow(unsigned long long nowMs, unsigned long long lastEdgeMs) { return lastEdgeMs != 0 && nowMs >= lastEdgeMs && nowMs - lastEdgeMs < kEdgeWindowMs; }

// A saddle change the player made: both horses close to the player. (The game's story swaps look the same in the getters, so the
// mission, cutscene and window checks and the stable zone are what keep them out; this one only drops far-away horses.)
inline bool playerTransfer(bool oldExists, float oldDistance, bool newExists, float newDistance) {
    return oldExists && newExists && oldDistance <= kTransferRange && newDistance <= kTransferRange;
}
// The story detector reads two script globals (indices 249 and 35740, found by diffing dumps; see docs/NATIVES.md). Pure rules (1.0.0-rc1,
// from the rot8 test: 35740 is a progress counter that read 2 on a late save while 249 stayed 1):
//   Open    249 == 1 and 35740 >= 1 (as a positive 32-bit counter)
//   Closed  249 == 0 and 35740 == 0
//   Unknown anything else (unreadable, 249 above 1, one of each). Unknown counts as locked, so a moved index keeps Hitchrail out of the way.
struct FlagRead {
    bool ok = false;               // the slot could be read
    unsigned long long value = 0;
};
inline Story storyFromFlags(const FlagRead& a, const FlagRead& b) {
    if (!a.ok || !b.ok) return Story::Unknown;
    if (a.value == 1 && b.value >= 1 && b.value <= 0x7FFFFFFFull) return Story::Open;  // a counter: a negative int32 (high bit set) is not one
    if (a.value == 0 && b.value == 0) return Story::Closed;
    return Story::Unknown;
}
// StoryGateDetector in Hitchrail.ini: On (default) makes the gate follow the detector; Shadow only logs what the detector says and keeps the
// gate locked (test mode); Off does not read the globals and does not lock.
enum class Detector { Shadow, On, Off };
inline bool parseDetector(const std::string& text, Detector& out) {
    std::string s;
    for (char c : text)
        if (c != ' ' && c != '\t') s += static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    if (s == "shadow") out = Detector::Shadow;
    else if (s == "on") out = Detector::On;
    else if (s == "off") out = Detector::Off;
    else return false;
    return true;
}
inline const char* detectorName(Detector d) { return d == Detector::On ? "on" : d == Detector::Off ? "off" : "shadow"; }

// What the story gate sees: the detector's answer only in On mode.
inline Story gateStory(Detector d, Story detected) { return d == Detector::On ? detected : Story::Unknown; }

// Does the story gate lock Hitchrail? In order:
//   1. The Debug-only "Ignore story gate" (only honoured when DebugMenu=1) never locks.
//   2. An untested RDR2.exe version never locks: the global indices may have moved, and a player on another version must not be locked
//      out for good. The story gate is skipped entirely (the caller logs one WARN).
//   3. Off never locks.
//   4. Shadow keeps the old rule (locked) so a test build changes nothing.
//   5. On locks unless the detector says Open (Closed and Unknown both lock).
inline bool gateLocked(Detector d, bool versionOk, Story detected, bool ignore) {
    if (ignore) return false;
    if (!versionOk) return false;
    switch (d) {
        case Detector::Off: return false;
        case Detector::Shadow: return true;
        case Detector::On: return detected != Story::Open;
    }
    return true;
}

inline const char* storyName(Story s) { return s == Story::Closed ? "closed" : s == Story::Open ? "open" : "unknown"; }
inline const char* storyLockedText() { return "Stables aren't open yet"; }

}  // namespace hr::rotation
