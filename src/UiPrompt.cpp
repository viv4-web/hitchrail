#include "UiPrompt.h"

#include "Log.h"
#include "ScriptHook.h"
#include "natives/natives.h"

#include <string>

namespace hr::UiPrompt {

namespace {

constexpr Hash kControl = 0x3B24C470;  // INPUT_CONTEXT_B (F / B), femga/rdr3_discoveries Controls/README.md
Prompt g_prompt = 0;
bool g_created = false;
bool g_failed = false;
bool g_shown = false;

// Same hand-called VAR_STRING as the menu uses; the prompt copies the text, but keep it alive anyway.
const char* varString(const char* text) {
    static std::string keepText;
    keepText = text;
    sh::nativeInit(0xFA925AC00EB830B9ull);
    sh::nativePush64(sh::arg<int>(10));
    sh::nativePush64(sh::arg<const char*>("LITERAL_STRING"));
    sh::nativePush64(sh::arg<const char*>(keepText.c_str()));
    return sh::ret<const char*>(sh::nativeCall());
}

void create() {
    g_prompt = HUD::_UI_PROMPT_REGISTER_BEGIN();
    HUD::_UI_PROMPT_SET_CONTROL_ACTION(g_prompt, kControl);
    HUD::_UI_PROMPT_SET_TEXT(g_prompt, varString("Hitchrail stable"));
    HUD::_UI_PROMPT_SET_STANDARD_MODE(g_prompt, false);  // plain press, not hold; untested
    HUD::_UI_PROMPT_SET_ENABLED(g_prompt, false);
    HUD::_UI_PROMPT_SET_VISIBLE(g_prompt, false);
    HUD::_UI_PROMPT_REGISTER_END(g_prompt);
    g_created = true;
    HR_INFO("Prompt: created \"Hitchrail stable\" (handle %d, control INPUT_CONTEXT_B)", g_prompt);
}

}  // namespace

bool tick(bool visible) {
    if (g_failed) return false;
    try {
        if (!g_created) create();
        if (visible != g_shown) {
            g_shown = visible;
            HUD::_UI_PROMPT_SET_ENABLED(g_prompt, visible);
            HUD::_UI_PROMPT_SET_VISIBLE(g_prompt, visible);
            HR_DEBUG("Prompt: %s", visible ? "shown" : "hidden");
        }
        return visible && HUD::_UI_PROMPT_IS_JUST_PRESSED(g_prompt);
    } catch (...) {
        g_failed = true;
        HR_ERROR("Prompt: unexpected exception, the prompt is disabled until the game restarts");
        return false;
    }
}

void shutdown() {
    if (!g_created) return;
    HUD::_UI_PROMPT_DELETE(g_prompt);
    g_created = false;
}

}  // namespace hr::UiPrompt
