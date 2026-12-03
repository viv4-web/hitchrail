#include "Menu.h"

#include "Config.h"
#include "Context.h"
#include "Layout.h"
#include "Limits.h"
#include "Profile.h"
#include "Log.h"
#include "ScriptHook.h"
#include "Storage.h"
#include "UiPrompt.h"
#include "natives/natives.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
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

enum Item { StoreHorse, StoredHorses, Settings, Close };
constexpr int ItemCount = 4;

// Settings submenu rows.
enum Setting { SetProfile, SetRadius, SetMaxHorses, SetMenuKey, SetPrompt, SetLogLevel };
constexpr int SettingCount = 6;

// Profile row: the existing profiles (slugs) and, if there is room, "New profile..." as the last choice.
std::vector<std::string> g_profList;
int g_profIdx = 0;  // == g_profList.size() means "New profile..."
bool profileCanCreate() { return static_cast<int>(g_profList.size()) < limits::kMaxProfiles; }
int profileChoices() { return static_cast<int>(g_profList.size()) + (profileCanCreate() ? 1 : 0); }
bool profileIsNew() { return g_profIdx >= static_cast<int>(g_profList.size()); }
enum class Screen { Main, Settings };
Screen g_screenId = Screen::Main;
int g_settingSel = 0;
Config g_edit;  // working copy while the Settings screen is open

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

// Game font tags: <FONT FACE='$title1'>text</FONT>. The names are configurable (hidden INI keys) because they
// are not verified in game yet; an empty name means the game's default font.
std::string fonted(const std::string& text, const std::string& face) {
    if (config().plainMenu || face.empty()) return text;
    return "<FONT FACE='" + face + "'>" + text + "</FONT>";
}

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

// Draw `text` at `desired` scale, shrunk (and as a last resort cut) so it fits `maxWidthPx`.
void drawFit(const std::string& text, float xPx, float yPx, float desired, float maxWidthPx, int r, int g, int b, int a, const std::string& face) {
    const float scale = layout::fitScale(text.c_str(), desired, maxWidthPx);
    drawText(layout::fitText(text, scale, maxWidthPx), xPx, yPx, scale, r, g, b, a, face);
}

// There is no text-measuring native; centring and right-alignment use layout::estimateTextWidthPx.
void drawTextCentered(const std::string& text, float centerPx, float yPx, float desired, float maxWidthPx, int r, int g, int b, int a, const std::string& face) {
    const float scale = layout::fitScale(text.c_str(), desired, maxWidthPx);
    const std::string t = layout::fitText(text, scale, maxWidthPx);
    drawText(t, centerPx - layout::estimateTextWidthPx(t.c_str(), scale) / 2, yPx, scale, r, g, b, a, face);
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
    g_screenId = Screen::Main;
    dictsRelease();
    HR_INFO("Menu closed (%s)", why);
}

std::string itemLabel(int item) {
    switch (item) {
        case StoreHorse: return "Store current horse";
        case StoredHorses: return "Stored horses (" + std::to_string(Storage::count()) + " of " + std::to_string(config().maxHorses) + ")";
        case Settings: return "Settings";
        case Close: return "Close";
    }
    return "";
}

void activate(int item) {
    switch (item) {
        case StoreHorse:
            if (Storage::full()) notice("Your stable is full (" + std::to_string(Storage::count()) + " of " + std::to_string(config().maxHorses) + ")");
            else notice("Storing a horse comes in a later version");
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
            notice(Storage::count() == 0 ? "No horses stored yet"
                                         : std::to_string(Storage::count()) + " stored. Retrieving comes in a later version");
            break;
        case Close:
            closeMenu("Close selected");
            break;
    }
}

const char* itemDescription(int item) {
    switch (item) {
        case StoreHorse: return "Store the horse you're riding.";
        case StoredHorses: return "See your stored horses.";
        case Settings: return "Change how Hitchrail works.";
        case Close: return "Close this menu.";
    }
    return "";
}

bool itemEnabled(int item) { return item != StoreHorse; }  // storing arrives in M2 (greyed until then)

bool g_usingPad = false;

struct Hint {
    std::string key, label;
};

// Bottom-right hints: one per line, right-aligned, stacked upwards from the bottom edge, so they can never
// overlap however wide the text really is. The first hint is the lowest.
void drawHints(const std::vector<Hint>& hints) {
    const float right = g_screen.designWidth() - 60;
    float top = 1010;
    for (const Hint& h : hints) {
        const float scale = 0.40f;
        const std::string text = h.label + "  [" + h.key + "]";
        const float w = layout::estimateTextWidthPx(text.c_str(), scale) + 36;
        const float l = right - w;
        if (!spritePx(Generic, "selection_box_bg_1d", l, top, w, 44, 10, 10, 10, 200)) rectPx(l, top, w, 44, 0, 0, 0, 190);
        drawText(text, l + 18, top + 9, scale, 255, 255, 255, 255, config().fontBody);
        top -= 52;
    }
}

constexpr float kColL = 64, kColW = 432;

