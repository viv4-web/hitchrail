#include "Menu.h"

#include "Config.h"
#include "Context.h"
#include "Layout.h"
#include "Log.h"
#include "ScriptHook.h"
#include "Storage.h"
#include "UiPrompt.h"
#include "natives/natives.h"

#include <windows.h>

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
enum Setting { SetRadius, SetMaxHorses, SetMenuKey, SetPrompt, SetLogLevel };
constexpr int SettingCount = 5;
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

void refreshScreen() {
    int w = 0, h = 0;
    GRAPHICS::GET_SCREEN_RESOLUTION(&w, &h);
    if (w > 0 && h > 0 && (w != g_screen.w || h != g_screen.h)) {
        g_screen = layout::Screen{w, h};
        HR_INFO("Menu: screen %dx%d (aspect %.3f)", w, h, g_screen.aspect());
    }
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

void drawText(const std::string& text, float xPx, float yPx, float scale, int r, int g, int b, int a, const std::string& face = "") {
    UIDEBUG::_BG_SET_TEXT_SCALE(scale, scale);
    UIDEBUG::_BG_SET_TEXT_COLOR(r, g, b, a);
    UIDEBUG::_BG_DISPLAY_TEXT(varString(fonted(text, face)), layout::fx(g_screen, xPx), layout::fy(yPx));
}

// There is no text-measuring native; centring and right-alignment use layout::estimateTextWidthPx.
void drawTextCentered(const std::string& text, float centerPx, float yPx, float scale, int r, int g, int b, int a, const std::string& face) {
    drawText(text, centerPx - layout::estimateTextWidthPx(text.c_str(), scale) / 2, yPx, scale, r, g, b, a, face);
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

// Bottom-right hints, laid out right to left.
void drawHints(const std::vector<Hint>& hints) {
    float right = g_screen.designWidth() - 60;
    for (const Hint& h : hints) {
        const float scale = 0.42f;
        const std::string text = h.label + "  [" + h.key + "]";
        const float w = layout::estimateTextWidthPx(text.c_str(), scale) + 28;
        const float l = right - w;
        if (!spritePx(Generic, "selection_box_bg_1d", l, 1010, w, 44, 10, 10, 10, 200)) rectPx(l, 1010, w, 44, 0, 0, 0, 190);
        drawText(text, l + 14, 1018, scale, 255, 255, 255, 255, config().fontBody);
        right = l - 16;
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
    drawTextCentered("HITCHRAIL", center, headT + 10, 0.80f, 255, 255, 255, 255, cfg.fontTitle);
    drawTextCentered(subtitle, center, headT + 68, 0.42f, 255, 255, 255, 255, cfg.fontHeader);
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
    drawText(label, kColL + 18, t + 10, 0.45f, c, c, c, on ? 255 : 200, cfg.fontBody);
    if (!value.empty()) {
        const std::string v = sel ? "<  " + value + "  >" : value;
        drawText(v, kColL + kColW - 18 - layout::estimateTextWidthPx(v.c_str(), 0.45f), t + 10, 0.45f, c, c, c, 255, cfg.fontBody);
    }
}

// Thin white divider, then the one-line description of the selected row.
void drawFooter(const char* description) {
    const float divT = 930;
    if (!spritePx(MenuTex, "divider_line", kColL, divT, kColW, 4, 255, 255, 255, 255)) rectPx(kColL, divT, kColW, 2, 255, 255, 255, 255);
    drawText(description, kColL + 4, divT + 14, 0.40f, 255, 255, 255, 255, config().fontBody);
}

const char* kLevelNames[] = {"Error", "Warn", "Info", "Debug"};

std::string settingLabel(int s) {
    switch (s) {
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
    if (saveConfig(g_edit)) {
        setConfig(g_edit);
        log::setLevel(g_edit.logLevel);
        HR_INFO("Settings saved: MenuKey=%s StableRadius=%.0f MaxStoredHorses=%d ShowPrompt=%d LogLevel=%s", keyName(g_edit.menuKey).c_str(),
                g_edit.stableRadius, g_edit.maxHorses, g_edit.showPrompt ? 1 : 0, kLevelNames[static_cast<int>(g_edit.logLevel)]);
        notice(keyChanged ? "Saved. Menu key is now " + keyName(g_edit.menuKey) : "Settings saved");
    } else {
        HR_ERROR("Settings: could not write Hitchrail.ini");
        notice("Could not save Hitchrail.ini, see Hitchrail.log");
    }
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
    drawPanel("Horses");
    for (int i = 0; i < ItemCount; ++i) drawRow(i, itemLabel(i), "", i == g_selected, itemEnabled(i));
    drawFooter(itemDescription(g_selected));
    drawHints({{g_usingPad ? "B" : "Esc", "Back"}, {g_usingPad ? "A" : "Enter", "Select"}});
}

void drawNotice() {
    if (GetTickCount64() >= g_noticeUntil) return;
    refreshScreen();
    const float w = layout::estimateTextWidthPx(g_notice.c_str(), 0.42f) + 48;
    const float l = (g_screen.designWidth() - w) / 2;
    rectPx(l, 920, w, 52, 0, 0, 0, 190);
    drawText(g_notice, l + 24, 930, 0.42f, 255, 255, 255, 255, config().fontBody);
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
