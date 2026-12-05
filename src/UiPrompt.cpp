#include "UiPrompt.h"

#include "Log.h"
#include "ScriptHook.h"
#include "natives/natives.h"

#include <string>
#include <windows.h>

namespace hr::UiPrompt {

namespace {

// Both prompts sit in one prompt group ("Hitchrail" header). rot5 test: the group style rendered at the Valentine stable door
// and the plain M1-style twin did not, so rot6 keeps only the group. _UI_PROMPT_SET_ACTIVE_GROUP_THIS_FRAME(group, label, tabAmount 1, ...)
// is what made it draw (rot4 changed tabAmount from 0 to 1).
constexpr int kGroup = 0x48525231;  // "HRR1", any value not used by the game

struct One {
    const char* text;
    Hash control;
    Prompt handle = 0;
    bool created = false;
    bool shown = false;
};
One g_store{"Store at Hitchrail", 0x3B24C470};  // INPUT_CONTEXT_B
One g_list{"Stored horses", 0xE3BF959B};        // INPUT_CONTEXT_X
One* const kAll[] = {&g_store, &g_list};
bool g_failed = false;
ULONGLONG g_lastState = 0;

// Same hand-called VAR_STRING as the menu uses; the prompt copies the text, but keep it alive anyway.
const char* varString(const char* text) {
    static std::string keepText[8];
    static int next = 0;
    keepText[next % 8] = text;
    const char* t = keepText[next++ % 8].c_str();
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
    HR_INFO("Prompt: created \"%s\" (group, handle %d, control 0x%08X, valid=%d)", p.text, p.handle, p.control, HUD::_UI_PROMPT_IS_VALID(p.handle));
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

// Once a second while the prompts should be on screen: what the game says about each (there is no "is visible" native: visible is
// what we asked for).
void logState() {
    const ULONGLONG now = GetTickCount64();
    if (now - g_lastState < 1000) return;
    g_lastState = now;
    for (One* p : kAll)
        if (p->created)
            HR_DEBUG("prompt state: \"%s\" asked visible=%d, game: valid=%d enabled=%d active=%d", p->text, p->shown ? 1 : 0,
                     HUD::_UI_PROMPT_IS_VALID(p->handle), HUD::_UI_PROMPT_IS_ENABLED(p->handle), HUD::_UI_PROMPT_IS_ACTIVE(p->handle));
    HR_DEBUG("prompt state: group 0x%08X active page %d", kGroup, HUD::_UI_PROMPT_GET_GROUP_ACTIVE_PAGE(kGroup));
}

}  // namespace

Pressed tick(bool showStore, bool showList) {
    Pressed r;
    if (g_failed) return r;
    try {
        r.store = update(g_store, showStore);
        r.list = update(g_list, showList);
        if (showStore || showList) {
            HUD::_UI_PROMPT_SET_ACTIVE_GROUP_THIS_FRAME(kGroup, varString("Hitchrail"), 1, 0, 0, 0);
            logState();
        }
    } catch (...) {
        g_failed = true;
        HR_ERROR("Prompt: unexpected exception, the prompts are disabled until the game restarts");
        r = Pressed{};
    }
    return r;
}

// Script Hook restarts the script on every save load while the DLL stays loaded, and prompts belong to the script instance that
// registered them. rot2 and rot3 created them once (the logs have one "Prompt: created" per game start, none after the later script
// starts), so after any save load the handles were probably stale: "shown" in the log, nothing drawn. Create them again every start.
void onScriptStart() {
    for (One* p : kAll) {
        if (p->created && HUD::_UI_PROMPT_IS_VALID(p->handle)) HUD::_UI_PROMPT_DELETE(p->handle);
        p->created = false;
        p->shown = false;
        p->handle = 0;
    }
    g_failed = false;
    g_lastState = 0;
    HR_INFO("Prompt: script (re)started, prompts will be created again");
}

void shutdown() {
    for (One* p : kAll)
        if (p->created) {
            HUD::_UI_PROMPT_DELETE(p->handle);
            p->created = false;
        }
}

}  // namespace hr::UiPrompt
