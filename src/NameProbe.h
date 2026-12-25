#pragma once
// 1.1.0-exp1 experiment: find out how the game keeps a horse's name and sex, WITHOUT writing anything into the game's own data.
//
// What it does (every line it writes starts with "probe:" in Hitchrail.log, Info level):
//   logState(horse, when)     read-only snapshot of one horse: sex (IS_PED_MALE and the face feature), name readers, cores, health, dirt,
//                             attributes (points, rank, base rank, bonus rank), body morphs. Called at store, at take out, after saddling.
//   probeNearby()             the same for every horse within 15 m plus the player's saddle / temp / mount horse (Debug menu: "Probe horses").
//   setLockOnName()           Debug menu: set the lock-on text of the TEST horse only and read it back.
//   testGender(male)          Debug menu: set the sex face feature of the TEST horse only, update the variation, read back at once and later.
//   startKeyboard()           Debug menu: open the game's on-screen keyboard and log what it returns.
//
// The TEST horse is a horse Hitchrail took out of the stable that nobody has saddled yet (StableOps::testHorse). Nothing here ever
// touches script globals, the stable slots, the player's own horse, or any record in the stable file.

#include <string>

namespace hr::NameProbe {

void logState(int horse, const char* when);

void probeNearby();

// Each returns the one-line notice for the menu.
std::string setLockOnName();
std::string testGender(bool male);
std::string startKeyboard();

bool keyboardActive();

// The game keyboard for a purpose ("rename", "test"): opens it; false if one is already open. The result is taken by purpose.
bool openKeyboard(const std::string& purpose, const std::string& title, const std::string& defaultText, int maxChars);
// True once when a keyboard of this purpose has finished: text is what was typed, ok false when cancelled.
bool takeKeyboardResult(const std::string& purpose, std::string& text, bool& ok);

// The name the game itself holds for this horse (GET_TARGET_CHARACTER_NAME_SCRIPT_OVERRIDE_RAW_STRING); "" when none.
std::string readGameName(int horse);

// exp2 honour hunt (DebugMenu only): the ownership state of a horse as one log line, and a watch that logs every time the player mounts
// or dismounts. markHonour() is the Debug menu item to press when the honour loss pops up.
void logOwnership(int horse, const char* when);
void markHonour();

// A notice for the menu (keyboard result, cancelled, ...), one per call; false when none is waiting.
bool takeNotice(std::string& text);

// Every frame (cheap when nothing is running): the keyboard poll and the delayed read-backs.
void tick();

// The script thread restarted (a save load): drop anything pending and close the keyboard if it is open.
void onScriptStart();

}  // namespace hr::NameProbe
