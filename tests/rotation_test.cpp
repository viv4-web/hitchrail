// Host-side test of the rotation rules. Build and run:
//   g++ -std=c++20 -Isrc tests/rotation_test.cpp -o /tmp/rotation_test && /tmp/rotation_test

#include "Rotation.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace hr;
using namespace hr::rotation;

static int g_failed = 0;
#define CHECK(cond)                                             \
    do {                                                        \
        if (!(cond)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

static Facts former() {  // the horse the player just took the saddle off
    Facts f;
    f.handle = 455938; f.saddle = 526338; f.temp = 455938;
    f.exists = true; f.alive = true; f.components = 12;
    return f;
}

static void ownership() {
    CHECK(check(former()) == Verdict::Ok);
    { Facts f = former(); f.saddle = f.handle; f.temp = 0; CHECK(check(f) == Verdict::Saddled); }                // the saddled owned horse
    { Facts f = former(); f.saddle = f.handle; f.temp = f.handle; CHECK(check(f) == Verdict::Saddled); }          // saddle wins even if both match
    { Facts f = former(); f.handle = 999; CHECK(check(f) == Verdict::NotFormer); }                               // a random NPC horse
    { Facts f = former(); f.temp = 0; CHECK(check(f) == Verdict::NotFormer); }                                   // no temp horse
    { Facts f = former(); f.handle = 0; f.temp = 0; CHECK(check(f) == Verdict::NotFormer); }
    { Facts f = former(); f.exists = false; CHECK(check(f) == Verdict::NotReady); }
    { Facts f = former(); f.alive = false; CHECK(check(f) == Verdict::NotReady); }
    { Facts f = former(); f.components = 0; CHECK(check(f) == Verdict::NotReady); }                              // 0 for a moment while the saddle moves
    CHECK(std::string(refusalText(Verdict::Saddled)) == "Move your saddle to another horse first.");
    CHECK(std::string(refusalText(Verdict::NotFormer)) == "Only the horse you just took your saddle off can be stored.");
    // A stolen horse that was mounted briefly: saddle 0, temp = it. It passes the test (it IS the temp horse), but the
    // auto-store never watches it because it was never the saddle horse (see autoStore()).
    { Facts f = former(); f.saddle = 0; CHECK(check(f) == Verdict::Ok); }
}

static void tack() {
    CHECK(isTackCategory(0xEFB31921) && isTackCategory(0xBAA7E618) && isTackCategory(0x17CEB41A) && isTackCategory(0x80451C25));
    CHECK(!isTackCategory(0) && !isTackCategory(0x12345678));
    // The log1 horse: six non-empty components, five of them (0xC76C46D9 twice) saddle and tack.
    const std::vector<std::pair<unsigned, unsigned>> comps = {{0x18BB6B30, 0xEFB31921}, {0xC76C46D9, 0xBAA7E618}, {0xC76C46D9, 0xBAA7E618},
                                                              {0x41D52CD8, 0x17CEB41A}, {0xC019F804, 0x80451C25}, {0xCFEDE17C, 0x11111111}, {0, 0}};
    const std::vector<std::string> out = nonTack(comps);
    CHECK(out.size() == 1 && out[0] == "0xCFEDE17C");
    // A component with an unknown hash but a tack category is dropped too.
    CHECK(nonTack({{0xABCDEF01, 0xEFB31921}}).empty());

    // Fingerprint ignores tack and outfit-free: order, case and tack do not matter; model, gender and the other parts do.
    const std::vector<std::string> bare = {"0xCFEDE17C", "0xAAAA0001"};
    const std::vector<std::string> saddled = {"0x18bb6b30", "0xC76C46D9", "0xcfede17c", "0x41D52CD8", "0xAAAA0001", "0xC76C46D9", "0xC019F804"};
    const std::string f = fingerprint("0x2FD9844A", true, bare);
    CHECK(f == "0x2FD9844A|M|0xAAAA0001,0xCFEDE17C");
    CHECK(f == fingerprint("0x2fd9844a", true, saddled));
    CHECK(f != fingerprint("0xC8DA3400", true, bare));
    CHECK(f != fingerprint("0x2FD9844A", false, bare));
    CHECK(f != fingerprint("0x2FD9844A", true, {"0xCFEDE17C"}));
    CHECK(f != fingerprint("0x2FD9844A", true, {"0xCFEDE17C", "0xAAAA0002"}));
    CHECK(fingerprint("0x2FD9844A", true, {}) == "0x2FD9844A|M|");
    CHECK(nonTackText(saddled).size() == 2);
}

static void outState() {
    OutTracker t;
    t.handle = 100;
    CHECK(outStep(t, 5, true) == OutAction::Keep);          // exists, not saddled
    CHECK(outStep(t, 5, false) == OutAction::Keep);         // missing once: debounce
    CHECK(outStep(t, 5, true) == OutAction::Keep && t.misses == 0);  // back, counter reset
    CHECK(outStep(t, 5, false) == OutAction::Keep);
    CHECK(outStep(t, 5, false) == OutAction::BackToStored); // missing twice in a row
    CHECK(outStep(t, 100, true) == OutAction::DropRecord);  // became the saddle horse: the game owns it
    OutTracker u;
    u.handle = 100;
    CHECK(outStep(u, 100, false) == OutAction::DropRecord); // saddle wins over "missing"
    CHECK(outStep(u, 0, true) == OutAction::Keep);          // saddle 0 while the saddle moves: keep
    CHECK(outRecordIsOrphan(false) && !outRecordIsOrphan(true));  // a loaded "out" record has no horse: back to stored
}

static void autoStore() {
    AutoState s;
    autoOnSaddle(s, 0);
    autoOnSaddle(s, 100);                       // first saddle horse seen: no candidate
    CHECK(s.candidate == 0);
    CHECK(autoStep(s, 1000, true, true, Verdict::Ok, 80.0f) == AutoAction::None);  // no candidate, nothing happens
    autoOnSaddle(s, 100);
    CHECK(s.candidate == 0);
    autoOnSaddle(s, 0);                         // saddle 0 for a moment
    autoOnSaddle(s, 200);                       // the saddle moved from 100 to 200
    CHECK(s.candidate == 100 && s.lastSaddle == 200);
    // Not yet the temp horse / no components: wait, nothing announced.
    CHECK(autoStep(s, 2000, true, true, Verdict::NotFormer, 5.0f) == AutoAction::None);
    CHECK(autoStep(s, 3000, true, true, Verdict::NotReady, 5.0f) == AutoAction::None);
    // Passes: announce once, then store only beyond 50 m.
    CHECK(autoStep(s, 4000, true, true, Verdict::Ok, 5.0f) == AutoAction::Announce);
    CHECK(autoStep(s, 4100, true, true, Verdict::Ok, 5.0f) == AutoAction::None);
    CHECK(autoStep(s, 4200, true, true, Verdict::Ok, 50.0f) == AutoAction::None);   // exactly 50 m is not "more than"
    CHECK(autoStep(s, 4300, true, true, Verdict::Ok, 50.5f) == AutoAction::Store);
    // The candidate vanished: forget it.
    CHECK(autoStep(s, 4400, true, false, Verdict::NotReady, 70.0f) == AutoAction::Forget && s.candidate == 0);

    // The saddle goes back to the first horse: now the second one is the former saddle horse.
    AutoState a;
    autoOnSaddle(a, 1);
    autoOnSaddle(a, 2);
    CHECK(a.candidate == 1);
    autoOnSaddle(a, 1);
    CHECK(a.candidate == 2 && a.lastSaddle == 1);

    // Turned off (Settings, Debug gate or story gate): forget, never announce or store.
    AutoState b;
    autoOnSaddle(b, 1);
    autoOnSaddle(b, 2);
    CHECK(autoStep(b, 10, false, true, Verdict::Ok, 90.0f) == AutoAction::Forget && b.candidate == 0);

    // Saddled again by the check: forget.
    AutoState c;
    autoOnSaddle(c, 1);
    autoOnSaddle(c, 2);
    CHECK(autoStep(c, 10, true, true, Verdict::Saddled, 90.0f) == AutoAction::Forget);

    // Never passes the test: given up after kAutoGiveUpMs.
    AutoState d;
    autoOnSaddle(d, 1);
    autoOnSaddle(d, 2);
    CHECK(autoStep(d, 1000, true, true, Verdict::NotFormer, 90.0f) == AutoAction::None);
    CHECK(autoStep(d, 1000 + kAutoGiveUpMs, true, true, Verdict::NotFormer, 90.0f) == AutoAction::None);
    CHECK(autoStep(d, 1001 + kAutoGiveUpMs, true, true, Verdict::NotFormer, 90.0f) == AutoAction::Forget);

    // A stolen horse that was never the saddle horse is never a candidate: the saddle never left a horse for it.
    AutoState e;
    autoOnSaddle(e, 7);
    autoOnSaddle(e, 7);
    CHECK(e.candidate == 0);
}

static void recreated() {
    const Match ex = Match::Exact, mp = Match::ModelPosition;
    CHECK(removeRecreatedTemp(ex, false, false, false, Verdict::Ok));
    CHECK(removeRecreatedTemp(mp, false, false, false, Verdict::Ok));
    CHECK(!removeRecreatedTemp(Match::None, false, false, false, Verdict::Ok));
    CHECK(!removeRecreatedTemp(Match::TooFar, false, false, false, Verdict::Ok));
    CHECK(!removeRecreatedTemp(Match::LookDiffers, false, false, false, Verdict::Ok));
    CHECK(!removeRecreatedTemp(ex, true, false, false, Verdict::Ok));    // a horse we took out
    CHECK(!removeRecreatedTemp(ex, false, true, false, Verdict::Ok));    // was the player's saddle horse this session
    CHECK(!removeRecreatedTemp(mp, false, false, true, Verdict::Ok));    // somebody is riding it
    CHECK(!removeRecreatedTemp(ex, false, false, false, Verdict::NotFormer));
    CHECK(!removeRecreatedTemp(ex, false, false, false, Verdict::Saddled));
    const std::string mare = "0xC8DA3400|F|0xCFEDE17C", clone = "0xC8DA3400|M|0xCFEDE17C";
    CHECK(recreatedMatch("0xC8DA3400", mare, "0xc8da3400", mare, 3.0f) == Match::Exact);
    CHECK(recreatedMatch("0xC8DA3400", clone, "0xC8DA3400", mare, 3.0f) == Match::ModelPosition);  // the rot3 case: 0.9 m from the unsaddled spot
    CHECK(recreatedMatch("0xC8DA3400", clone, "0xC8DA3400", mare, 50.0f) == Match::ModelPosition);  // the edge is inside
    CHECK(recreatedMatch("0xC8DA3400", clone, "0xC8DA3400", mare, 50.1f) == Match::TooFar);
    CHECK(recreatedMatch("0xC8DA3400", mare, "0xC8DA3400", mare, 400.0f) == Match::TooFar);        // same look, far away: another horse
    CHECK(recreatedMatch("0xC8DA3400", mare, "0xC8DA3400", mare, -1.0f) == Match::Exact);          // old record, same look
    CHECK(recreatedMatch("0xC8DA3400", clone, "0xC8DA3400", mare, -1.0f) == Match::LookDiffers);   // old record, look differs: left alone
    CHECK(recreatedMatch("0xC8DA3400", mare, "0x3F8A66B8", mare, 1.0f) == Match::None);
    CHECK(std::string(matchName(Match::TooFar)) == "skipped (too far)");
}

static void storeWindow() {
    CHECK(!inEdgeWindow(50000, 0));          // no mission edge this session
    CHECK(inEdgeWindow(50000, 45000));       // 5 s after an edge
    CHECK(inEdgeWindow(50000, 40001));
    CHECK(!inEdgeWindow(50000, 40000));      // exactly 10 s: over
    CHECK(!inEdgeWindow(50000, 20000));
    CHECK(playerTransfer(true, 1.0f, true, 1.5f));    // the rot3 stable transfer: both horses beside the player
    CHECK(playerTransfer(true, 10.0f, true, 10.0f));
    CHECK(!playerTransfer(true, 10.5f, true, 1.0f));
    CHECK(!playerTransfer(false, 0.0f, true, 1.0f));  // the old horse is gone (a load)
    CHECK(!playerTransfer(true, 1.0f, false, 0.0f));
}

static void storeNotice() {
    CHECK(storeEnd(true, true) == StoreEnd::Stored);
    CHECK(storeEnd(true, false) == StoreEnd::HorseStays);   // record saved, horse still standing: no "stored" notice
    CHECK(storeEnd(false, true) == StoreEnd::NoRecord);     // horse gone but no record is the one case that must never be reached
    CHECK(storeEnd(false, false) == StoreEnd::NoRecord);    // no record: the horse is not even deleted
    CHECK(std::string(storeEndFailure(StoreEnd::Stored)).empty());
    CHECK(!std::string(storeEndFailure(StoreEnd::NoRecord)).empty());
    CHECK(!std::string(storeEndFailure(StoreEnd::HorseStays)).empty());
}

static void storeTarget() {
    // Both near: the temp (former) horse is the target, not the saddled one.
    CHECK(pickTarget(true, true) == TargetKind::Temp);
    CHECK(pickTarget(true, false) == TargetKind::Temp);
    CHECK(pickTarget(false, true) == TargetKind::Saddle);
    CHECK(pickTarget(false, false) == TargetKind::None);
    // A never-saddled horse that is not the temp horse (a stolen horse 2): not near as temp or saddle, so no target, and the refusal is
    // the "former horse" text. Even handed to check() directly it is NotFormer.
    CHECK(std::string(refusalText(Verdict::NotFormer)) == "Only the horse you just took your saddle off can be stored.");
    Facts stolen;
    stolen.handle = 3389186; stolen.saddle = 2678274; stolen.temp = 2681346; stolen.exists = true; stolen.alive = true; stolen.components = 9;
    CHECK(check(stolen) == Verdict::NotFormer);
    // A bonded, never-saddled horse that the game made the temp horse (stolen horse 1) is allowed, as before.
    Facts bonded = stolen;
    bonded.handle = 2681346;
    CHECK(check(bonded) == Verdict::Ok);
    // The saddled horse is refused with the saddle text.
    Facts saddled = stolen;
    saddled.handle = 2678274;
    CHECK(check(saddled) == Verdict::Saddled);
    CHECK(std::string(refusalText(Verdict::Saddled)) == "Move your saddle to another horse first.");
}

static void gates() {
    CHECK(std::string(storyLockedText()) == "Stables aren't open yet");
    // gateLocked(detector, versionOk, detected, ignore)
    // On: only Open unlocks; Closed and Unknown lock.
    CHECK(!gateLocked(Detector::On, true, Story::Open, false));
    CHECK(gateLocked(Detector::On, true, Story::Closed, false));
    CHECK(gateLocked(Detector::On, true, Story::Unknown, false));
    // The Debug override beats everything.
    CHECK(!gateLocked(Detector::On, true, Story::Closed, true));
    CHECK(!gateLocked(Detector::Shadow, true, Story::Closed, true));
    // An untested game version never locks, in every mode and whatever the detector says.
    for (Detector d : {Detector::On, Detector::Shadow, Detector::Off})
        for (Story s : {Story::Open, Story::Closed, Story::Unknown}) CHECK(!gateLocked(d, false, s, false));
    // Off never locks. Shadow keeps the old rule: locked.
    CHECK(!gateLocked(Detector::Off, true, Story::Closed, false));
    CHECK(gateLocked(Detector::Shadow, true, Story::Open, false));
}

static void detector() {
    auto F = [](bool ok, unsigned long long v) { FlagRead f; f.ok = ok; f.value = v; return f; };
    // The rule: Open = 249 == 1 and 35740 >= 1; Closed = both 0; anything else Unknown.
    CHECK(storyFromFlags(F(true, 1), F(true, 1)) == Story::Open);
    CHECK(storyFromFlags(F(true, 1), F(true, 2)) == Story::Open);          // rot8 log: the 24 Feb 1899 save read 249=1, 35740=2
    CHECK(storyFromFlags(F(true, 1), F(true, 0x7FFFFFFFull)) == Story::Open);
    CHECK(storyFromFlags(F(true, 0), F(true, 0)) == Story::Closed);
    CHECK(storyFromFlags(F(true, 1), F(true, 0)) == Story::Unknown);
    CHECK(storyFromFlags(F(true, 0), F(true, 1)) == Story::Unknown);
    CHECK(storyFromFlags(F(true, 0), F(true, 2)) == Story::Unknown);
    CHECK(storyFromFlags(F(true, 2), F(true, 1)) == Story::Unknown);       // 249 is exactly 0 or 1
    CHECK(storyFromFlags(F(true, 1), F(true, 0xFFFFFFFFull)) == Story::Unknown);   // negative int32: not a counter
    CHECK(storyFromFlags(F(true, 0), F(true, 0x100000000ull)) == Story::Unknown);
    CHECK(storyFromFlags(F(false, 1), F(true, 1)) == Story::Unknown);      // unreadable
    CHECK(storyFromFlags(F(true, 1), F(false, 0)) == Story::Unknown);
    Detector d = Detector::Off;
    CHECK(parseDetector("Shadow", d) && d == Detector::Shadow);
    CHECK(parseDetector(" ON ", d) && d == Detector::On);
    CHECK(parseDetector("off", d) && d == Detector::Off);
    d = Detector::On;
    CHECK(!parseDetector("1", d) && d == Detector::On);                    // bad text leaves the caller's default
    CHECK(!parseDetector("", d));
    // The gate only sees the detector's answer in On mode.
    CHECK(gateStory(Detector::Shadow, Story::Open) == Story::Unknown);
    CHECK(gateStory(Detector::Off, Story::Open) == Story::Unknown);
    CHECK(gateStory(Detector::On, Story::Open) == Story::Open);
}

int main() {
    ownership();
    tack();
    outState();
    autoStore();
    recreated();
    storeWindow();
    storeNotice();
    storeTarget();
    gates();
    detector();
    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("rotation_test: ok\n");
    return 0;
}
