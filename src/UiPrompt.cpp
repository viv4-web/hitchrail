#include "UiPrompt.h"

#include "Log.h"
#include "ScriptHook.h"
#include "natives/natives.h"

#include <string>

namespace hr::UiPrompt {

namespace {

struct One {
    const char* text;
    Hash control;
    Prompt handle = 0;
    bool created = false;
    bool shown = false;
};
// A prompt that is not in a group is not drawn while the game has its own prompt group on screen (rot1: both prompts were
// "shown" next to the stablehand but nothing rendered). Scripts draw their prompts as a group: set the group on each prompt
// and activate the group every frame while any of them is visible.
constexpr int kGroup = 0x48525231;  // "HRR1", any value not used by the game
One g_store{"Store at Hitchrail", 0x3B24C470};  // INPUT_CONTEXT_B
One g_list{"Stored horses", 0xE3BF959B};        // INPUT_CONTEXT_X
bool g_failed = false;

// Same hand-called VAR_STRING as the menu uses; the prompt copies the text, but keep it alive anyway.
const char* varString(const char* text) {
    static std::string keepText[2];
    static int next = 0;
    keepText[next % 2] = text;
    const char* t = keepText[next++ % 2].c_str();
    sh::nativeInit(0xFA925AC00EB830B9ull);
    sh::nativePush64(sh::arg<int>(10));
    sh::nativePush64(sh::arg<const char*>("LITERAL_STRING"));
    sh::nativePush64(sh::arg<const char*>(t));
    return sh::ret<const char*>(sh::nativeCall());
}

void create(One& p) {
    p.handle = HUD::_UI_PROMPT_REGISTER_BEGIN();
    HUD::_UI_PROMPT_SET_CONTROL_ACTION(p.handle, p.control);
    HUD::_UI_PROMPT_SET_TEXT(p.handle, varString(p.text));
    HUD::_UI_PROMPT_SET_STANDARD_MODE(p.handle, false);  // plain press, not hold
    HUD::_UI_PROMPT_SET_GROUP(p.handle, kGroup, 0);
    HUD::_UI_PROMPT_SET_ENABLED(p.handle, false);
    HUD::_UI_PROMPT_SET_VISIBLE(p.handle, false);
    HUD::_UI_PROMPT_REGISTER_END(p.handle);
    p.created = true;
    HR_INFO("Prompt: created \"%s\" (handle %d, control 0x%08X, group 0x%08X)", p.text, p.handle, p.control, kGroup);
}

bool update(One& p, bool visible) {
    if (!p.created) create(p);
    if (visible != p.shown) {
        p.shown = visible;
        HUD::_UI_PROMPT_SET_ENABLED(p.handle, visible);
        HUD::_UI_PROMPT_SET_VISIBLE(p.handle, visible);
        HR_DEBUG("Prompt \"%s\": %s", p.text, visible ? "shown" : "hidden");
    }
    return visible && HUD::_UI_PROMPT_IS_JUST_PRESSED(p.handle);
}

}  // namespace

Pressed tick(bool showStore, bool showList) {
    Pressed r;
    if (g_failed) return r;
    try {
        r.store = update(g_store, showStore);
        r.list = update(g_list, showList);
        if (showStore || showList) HUD::_UI_PROMPT_SET_ACTIVE_GROUP_THIS_FRAME(kGroup, varString("Hitchrail"), 0, 0, 0, 0);
    } catch (...) {
        g_failed = true;
        HR_ERROR("Prompt: unexpected exception, the prompts are disabled until the game restarts");
        r = Pressed{};
    }
    return r;
}

void shutdown() {
    for (One* p : {&g_store, &g_list})
        if (p->created) {
            HUD::_UI_PROMPT_DELETE(p->handle);
            p->created = false;
        }
}

}  // namespace hr::UiPrompt