// Panel (full height, semi-transparent black), header frame, title and subtitle.
void drawPanel(const char* subtitle) {
    refreshScreen();
    dictsUpdate();
    g_usingPad = !PAD::IS_USING_KEYBOARD_AND_MOUSE(0);
    const Config& cfg = config();
    rectPx(40, 0, 480, 1080, 0, 0, 0, 190);
    const float headT = 90;
    if (!spritePx(Generic, "menu_header_1a", kColL, headT, kColW, 108, 255, 255, 255, 255)) {
        rectPx(kColL, headT, kColW, 108, 20, 20, 20, 200);
        rectPx(kColL + 6, headT + 6, kColW - 12, 2, 255, 255, 255, 255);
        rectPx(kColL + 6, headT + 100, kColW - 12, 2, 255, 255, 255, 255);
    }
    const float center = kColL + kColW / 2;
    drawTextCentered("HITCHRAIL", center, headT + 12, 0.62f, kColW - 72, 255, 255, 255, 255, cfg.fontTitle);
    drawTextCentered(subtitle, center, headT + 68, 0.36f, kColW - 72, 255, 255, 255, 255, cfg.fontHeader);
}

// One list row; `value` (if any) is drawn at the right edge.
void drawRow(int i, const std::string& label, const std::string& value, bool sel, bool on) {
    const Config& cfg = config();
    const float rowH = 52, gap = 8, t = 220 + (rowH + gap) * i;
    if (!spritePx(Generic, "selection_box_bg_1d", kColL, t, kColW, rowH, 12, 12, 12, 215)) rectPx(kColL, t, kColW, rowH, 25, 25, 25, 215);
    if (sel) {  // red outline box
        rectPx(kColL, t, kColW, 3, 200, 30, 30, 255);
        rectPx(kColL, t + rowH - 3, kColW, 3, 200, 30, 30, 255);
        rectPx(kColL, t, 3, rowH, 200, 30, 30, 255);
        rectPx(kColL + kColW - 3, t, 3, rowH, 200, 30, 30, 255);
    }
    const int c = on ? 255 : 120;
    const float scale = 0.42f, pad = 20;
    if (value.empty()) {
        drawFit(label, kColL + pad, t + 12, scale, kColW - 2 * pad, c, c, c, on ? 255 : 200, cfg.fontBody);
    } else {
        // Label on the left, value on the right; each gets its share of the row.
        const std::string v = sel ? "<  " + value + "  >" : value;
        const float vScale = layout::fitScale(v.c_str(), scale, (kColW - 2 * pad) * 0.55f);
        const std::string vt = layout::fitText(v, vScale, (kColW - 2 * pad) * 0.55f);
        const float vw = layout::estimateTextWidthPx(vt.c_str(), vScale);
        drawFit(label, kColL + pad, t + 12, scale, kColW - 2 * pad - vw - 16, c, c, c, on ? 255 : 200, cfg.fontBody);
        drawText(vt, kColL + kColW - pad - vw, t + 12, vScale, c, c, c, 255, cfg.fontBody);
    }
}

// Thin white divider, then the one-line description of the selected row.
void drawFooter(const char* description) {
    const float divT = 930;
    if (!spritePx(MenuTex, "divider_line", kColL, divT, kColW, 4, 255, 255, 255, 255)) rectPx(kColL, divT, kColW, 2, 255, 255, 255, 255);
    drawFit(description, kColL + 4, divT + 16, 0.38f, kColW - 8, 255, 255, 255, 255, config().fontBody);
}

const char* kLevelNames[] = {"Error", "Warn", "Info", "Debug"};

std::string settingLabel(int s) {
    switch (s) {
        case SetProfile: return "Profile";
        case SetRadius: return "Stable radius";
        case SetMaxHorses: return "Max stored horses";
        case SetMenuKey: return "Menu key";
        case SetPrompt: return "Stablehand prompt";
        case SetLogLevel: return "Log level";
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
        case SetLogLevel: return kLevelNames[static_cast<int>(g_edit.logLevel)];
    }
    return "";
}

