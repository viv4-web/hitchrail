#include "Menu.h"

#include "Config.h"
#include "Context.h"
#include "Log.h"
#include "ScriptHook.h"
#include "Storage.h"
#include "natives/natives.h"

#include <windows.h>

#include <cstdio>
#include <string>

namespace hr::Menu {

namespace {

// Frontend control hashes (keyboard / controller). Source: femga/rdr3_discoveries, Controls/README.md,
// commit 477aaaccadb7f0c042286611d9939009636cff12.
constexpr Hash kUp = 0x6319DB71;      // INPUT_FRONTEND_UP      Arrow Up    / D-pad up
constexpr Hash kDown = 0x05CA7C52;    // INPUT_FRONTEND_DOWN    Arrow Down  / D-pad down
constexpr Hash kAccept = 0xC7B5340A;  // INPUT_FRONTEND_ACCEPT  Enter       / A
constexpr Hash kCancel = 0x156F7119;  // INPUT_FRONTEND_CANCEL  Backspace   / B

enum Item { StoreHorse, StoredHorses, Close };
constexpr int ItemCount = 3;

bool g_open = false;
int g_selected = 0;
bool g_prevKey = false;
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

void drawRect(float cx, float cy, float w, float h, int r, int g, int b, int a) {
    GRAPHICS::DRAW_RECT(cx, cy, w, h, r, g, b, a, false, false);
}

void drawText(const std::string& text, float x, float y, float scale, int r, int g, int b, int a) {
    UIDEBUG::_BG_SET_TEXT_SCALE(scale, scale);
    UIDEBUG::_BG_SET_TEXT_COLOR(r, g, b, a);
    UIDEBUG::_BG_DISPLAY_TEXT(varString(text), x, y);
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
    HR_INFO("Menu closed (%s)", why);
}

std::string itemLabel(int item) {
    switch (item) {
        case StoreHorse: return "Store current horse (coming soon)";
        case StoredHorses: return "Stored horses (" + std::to_string(Storage::count()) + ")";
        case Close: return "Close";
    }
    return "";
}

void activate(int item) {
    switch (item) {
        case StoreHorse:
            notice("Storing a horse comes in a later version");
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

void drawMenu() {
    const float left = 0.08f, width = 0.30f, top = 0.22f;
    const float rowH = 0.045f, headerH = 0.075f, footerH = 0.055f;
    const float height = headerH + rowH * ItemCount + footerH;
    const float cx = left + width / 2, cy = top + height / 2;

    drawRect(cx, cy, width, height, 0, 0, 0, 190);
    drawRect(cx, top + 0.003f, width, 0.006f, 190, 160, 100, 255);  // accent line
    drawText("Hitchrail", left + 0.015f, top + 0.018f, 0.55f, 235, 215, 170, 255);

    for (int i = 0; i < ItemCount; ++i) {
        const float rowTop = top + headerH + rowH * i;
        const bool sel = (i == g_selected);
        if (sel) drawRect(cx, rowTop + rowH / 2, width - 0.02f, rowH - 0.006f, 190, 160, 100, 120);
        drawText(itemLabel(i), left + 0.02f, rowTop + 0.008f, 0.42f, sel ? 255 : 220, sel ? 255 : 220, sel ? 255 : 220, 255);
    }
    drawText("Up/Down  Enter  Backspace", left + 0.015f, top + headerH + rowH * ItemCount + 0.012f, 0.32f, 170, 170, 170, 255);
}

void drawNotice() {
    if (GetTickCount64() >= g_noticeUntil) return;
    drawRect(0.5f, 0.885f, 0.42f, 0.05f, 0, 0, 0, 170);
    drawText(g_notice, 0.30f, 0.868f, 0.42f, 255, 255, 255, 255);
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
            if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kDown)) g_selected = (g_selected + 1) % ItemCount;
            if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kUp)) g_selected = (g_selected + ItemCount - 1) % ItemCount;
            if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kCancel)) closeMenu("back");
            else if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, kAccept)) activate(g_selected);
        }
        if (g_open) drawMenu();
    } else {
        // Keep the context log (Debug) running while the menu is closed.
        Context::update(cfg.stableRadius);
        if (pressed) {
            const Context::State s = Context::evaluate(cfg.stableRadius);
            HR_INFO("Menu key pressed: context=%s, nearest stable %s at %.0f m, player at (%.2f, %.2f, %.2f)",
                    Context::name(s.reason), s.nearestStable, s.nearestDistance, s.x, s.y, s.z);
            if (s.reason == Context::Reason::Ok) {
                g_open = true;
                g_selected = 0;
                HR_INFO("Menu opened (%llu stored horse(s))", static_cast<unsigned long long>(Storage::count()));
                if (cfg.writeTestRecord) {
                    const bool ok = Storage::upsert(Storage::makeTestRecord());
                    notice(ok ? "Test record written (WriteTestRecord=1)" : "Test record FAILED, see Hitchrail.log");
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
