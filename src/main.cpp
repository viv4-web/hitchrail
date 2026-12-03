// Hitchrail.asi entry point.
//
// DllMain does only loader-lock-safe work: read the INI, open the log, bind the Script Hook exports and
// register the script. Version lookups run on the script thread when all is well (they touch the file
// system more than DllMain should). If anything goes wrong we log the reason and return; the game is
// never taken down. No threads are created, so nothing can outlive the DLL.

#include "Config.h"
#include "Log.h"
#include "ScriptHook.h"
#include "Version.h"

#include <windows.h>

namespace {

bool g_registered = false;

std::string gameVersion() {
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return "unknown";
    std::string v = hr::log::fileVersion(path);
    return v.empty() ? "unknown" : v;
}

void logEnvironment() {
    HR_INFO("RDR2.exe file version: %s", gameVersion().c_str());
    std::string hook = sh::hookFileVersion();
    HR_INFO("ScriptHookRDR2.dll file version: %s", hook.empty() ? "unknown" : hook.c_str());
}

void scriptMain() {
    try {
        logEnvironment();
        HR_INFO("alive: script thread is running");
        for (;;) sh::scriptWait(0);  // M1 adds the menu here
    } catch (...) {
        HR_ERROR("script thread stopped by an unexpected exception");
    }
    // If we get here the thread must still yield, or Script Hook would spin on a dead script.
    for (;;) sh::scriptWait(1000);
}

void onAttach(HINSTANCE self) {
    hr::Config cfg = hr::loadConfig();
    hr::log::init(cfg.logLevel);

    HR_INFO("Hitchrail %s starting", HITCHRAIL_VERSION);
    HR_INFO("Config: MenuKey=0x%02X LogLevel=%d", cfg.menuKey, static_cast<int>(cfg.logLevel));
    for (const std::string& w : cfg.warnings) HR_WARN("Hitchrail.ini: %s", w.c_str());

    sh::BindResult bound = sh::bind();
    if (!bound.ok) {
        HR_ERROR("Script Hook binding FAILED: %s", bound.detail.c_str());
        // version.dll is a static import, so it is already loaded and this is safe here.
        HR_INFO("RDR2.exe file version: %s", gameVersion().c_str());
        HR_ERROR("Hitchrail is inactive. Fix the Script Hook RDR2 install and restart the game.");
        return;
    }
    HR_INFO("Script Hook binding OK: %s", bound.detail.c_str());

    sh::scriptRegister(self, scriptMain);
    g_registered = true;
    HR_INFO("script registered");
}

// processExit: the process is terminating (lpReserved != null). Other DLLs, Script Hook included, may
// already be gone, so touch nothing of theirs.
void onDetach(HINSTANCE self, bool processExit) {
    if (!processExit) {
        if (g_registered && sh::scriptUnregister) sh::scriptUnregister(self);
        HR_INFO("Hitchrail unloading");
    }
    hr::log::shutdown();
}

}  // namespace

BOOL APIENTRY DllMain(HINSTANCE self, DWORD reason, LPVOID reserved) {
    switch (reason) {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(self);
            try {
                onAttach(self);
            } catch (...) {
                HR_ERROR("exception while starting; Hitchrail is inactive");
            }
            break;
        case DLL_PROCESS_DETACH:
            try {
                onDetach(self, reserved != nullptr);
            } catch (...) {
            }
            break;
    }
    return TRUE;
}