const char* settingDescription(int s) {
    switch (s) {
        case SetProfile: return profileIsNew() ? "Start a fresh stable for a new playthrough." : "Which stable your horses are kept in.";
        case SetRadius: return "How close to a stable you must be.";
        case SetMaxHorses: return "How many horses your stable keeps.";
        case SetMenuKey: return "Key that opens this menu.";
        case SetPrompt: return "Show the Hitchrail stable prompt.";
        case SetLogLevel: return "How much Hitchrail.log records.";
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
        case SetLogLevel: g_edit.logLevel = static_cast<log::Level>((static_cast<int>(g_edit.logLevel) + dir + 4) % 4); break;
    }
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

    // Write the INI first: if that fails nothing else changes, so the stable and the INI never disagree.
    if (!saveConfig(g_edit)) {
        HR_ERROR("Settings: could not write Hitchrail.ini; nothing was changed");
        notice("Could not save Hitchrail.ini, nothing changed");
        return;
    }
    setConfig(g_edit);
    log::setLevel(g_edit.logLevel);
    HR_INFO("Settings saved: MenuKey=%s StableRadius=%.0f MaxStoredHorses=%d ShowPrompt=%d Profile='%s' LogLevel=%s", keyName(g_edit.menuKey).c_str(),
            g_edit.stableRadius, g_edit.maxHorses, g_edit.showPrompt ? 1 : 0, g_edit.profile.c_str(), kLevelNames[static_cast<int>(g_edit.logLevel)]);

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

void drawMenu() {
    if (g_screenId == Screen::Settings) {
        drawPanel("Settings");
        for (int i = 0; i < SettingCount; ++i) drawRow(i, settingLabel(i), settingValue(i), i == g_settingSel, true);
        drawFooter(settingDescription(g_settingSel));
        drawHints({{g_usingPad ? "B" : "Esc", "Cancel"}, {g_usingPad ? "A" : "Enter", "Save"}, {g_usingPad ? "D-pad" : "Left/Right", "Change"}});
        return;
    }
    drawPanel(("Horses - " + config().profile).c_str());
    for (int i = 0; i < ItemCount; ++i) drawRow(i, itemLabel(i), "", i == g_selected, itemEnabled(i));
    drawFooter(itemDescription(g_selected));
    drawHints({{g_usingPad ? "B" : "Esc", "Back"}, {g_usingPad ? "A" : "Enter", "Select"}});
}

void drawNotice() {
    if (GetTickCount64() >= g_noticeUntil) return;
    refreshScreen();
    const float maxW = std::min(g_screen.designWidth() - 700.0f, 900.0f);  // clear of the left panel and the hints
    const float scale = layout::fitScale(g_notice.c_str(), 0.42f, maxW - 48);
    const std::string text = layout::fitText(g_notice, scale, maxW - 48);
    const float w = layout::estimateTextWidthPx(text.c_str(), scale) + 48;
    const float l = (g_screen.designWidth() - w) / 2;
    rectPx(l, 930, w, 52, 0, 0, 0, 190);
    drawText(text, l + 24, 942, scale, 255, 255, 255, 255, config().fontBody);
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
    const bool pressed = keyNow && !g_prevKey;
    g_prevKey = keyNow;

    if (g_open) {
        const Context::State& ctx = Context::update(cfg.stableRadius);
        if (ctx.reason != Context::Reason::Ok) {
            closeMenu(Context::name(ctx.reason));
            notice(refusal(ctx));
        } else if (pressed) {
            closeMenu("menu key");
        } else {
            PAD::DISABLE_ALL_CONTROL_ACTIONS(0);
            const bool settings = g_screenId == Screen::Settings;
            int& sel = settings ? g_settingSel : g_selected;
            const int count = settings ? SettingCount : ItemCount;
            if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kDown)) sel = (sel + 1) % count;
            if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kUp)) sel = (sel + count - 1) % count;
            if (settings) {
                if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kLeft)) changeSetting(g_settingSel, -1);
                if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kRight)) changeSetting(g_settingSel, +1);
            }
            const bool escNow = gameHasFocus() && (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
            const bool escPressed = escNow && !g_prevEsc;
            g_prevEsc = escNow;
            if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCancel) || PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kPauseAlt) || escPressed) {
                if (settings) {
                    g_screenId = Screen::Main;
                    HR_INFO("Settings cancelled, nothing saved");
                } else {
                    closeMenu("back");
                }
            } else if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kAccept)) {
                if (settings) saveSettings();
                else activate(g_selected);  // Store is greyed but still explains itself
            }
        }
        if (g_open) drawMenu();
    } else {
        // Closed: keep the context log (Debug) running and drive the "Hitchrail stable" prompt.
        const Context::State& cs = Context::update(cfg.stableRadius);
        const bool promptPressed = UiPrompt::tick(cs.reason == Context::Reason::Ok && cfg.showPrompt);
        if (pressed || promptPressed) {
            const Context::State s = Context::evaluate(cfg.stableRadius);
            HR_INFO("%s: context=%s, nearest stable %s at %.0f m, player at (%.2f, %.2f, %.2f)",
                    promptPressed ? "Stable prompt pressed" : "Menu key pressed", Context::name(s.reason), s.nearestStable,
                    s.nearestDistance, s.x, s.y, s.z);
            if (s.reason == Context::Reason::Ok) {
                g_open = true;
                g_screenId = Screen::Main;
                g_selected = 1;  // Store is greyed for now, start on Stored horses
                g_prevEsc = true;
                HR_INFO("Menu opened (%llu stored horse(s))", static_cast<unsigned long long>(Storage::count()));
                UiPrompt::tick(false);
                if (cfg.writeTestRecord) {
                    const bool ok = Storage::upsert(Storage::makeTestRecord());
                    notice(ok ? "Test record written (WriteTestRecord=1)" : Storage::full() ? "Stable is full, test record refused" : "Test record FAILED, see Hitchrail.log");
                }
            } else {
                notice(refusal(s));
            }
        }
    }
    drawNotice();
}

}  // namespace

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
