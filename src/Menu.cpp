#include "Menu.h"

#include "Config.h"
#include "Context.h"
#include "HorseInfo.h"
#include "HorseLog.h"
#include "HorseKeeper.h"
#include "HorseRestore.h"
#include "NameMemory.h"
#include "NameProbe.h"
#include "Layout.h"
#include "MenuScene.h"
#include "TextMarkup.h"
#include "Limits.h"
#include "Profile.h"
#include "Rotation.h"
#include "StoryGate.h"
#include "GlobalsDump.h"
#include "Log.h"
#include "ScriptHook.h"
#include "StableOps.h"
#include "Storage.h"
#include "UiPrompt.h"
#include "natives/natives.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace hr::Menu {

namespace {

// Frontend control hashes (keyboard / controller). Source: femga/rdr3_discoveries, Controls/README.md,
// commit 477aaaccadb7f0c042286611d9939009636cff12.
constexpr Hash kUp = 0x6319DB71;      // INPUT_FRONTEND_UP      Arrow Up    / D-pad up
constexpr Hash kDown = 0x05CA7C52;    // INPUT_FRONTEND_DOWN    Arrow Down  / D-pad down
constexpr Hash kAccept = 0xC7B5340A;  // INPUT_FRONTEND_ACCEPT  Enter       / A
constexpr Hash kCancel = 0x156F7119;  // INPUT_FRONTEND_CANCEL  Backspace   / B (the table also lists Esc)
constexpr Hash kLeft = 0xA65EBAB4;    // INPUT_FRONTEND_LEFT    Arrow Left  / D-pad left
constexpr Hash kRight = 0xDEB34313;   // INPUT_FRONTEND_RIGHT   Arrow Right / D-pad right
constexpr Hash kPauseAlt = 0x4A903C11;  // INPUT_FRONTEND_PAUSE_ALTERNATE  Esc

enum Item { StoreHorse, StoredHorses, Locked, Settings, LogHorses, LogStory, DumpGlobals, ProbeHorses, TestLockOn, TestKeyboard, TestFemale, TestMale, MarkHonour, ClearHorses, Close };
constexpr int ItemCount = 15;

// F7 opens this menu anywhere (rot5). The menu is "settings only" when the stable flow is not available (not at a stable, mounted,
// mission, story gate closed): then only Settings, the Debug tools and Close are shown, and the Locked row says why.
bool g_settingsOnly = false;

// Hidden rows: the two horse items while the story gate is closed or the menu is settings only (Locked takes their place when
// the gate is closed), and the Debug items (Log nearby horses, Log story state, Dump script globals, Clear stored horses) unless
// DebugMenu=1 is set in Hitchrail.ini.
bool itemVisible(int item) {
    const bool locked = StoryGate::locked();
    switch (item) {
        case StoreHorse:
        case StoredHorses: return !locked && !g_settingsOnly;
        case Locked: return locked;
        case LogHorses:
        case LogStory:
        case DumpGlobals:
        case ProbeHorses:
        case TestLockOn:
        case TestKeyboard:
        case TestFemale:
        case TestMale:
        case MarkHonour:
        case ClearHorses: return config().debugMenu;
        default: return true;
    }
}
int rowCount() {
    int n = 0;
    for (int i = 0; i < ItemCount; ++i) n += itemVisible(i) ? 1 : 0;
    return n;
}
int itemAtRow(int row) {
    for (int i = 0, r = 0; i < ItemCount; ++i)
        if (itemVisible(i) && r++ == row) return i;
    return Close;
}

// Settings submenu rows.
enum Setting { SetProfile, SetRadius, SetMaxHorses, SetMenuKey, SetPrompt, SetAutoStore, SetLogLevel, SetIgnoreGate };
constexpr int SettingCount = 8;
Config g_edit;  // working copy while the Settings screen is open
// "Ignore story gate" is a Debug-only row: shown only with DebugMenu=1 in the ini.
bool settingVisible(int s) { return s != SetIgnoreGate || config().debugMenu; }
int settingRows() {
    int n = 0;
    for (int i = 0; i < SettingCount; ++i) n += settingVisible(i) ? 1 : 0;
    return n;
}
int settingAtRow(int row) {
    for (int i = 0, r = 0; i < SettingCount; ++i)
        if (settingVisible(i) && r++ == row) return i;
    return SetProfile;
}

// Profile row: the existing profiles (slugs) and, if there is room, "New profile..." as the last choice.
std::vector<std::string> g_profList;
int g_profIdx = 0;  // == g_profList.size() means "New profile..."
bool profileCanCreate() { return static_cast<int>(g_profList.size()) < limits::kMaxProfiles; }
int profileChoices() { return static_cast<int>(g_profList.size()) + (profileCanCreate() ? 1 : 0); }
bool profileIsNew() { return g_profIdx >= static_cast<int>(g_profList.size()); }
enum class Screen { Main, Settings, Stored, Detail, Confirm };
enum class ConfirmKind { Clear };
Screen g_screenId = Screen::Main;
int g_settingSel = 0;
int g_storedSel = 0, g_detailSel = 0, g_confirmSel = 0;
std::string g_curId;                    // the stored horse the Detail / Confirm screens are about
ConfirmKind g_confirmKind = ConfirmKind::Clear;

bool g_open = false;
int g_selected = 0;
bool g_prevKey = false;
bool g_prevEsc = false;
bool g_broken = false;
std::string g_notice;
ULONGLONG g_noticeUntil = 0;

// Text handed to the game must outlive the call, so keep the last few strings in a ring.
const char* keep(const std::string& s) {
    static std::string ring[64];
    static unsigned next = 0;
    ring[next % 64] = s;
    return ring[next++ % 64].c_str();
}

// MISC::VAR_STRING(10, "LITERAL_STRING", text): the way scripts turn plain text into a game string.
// Called by hand because the generated wrapper does not model its variable argument list.
const char* varString(const std::string& text) {
    sh::nativeInit(0xFA925AC00EB830B9ull);
    sh::nativePush64(sh::arg<int>(10));
    sh::nativePush64(sh::arg<const char*>("LITERAL_STRING"));
    sh::nativePush64(sh::arg<const char*>(keep(text)));
    return sh::ret<const char*>(sh::nativeCall());
}

// ---- Drawing -------------------------------------------------------------------------------------------
// Everything is laid out in design pixels (1080 high, see Layout.h) and drawn with the game's own textures
// where they load, with plain rectangles as the fallback (also when PlainMenu=1).

layout::Screen g_screen;

// GET_SCREEN_RESOLUTION reported 1280x720 on a 2560x1440 game (M1.1 test), so it is not trusted: the layout
// aspect comes from the game window's client rect, and both are logged. Layout uses 0..1 fractions, so only the
// aspect ratio matters.
HWND findGameWindow() {
    struct Ctx { DWORD pid; HWND best; long area; } ctx{GetCurrentProcessId(), nullptr, 0};
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        Ctx* c = reinterpret_cast<Ctx*>(lp);
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (pid != c->pid || !IsWindowVisible(h)) return TRUE;
        RECT r;
        if (!GetClientRect(h, &r)) return TRUE;
        const long area = (r.right - r.left) * (r.bottom - r.top);
        if (area > c->area) { c->area = area; c->best = h; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.best;
}

void refreshScreen() {
    static ULONGLONG lastCheck = 0;
    const ULONGLONG now = GetTickCount64();
    if (lastCheck != 0 && now - lastCheck < 1000) return;
    lastCheck = now;
    int nw = 0, nh = 0;
    GRAPHICS::GET_SCREEN_RESOLUTION(&nw, &nh);
    int ww = 0, wh = 0;
    if (HWND hwnd = findGameWindow()) {
        RECT r;
        if (GetClientRect(hwnd, &r)) { ww = r.right - r.left; wh = r.bottom - r.top; }
    }
    const layout::Screen next = (ww > 0 && wh > 0) ? layout::Screen{ww, wh} : (nw > 0 && nh > 0) ? layout::Screen{nw, nh} : g_screen;
    static int ln = -1, lnh = -1, lw = -1, lh = -1;
    if (nw != ln || nh != lnh || ww != lw || wh != lh) {
        ln = nw; lnh = nh; lw = ww; lh = wh;
        HR_INFO("Menu: screen native %dx%d, game window %dx%d; layout uses %dx%d (aspect %.3f)", nw, nh, ww, wh, next.w, next.h, next.aspect());
    }
    g_screen = next;
}

void drawRect(float cx, float cy, float w, float h, int r, int g, int b, int a) {
    GRAPHICS::DRAW_RECT(cx, cy, w, h, r, g, b, a, false, false);
}

void rectPx(float l, float t, float w, float h, int r, int g, int b, int a) {
    const layout::Rect q = layout::fromPx(g_screen, l, t, w, h);
    drawRect(q.cx, q.cy, q.w, q.h, r, g, b, a);
}

// Texture dictionaries the menu uses. Each is requested while the menu is open and released on close.
struct Dict {
    const char* name;
    enum State { Idle, Loading, Loaded, Failed } state = Idle;
    ULONGLONG since = 0;
};
Dict g_dicts[] = {{"generic_textures"}, {"menu_textures"}};
enum DictId { Generic, MenuTex };

void dictsUpdate() {
    if (config().plainMenu) return;
    for (Dict& d : g_dicts) {
        if (d.state == Dict::Failed || d.state == Dict::Loaded) continue;
        if (d.state == Dict::Idle) {
            d.state = Dict::Loading;
            d.since = GetTickCount64();
        }
        if (TXD::HAS_STREAMED_TEXTURE_DICT_LOADED(d.name)) {
            d.state = Dict::Loaded;
            HR_INFO("Menu: texture dictionary '%s' loaded", d.name);
        } else if (GetTickCount64() - d.since > 3000) {
            d.state = Dict::Failed;
            HR_WARN("Menu: texture dictionary '%s' did not load in 3 s, using plain rectangles for it", d.name);
        } else {
            TXD::REQUEST_STREAMED_TEXTURE_DICT(d.name, false);
        }
    }
}

void dictsRelease() {
    for (Dict& d : g_dicts) {
        if (d.state == Dict::Loaded || d.state == Dict::Loading) TXD::SET_STREAMED_TEXTURE_DICT_AS_NO_LONGER_NEEDED(d.name);
        d.state = Dict::Idle;
    }
}

bool dictReady(DictId id) { return g_dicts[id].state == Dict::Loaded; }

// Draw a game texture over a design-pixel rectangle; returns false (nothing drawn) if its dictionary is not loaded.
bool spritePx(DictId id, const char* tex, float l, float t, float w, float h, int r, int g, int b, int a) {
    if (!dictReady(id)) return false;
    const layout::Rect q = layout::fromPx(g_screen, l, t, w, h);
    GRAPHICS::DRAW_SPRITE(g_dicts[id].name, tex, q.cx, q.cy, q.w, q.h, 0.0f, r, g, b, a, false);
    return true;
}

// Text sent to the game is plain by default (no markup); font tags only when a non-empty Font* face is set in
// the INI (unverified experiment, see TextMarkup.h and docs/NATIVES.md).
std::string fonted(const std::string& text, const std::string& face) { return markup::apply(text, face, config().plainMenu); }

// Text goes through the path the game's own scripts use, which parses RDR2 text markup (font tags):
//   SET_TEXT_SCALE, _SET_TEXT_COLOR, VAR_STRING(10, "LITERAL_STRING", text), _DISPLAY_TEXT(text, x, y).
// The earlier UIDEBUG::_BG_* path printed the tags literally. SET_TEXT_SCALE (0x4170B650590B3B00) is not in the
// pinned native DB commit, so it is called by hand; hash from the RDR2Mods native DB and scripthookrdr2dotnet.
void setTextScale(float scale) {
    sh::nativeInit(0x4170B650590B3B00ull);
    sh::nativePush64(sh::arg<float>(scale));
    sh::nativePush64(sh::arg<float>(scale));
    sh::nativeCall();
}

void drawText(const std::string& text, float xPx, float yPx, float scale, int r, int g, int b, int a, const std::string& face = "") {
    setTextScale(scale);
    HUD::_SET_TEXT_COLOR(r, g, b, a);
    HUD::_DISPLAY_TEXT(varString(fonted(text, face)), layout::fx(g_screen, xPx), layout::fy(yPx));
}

bool gameHasFocus() {
    DWORD pid = 0;
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

void notice(const std::string& text) {
    g_notice = text;
    g_noticeUntil = GetTickCount64() + 3000;
    HR_INFO("Menu notice: %s", text.c_str());
}

void closeMenu(const char* why) {
    if (!g_open) return;
    g_open = false;
    g_settingsOnly = false;
    g_screenId = Screen::Main;
    dictsRelease();
    HR_INFO("Menu closed (%s)", why);
}

std::string itemLabel(int item) {
    switch (item) {
        case StoreHorse: return "Store at Hitchrail";
        case StoredHorses: return "Stored horses (" + std::to_string(Storage::count()) + " of " + std::to_string(config().maxHorses) + ")";
        case Locked: return rotation::storyLockedText();
        case Settings: return "Settings";
        case LogHorses: return "Log nearby horses";
        case LogStory: return "Log story state";
        case DumpGlobals: return "Dump script globals";
        case ProbeHorses: return "Probe horses (read only)";
        case TestLockOn: return "Test: set lock-on name";
        case TestKeyboard: return "Test: game keyboard";
        case TestFemale: return "Test: set sex female";
        case TestMale: return "Test: set sex male";
        case MarkHonour: return "Mark: honour just changed";
        case ClearHorses: return "Clear stored horses";
        case Close: return "Close";
    }
    return "";
}

void openConfirm(ConfirmKind kind) {
    g_confirmKind = kind;
    g_confirmSel = 0;  // "No" first, so a stray Enter never deletes anything
    g_screenId = Screen::Confirm;
}

// Store at Hitchrail, from the menu or the prompt: the horse the player just took the saddle off, within 15 m.
// Returns true when the store started (the horse then walks to the stablehand and fades).
bool storeAtHitchrail() {
    HR_INFO("Store requested (manual)");
    std::string why;
    if (!StableOps::gateAllows(why)) {
        notice(why);
        return false;
    }
    const StableOps::Target t = StableOps::findTarget();
    if (!t.ok) {
        notice(t.message);
        return false;
    }
    std::string msg;
    if (!StableOps::beginStore(t.horse, true, msg)) {
        notice(msg);
        return false;
    }
    return true;  // "<breed> stored at Hitchrail" is shown when the horse is gone
}

void activate(int item) {
    switch (item) {
        case StoreHorse:
            HR_INFO("Menu: Store at Hitchrail selected");
            if (storeAtHitchrail()) closeMenu("store");
            break;
        case Locked:
            notice(rotation::storyLockedText());
            break;
        case Settings:
            g_edit = config();
            g_profList = Storage::listProfiles();
            g_profIdx = 0;
            for (size_t i = 0; i < g_profList.size(); ++i)
                if (g_profList[i] == profile::slug(config().profile)) g_profIdx = static_cast<int>(i);
            g_screenId = Screen::Settings;
            g_settingSel = 0;
            HR_INFO("Menu: Settings opened");
            break;
        case StoredHorses:
            if (Storage::count() == 0) {
                notice("No horses stored yet");
            } else {
                g_screenId = Screen::Stored;
                g_storedSel = 0;
                HR_INFO("Menu: Stored horses opened (%llu)", static_cast<unsigned long long>(Storage::count()));
            }
            break;
        case LogHorses:
            HorseLog::logNearby("menu item");
            notice("Horses written to Hitchrail.log");
            break;
        case LogStory:
            StoryGate::logCandidates("menu item");
            notice("Story state written to Hitchrail.log");
            break;
        case DumpGlobals: {
            HR_INFO("Menu: Dump script globals selected");
            if (GlobalsDump::start("menu")) notice("Dumping... 0%");
            else if (GlobalsDump::active()) notice("A dump is already running");
            break;
        }
        case ProbeHorses:
            NameProbe::probeNearby();
            notice("Horses probed, see Hitchrail.log (lines start probe:)");
            break;
        case TestLockOn:
            notice(NameProbe::setLockOnName());
            break;
        case TestFemale:
            notice(NameProbe::testGender(false));
            break;
        case TestMale:
            notice(NameProbe::testGender(true));
            break;
        case MarkHonour:
            NameProbe::markHonour();
            notice("Honour mark written to Hitchrail.log (lines start honour:)");
            break;
        case TestKeyboard: {
            const std::string msg = NameProbe::startKeyboard();
            if (NameProbe::keyboardActive()) closeMenu("keyboard test");  // the game keyboard takes over; the menu would fight it for the keys
            notice(msg);
            break;
        }
        case ClearHorses:
            if (Storage::count() == 0) notice("Nothing to clear");
            else openConfirm(ConfirmKind::Clear);
            break;
        case Close:
            closeMenu("Close selected");
            break;
    }
}

const char* itemDescription(int item) {
    switch (item) {
        case StoreHorse: return "Store the horse you just took your saddle off.";
        case StoredHorses: return "See your stored horses and take them out.";
        case Locked: return "The game's stables open later in the story.";
        case Settings: return "Change how Hitchrail works.";
        case LogHorses: return "Debug: write every horse getter within 15 m to Hitchrail.log.";
        case LogStory: return "Debug: write the story-progress candidate values to Hitchrail.log.";
        case DumpGlobals: return "Debug: write every non-zero script global to Hitchrail\\globals_*.txt (diff two saves).";
        case ProbeHorses: return "exp1: log sex, names, cores, health, dirt, attributes, morphs of horses within 15 m.";
        case TestLockOn: return "exp1: set the lock-on text of your taken-out, unsaddled horse; aim at it to read it.";
        case TestKeyboard: return "exp1: open the game's on-screen keyboard and log what it returns.";
        case TestFemale: return "exp1: sex female on your unsaddled taken-out horse. Do not saddle it after.";
        case TestMale: return "exp1: sex male on your unsaddled taken-out horse. Do not saddle it after.";
        case MarkHonour: return "exp2: press when the honour loss pops up; logs the horse state.";
        case ClearHorses: return "Debug: delete every stored horse of this profile.";
        case Close: return "Close this menu.";
    }
    return "";
}

bool itemEnabled(int) { return true; }

bool g_usingPad = false;

const char* kLevelNames[] = {"Error", "Warn", "Info", "Debug"};

std::string settingLabel(int s) {
    switch (s) {
        case SetProfile: return "Profile";
        case SetRadius: return "Radius";
        case SetMaxHorses: return "Max stored horses";
        case SetMenuKey: return "Menu key";
        case SetPrompt: return "Stablehand prompts";
        case SetAutoStore: return "Auto-store";
        case SetLogLevel: return "Log level";
        case SetIgnoreGate: return "Ignore story gate";
    }
    return "";
}

std::string settingValue(int s) {
    char b[32];
    switch (s) {
        case SetProfile:
            if (profileIsNew()) return "New profile...";
            return g_profList[g_profIdx] == profile::slug(config().profile) ? config().profile : profile::displayName(g_profList[g_profIdx]);
        case SetRadius: std::snprintf(b, sizeof b, "%.0f m", g_edit.stableRadius); return b;
        case SetMaxHorses: return std::to_string(g_edit.maxHorses);
        case SetMenuKey: return keyName(g_edit.menuKey);
        case SetPrompt: return g_edit.showPrompt ? "On" : "Off";
        case SetAutoStore: return g_edit.autoStore ? "On" : "Off";
        case SetIgnoreGate: return g_edit.ignoreStoryGate ? "On" : "Off";
        case SetLogLevel: return kLevelNames[static_cast<int>(g_edit.logLevel)];
    }
    return "";
}

const char* settingDescription(int s) {
    switch (s) {
        case SetProfile: return profileIsNew() ? "Start a fresh Hitchrail for a new playthrough." : "Which Hitchrail your horses are kept in.";
        case SetRadius: return "How close to the stablehand you must be.";
        case SetMaxHorses: return "How many horses Hitchrail keeps.";
        case SetMenuKey: return "Key that opens this menu.";
        case SetPrompt: return "Show the prompts at the stablehand.";
        case SetAutoStore: return "Store a horse you took your saddle off when you leave it.";
        case SetLogLevel: return "How much Hitchrail.log records.";
        case SetIgnoreGate: return "Debug: use Hitchrail before the stables open.";
    }
    return "";
}

// dir = -1 / +1 (left / right). Values step through the limits in Limits.h and wrap at the ends only for
// the choice lists; the numbers stop at their limits.
void changeSetting(int s, int dir) {
    switch (s) {
        case SetProfile:
            g_profIdx = (g_profIdx + dir + profileChoices()) % profileChoices();
            break;
        case SetRadius: {
            const float v = g_edit.stableRadius + dir * limits::kRadiusStep;
            if (v >= limits::kRadiusMin && v <= limits::kRadiusMax) g_edit.stableRadius = v;
            break;
        }
        case SetMaxHorses: {
            const int v = g_edit.maxHorses + dir * limits::kMaxHorsesStep;
            if (v >= limits::kMaxHorsesMin && v <= limits::kMaxHorsesMax) g_edit.maxHorses = v;
            break;
        }
        case SetMenuKey: {
            int idx = 0;
            for (int i = 0; i < limits::kMenuKeyCount; ++i)
                if (limits::kMenuKeys[i] == g_edit.menuKey) idx = i;
            idx = (idx + dir + limits::kMenuKeyCount) % limits::kMenuKeyCount;
            g_edit.menuKey = limits::kMenuKeys[idx];
            break;
        }
        case SetPrompt: g_edit.showPrompt = !g_edit.showPrompt; break;
        case SetAutoStore: g_edit.autoStore = !g_edit.autoStore; break;
        case SetIgnoreGate: g_edit.ignoreStoryGate = !g_edit.ignoreStoryGate; break;
        case SetLogLevel:
            g_edit.logLevel = static_cast<log::Level>((static_cast<int>(g_edit.logLevel) + dir + 4) % 4);
            break;
    }
}

// ---- Stored horses, Detail, Confirm ---------------------------------------------------------------------

constexpr int kDetailRows = 3;  // Take out, Rename, Back
std::string g_renameId;      // the record being renamed while the game keyboard is open

// Start taking a stored horse out and close the menu so the player sees it arrive.
void beginTakeOut(const std::string& id) {
    const storage::HorseRecord* r = Storage::find(id);
    if (!r) {
        notice("That horse is no longer stored");
        return;
    }
    const std::string name = r->name;
    std::string why;
    if (!HorseRestore::start(*r, why)) {
        notice(why);
        return;
    }
    closeMenu("take out");
    notice("Taking out " + name + "...");
}

void activateDetail(int row) {
    switch (row) {
        case 0:
            if (HorseRestore::busy()) notice("A horse is already being taken out");
            else beginTakeOut(g_curId);
            break;
        case 1: {
            const storage::HorseRecord* r = Storage::find(g_curId);
            if (!r) { notice("That horse is no longer stored"); break; }
            g_renameId = r->id;
            if (!NameProbe::openKeyboard("rename", "Name your horse", r->givenName, names::kMaxNameChars)) {
                g_renameId.clear();
                notice("The keyboard is already open");
            }
            break;
        }
        default: g_screenId = Screen::Stored; break;
    }
}

// The game keyboard finished: apply the new name (an empty or cancelled entry changes nothing).
void finishRename(const std::string& typed, bool ok) {
    const std::string id = g_renameId;
    g_renameId.clear();
    const storage::HorseRecord* r = Storage::find(id);
    const std::string name = names::clampName(typed);
    if (!ok || name.empty() || !r) {
        HR_INFO("Rename: no change (%s)", !r ? "the horse is gone" : !ok ? "cancelled" : "empty");
        return;
    }
    storage::HorseRecord next = *r;
    next.givenName = name;
    if (!Storage::upsert(next)) {
        notice("Could not save the name, see Hitchrail.log");
        return;
    }
    Storage::rememberName(names::lookFingerprint(next.model, next.assets), name);
    HR_INFO("Rename: '%s' is now \"%s\"%s", id.c_str(), name.c_str(), name != typed ? " (shortened or cleaned)" : "");
    if (StableOps::isOut(id)) {
        const int h = StableOps::outHandle(id);
        if (h != 0) HorseKeeper::setPromptName(h, name, "rename");
    }
    notice("Renamed to " + name);
}

void activateConfirm(int row) {
    if (row != 1) {
        g_screenId = Screen::Main;
        return;
    }
    const int n = StableOps::clearAll();
    notice(n < 0 ? std::string("A horse is being stored, try again in a moment") : std::to_string(n) + " stored horse(s) cleared");
    g_screenId = Screen::Main;
}

void saveSettings() {
    const bool keyChanged = g_edit.menuKey != config().menuKey;
    // Decide the profile name first (no files touched yet).
    const bool createNew = profileIsNew();
    if (createNew) {
        g_edit.profile = profile::nextName(g_profList);
    } else {
        const std::string& slug = g_profList[g_profIdx];
        g_edit.profile = slug == profile::slug(config().profile) ? config().profile : profile::displayName(slug);
    }
    const bool switching = profile::slug(g_edit.profile) != profile::slug(config().profile);
    if (switching && StableOps::busy()) {
        notice("A horse is being stored, try again in a moment");
        return;
    }

    // Write the INI first: if that fails nothing else changes, so the stable and the INI never disagree.
    if (!saveConfig(g_edit)) {
        HR_ERROR("Settings: could not write Hitchrail.ini; nothing was changed");
        notice("Could not save Hitchrail.ini, nothing changed");
        return;
    }
    setConfig(g_edit);
    log::setLevel(g_edit.logLevel);
    HR_INFO("Settings saved: MenuKey=%s StableRadius=%.0f MaxStoredHorses=%d ShowPrompt=%d AutoStore=%d IgnoreStoryGate=%d Profile='%s' LogLevel=%s", keyName(g_edit.menuKey).c_str(),
            g_edit.stableRadius, g_edit.maxHorses, g_edit.showPrompt ? 1 : 0, g_edit.autoStore ? 1 : 0, g_edit.ignoreStoryGate ? 1 : 0, g_edit.profile.c_str(),
            kLevelNames[static_cast<int>(g_edit.logLevel)]);

    std::string msg = keyChanged ? "Saved. Menu key is now " + keyName(g_edit.menuKey) : "Settings saved";
    if (switching) {
        // A new profile gets its (empty) file now; if that fails the first store creates it instead.
        if (createNew && !Storage::createProfile(g_edit.profile)) HR_WARN("Profile: could not pre-create the file for '%s'", g_edit.profile.c_str());
        const Storage::LoadResult r = Storage::switchProfile(g_edit.profile);
        msg = r.ok ? "Profile: " + g_edit.profile + " (" + std::to_string(r.count) + " horses)"
                   : "Profile " + g_edit.profile + " could not be read, see Hitchrail.log";
    }
    notice(msg);
    g_screenId = Screen::Main;
}

// Turn scene primitives into natives.
void render(const std::vector<scene::Prim>& prims) {
    const Config& cfg = config();
    for (const scene::Prim& p : prims) {
        switch (p.kind) {
            case scene::Kind::Rect:
                rectPx(p.l, p.t, p.w, p.h, p.r, p.g, p.b, p.a);
                break;
            case scene::Kind::Sprite: {
                const DictId id = std::strcmp(p.dict, "menu_textures") == 0 ? MenuTex : Generic;
                if (!spritePx(id, p.tex, p.l, p.t, p.w, p.h, p.r, p.g, p.b, p.a) && p.fa > 0) rectPx(p.l, p.t, p.w, p.h, p.fr, p.fg, p.fb, p.fa);
                break;
            }
            case scene::Kind::Text: {
                const std::string& face = p.role == scene::Role::Title ? cfg.fontTitle : p.role == scene::Role::Header ? cfg.fontHeader
                                        : p.role == scene::Role::Body ? cfg.fontBody : std::string();
                drawText(p.text, p.l, p.t, p.scale, p.r, p.g, p.b, p.a, face);
                break;
            }
        }
    }
}

std::vector<scene::Hint> hintsBackSelect() {
    return {{g_usingPad ? "B" : "Esc", "Back"}, {g_usingPad ? "A" : "Enter", "Select"}};
}

// The names shown in Stored horses: "<breed> - <coat>" from each record's model (old records too), the second horse with the same
// label reads "(2)", and so on. Index matches Storage::data().horses.
std::vector<std::string> storedLabels() {
    std::vector<std::string> raw;
    for (const storage::HorseRecord& r : Storage::data().horses) {
        unsigned mh = 0;
        raw.push_back(names::displayLabel(r.givenName, horse::parseHash(r.model, mh) ? horse::coatLabel(mh) : r.name));
    }
    return horse::uniqueLabels(raw);
}

void drawMenu() {
    refreshScreen();
    dictsUpdate();
    g_usingPad = !PAD::IS_USING_KEYBOARD_AND_MOUSE(0);
    scene::Model m;
    const auto& horses = Storage::data().horses;
    const storage::HorseRecord* cur = Storage::find(g_curId);
    const std::vector<std::string> labels = storedLabels();
    std::string curLabel;
    for (size_t i = 0; i < horses.size(); ++i)
        if (cur && horses[i].id == cur->id) curLabel = labels[i];
    switch (g_screenId) {
        case Screen::Settings:
            m.subtitle = "Settings";
            for (int r = 0; r < settingRows(); ++r) m.rows.push_back({settingLabel(settingAtRow(r)), settingValue(settingAtRow(r)), true});
            m.selected = g_settingSel;
            m.description = settingDescription(settingAtRow(g_settingSel));
            m.hints = {{g_usingPad ? "B" : "Esc", "Cancel"}, {g_usingPad ? "A" : "Enter", "Save"}, {g_usingPad ? "D-pad" : "Left/Right", "Change"}};
            break;
        case Screen::Stored: {
            const int n = static_cast<int>(horses.size());
            m.subtitle = "Stored horses " + std::to_string(n == 0 ? 0 : g_storedSel + 1) + " of " + std::to_string(n);
            const int first = scene::firstVisible(n, g_storedSel);
            for (int i = first; i < n && i < first + scene::kMaxRows; ++i)
                m.rows.push_back({labels[i], "", true, false, scene::kStoredRowScale});  // no date column: the description line has "stored <date>" / "out now"
            m.selected = g_storedSel - first;
            if (g_storedSel < n) {
                m.description = labels[g_storedSel] + (StableOps::isOut(horses[g_storedSel].id) ? ", out now" : ", stored " + horse::dateOnly(horses[g_storedSel].storedAt));
            }
            m.hints = hintsBackSelect();
            break;
        }
        case Screen::Detail:
            m.subtitle = cur ? curLabel : "Stored horse";
            m.rows = {{"Take out", "", true, false}, {"Rename", "", true, false}, {"Back", "", true, false}};
            m.selected = g_detailSel;
            m.description = g_detailSel == 0 ? (cur && StableOps::isOut(cur->id) ? "Already out. Saddle it, or it returns when it is gone." : "Bring " + (cur ? curLabel : std::string("it")) + " out next to the stablehand.")
                          : g_detailSel == 1 ? "Give it a name with the game keyboard (16 characters). Only Hitchrail shows it."
                          : (cur ? curLabel + ", stored " + horse::dateOnly(cur->storedAt) : std::string());
            m.hints = hintsBackSelect();
            break;
        case Screen::Confirm:
            m.subtitle = "Clear stored horses?";
            m.rows = {{"No, keep them", "", true, false}, {"Yes, clear them", "", true, false}};
            m.description = "Deletes every stored horse of this profile.";
            m.selected = g_confirmSel;
            m.hints = hintsBackSelect();
            break;
        default:
            m.subtitle = "Horses - " + config().profile + (StoryGate::ignored() ? " (story gate ignored)" : "");
            for (int r = 0; r < rowCount(); ++r) m.rows.push_back({itemLabel(itemAtRow(r)), "", itemEnabled(itemAtRow(r))});
            if (g_selected >= rowCount()) g_selected = 0;
            m.selected = g_selected;
            m.description = itemDescription(itemAtRow(g_selected));
            m.hints = hintsBackSelect();
            m.hints[0].label = "Close";
            break;
    }
    render(scene::build(m, g_screen));
}

void drawNotice() {
    if (GetTickCount64() >= g_noticeUntil) return;
    refreshScreen();
    render(scene::buildNotice(g_notice, g_screen));
}

std::string refusal(const Context::State& s) {
    std::string m = Context::message(s.reason);
    if (s.reason == Context::Reason::NotNearStable && s.nearestDistance >= 0) {
        char buf[96];
        std::snprintf(buf, sizeof buf, " (nearest: %s, %.0f m)", s.nearestStable, s.nearestDistance);
        m += buf;
    }
    return m;
}

void step() {
    const Config& cfg = config();
    const bool keyNow = gameHasFocus() && (GetAsyncKeyState(cfg.menuKey) & 0x8000) != 0;
    const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool edge = keyNow && !g_prevKey;
    g_prevKey = keyNow;
    // exp1: the game's keyboard has the keys while it is open (typing "F7" or pressing Esc must not reach the menu).
    NameProbe::tick();
    {
        std::string probeNotice;
        while (NameProbe::takeNotice(probeNotice)) notice(probeNotice);
    }
    HorseKeeper::tick();
    {
        std::string typed;
        bool typedOk = false;
        if (NameProbe::takeKeyboardResult("rename", typed, typedOk)) finishRename(typed, typedOk);
    }
    const bool keyboardOpen = NameProbe::keyboardActive();
    // The Enter or Esc that closed the game keyboard must not also press the menu: skip its input for a few frames afterwards.
    static bool kbWas = false;
    static int kbSkip = 0;
    if (kbWas && !keyboardOpen) kbSkip = 3;
    kbWas = keyboardOpen;
    const bool pressed = edge && !ctrl && !keyboardOpen;
    // Ctrl + menu key (DebugMenu=1): write the horse blocks to the log from anywhere, mounted or not, near a stable or not.
    if (edge && ctrl && cfg.debugMenu) {
        HorseLog::logNearby("Ctrl+menu key");
        notice("Horses written to Hitchrail.log");
    }
    HorseLog::tick();

    StoryGate::tick();

    // The globals dump reads a few milliseconds per frame; its progress shows in the notice line.
    GlobalsDump::tick();
    if (GlobalsDump::active()) {
        g_notice = "Dumping... " + std::to_string(GlobalsDump::percent()) + "%";
        g_noticeUntil = GetTickCount64() + 500;
    }
    {
        std::string dumpResult;
        if (GlobalsDump::takeResult(dumpResult)) notice(dumpResult);
    }

    // A take-out that is running, or that has just finished; the store phases, the "out" upkeep and the auto-store.
    HorseRestore::tick();
    StableOps::tick();
    bool takeOutOk = false;
    std::string takeOutMsg;
    if (HorseRestore::takeResult(takeOutOk, takeOutMsg)) notice(takeOutMsg);
    std::string stableNotice;
    while (StableOps::takeNotice(stableNotice)) notice(stableNotice);

    if (g_open && (keyboardOpen || kbSkip > 0)) {
        if (!keyboardOpen) --kbSkip;
        g_prevEsc = true;  // the game keyboard has the keys and the screen; the menu waits (a rename result is taken above)
    } else if (g_open) {
        const Context::State& ctx = Context::update(cfg.stableRadius);
        const bool settingsOnlyStays = g_settingsOnly && ctx.reason != Context::Reason::Online && ctx.reason != Context::Reason::Dead && ctx.reason != Context::Reason::Cutscene;
        if (ctx.reason != Context::Reason::Ok && !settingsOnlyStays) {
            closeMenu(Context::name(ctx.reason));
            notice(refusal(ctx));
        } else if (pressed) {
            closeMenu("menu key");
        } else {
            PAD::DISABLE_ALL_CONTROL_ACTIONS(0);
            const Screen sc = g_screenId;
            if (sc == Screen::Stored && Storage::count() == 0) g_screenId = Screen::Main;  // emptied while open
            int* selp = &g_selected;
            int count = rowCount();
            switch (g_screenId) {
                case Screen::Settings: selp = &g_settingSel; count = settingRows(); break;
                case Screen::Stored: selp = &g_storedSel; count = static_cast<int>(Storage::count()); break;
                case Screen::Detail: selp = &g_detailSel; count = kDetailRows; break;
                case Screen::Confirm: selp = &g_confirmSel; count = 2; break;
                default: break;
            }
            int& sel = *selp;
            if (count > 0 && PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kDown)) sel = (sel + 1) % count;
            if (count > 0 && PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kUp)) sel = (sel + count - 1) % count;
            if (g_screenId == Screen::Settings) {
                if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kLeft)) changeSetting(settingAtRow(g_settingSel), -1);
                if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kRight)) changeSetting(settingAtRow(g_settingSel), +1);
            }
            const bool escNow = gameHasFocus() && (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
            const bool escPressed = escNow && !g_prevEsc;
            g_prevEsc = escNow;
            if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCancel) || PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kPauseAlt) || escPressed) {
                switch (g_screenId) {
                    case Screen::Settings: g_screenId = Screen::Main; HR_INFO("Settings cancelled, nothing saved"); break;
                    case Screen::Stored: g_screenId = Screen::Main; break;
                    case Screen::Detail: g_screenId = Screen::Stored; break;
                    case Screen::Confirm: g_screenId = Screen::Detail; break;
                    default: closeMenu("back"); break;
                }
            } else if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kAccept)) {
                switch (g_screenId) {
                    case Screen::Settings: saveSettings(); break;
                    case Screen::Stored:
                        if (g_storedSel < static_cast<int>(Storage::count())) {
                            g_curId = Storage::data().horses[g_storedSel].id;
                            g_detailSel = 0;
                            g_screenId = Screen::Detail;
                        }
                        break;
                    case Screen::Detail: activateDetail(g_detailSel); break;
                    case Screen::Confirm: activateConfirm(g_confirmSel); break;
                    default: activate(itemAtRow(g_selected)); break;
                }
            }
        }
        if (g_open) drawMenu();
    } else {
        // Closed: keep the context log (Debug) running and drive the stablehand prompts. "Store at Hitchrail" shows only
        // when the horse the player just took the saddle off is within 15 m (re-checked four times a second).
        const Context::State& cs = Context::update(cfg.stableRadius);
        const bool deskOk = cs.atDesk && cfg.showPrompt && !StoryGate::locked();
        static bool prevDesk = false;
        static ULONGLONG lastZoneLog = 0;
        if (cs.deskDistance >= 0.0f && cs.deskDistance <= 40.0f && GetTickCount64() - lastZoneLog >= 3000) {  // calibrates the zone from a log
            lastZoneLog = GetTickCount64();
            HR_DEBUG("prompts: zone check: %.1f m from the stablehand point (prompts within %.0f m), context=%s, player (%.2f, %.2f, %.2f)", cs.deskDistance,
                     Context::kDeskRange, Context::name(cs.reason), cs.x, cs.y, cs.z);
        }
        if (deskOk != prevDesk) {
            prevDesk = deskOk;
            HR_DEBUG("prompts: %s at %s, %.1f m from the stablehand point (prompts within %.0f m), player (%.2f, %.2f, %.2f)", deskOk ? "visible" : "hidden", cs.nearestStable,
                     cs.deskDistance, Context::kDeskRange, cs.x, cs.y, cs.z);
        }
        static ULONGLONG lastEligible = 0;
        static bool storeEligible = false;
        if (deskOk && GetTickCount64() - lastEligible >= 250) {
            lastEligible = GetTickCount64();
            std::string why;
            storeEligible = StableOps::gateAllows(why) && !StableOps::busy() && StableOps::findTarget().ok;
        }
        if (!deskOk) storeEligible = false;
        // While the game keyboard is open the prompts are hidden: typing R or F must not press "Stored horses" or "Store at Hitchrail".
        const UiPrompt::Pressed pr = keyboardOpen ? UiPrompt::tick(false, false) : UiPrompt::tick(deskOk && storeEligible, deskOk);
        if (pr.store) {
            HR_INFO("Store prompt pressed");
            storeAtHitchrail();
        } else if (pr.list) {
            HR_INFO("Stored horses prompt pressed");
            if (Storage::count() == 0) {
                notice("No horses stored yet");
            } else {
                g_open = true;
                g_screenId = Screen::Stored;
                g_storedSel = 0;
                g_prevEsc = true;
                StoryGate::logShadow("stored horses opened");
                UiPrompt::tick(false, false);
            }
        }
        if (pressed) {
            const Context::State s = Context::evaluate(cfg.stableRadius);
            HR_INFO("Menu key pressed: context=%s, nearest stable %s at %.0f m, player at (%.2f, %.2f, %.2f)", Context::name(s.reason), s.nearestStable,
                    s.nearestDistance, s.x, s.y, s.z);
            if (s.reason == Context::Reason::NotNearStable) Context::logNearbyPeds("menu key refused");
            const bool noMenuAtAll = s.reason == Context::Reason::Online || s.reason == Context::Reason::Dead || s.reason == Context::Reason::Cutscene;
            if (!noMenuAtAll) {
                // F7 opens the menu anywhere; the horse rows need a stable, on foot, no mission and the story gate open.
                g_settingsOnly = s.reason != Context::Reason::Ok || StoryGate::locked();
                if (g_settingsOnly) notice(StoryGate::locked() ? std::string(rotation::storyLockedText()) : refusal(s));
                g_open = true;
                g_screenId = Screen::Main;
                g_selected = 0;
                g_prevEsc = true;
                HR_INFO("Menu opened (%llu stored horse(s))%s", static_cast<unsigned long long>(Storage::count()), StoryGate::ignored() ? ", story gate IGNORED (Debug setting)" : "");
                StoryGate::logShadow("menu opened");
                UiPrompt::tick(false, false);
                if (cfg.writeTestRecord) {
                    const bool ok = Storage::upsert(Storage::makeTestRecord());
                    notice(ok ? "Test record written (WriteTestRecord=1)" : Storage::full() ? "Hitchrail is full, test record refused" : "Test record FAILED, see Hitchrail.log");
                }
            } else {
                notice(refusal(s));
            }
        }
    }
    drawNotice();
}

}  // namespace

void goIdle() {
    if (g_open) closeMenu("online session");
}

void tick() {
    if (g_broken) return;
    try {
        step();
    } catch (...) {
        g_broken = true;
        g_open = false;
        HR_ERROR("Menu: unexpected exception, the menu is disabled until the game restarts");
    }
}

}  // namespace hr::Menu
