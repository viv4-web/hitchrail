// Hitchrail.asi entry point.
//
// DllMain does only loader-lock-safe work: read the INI, open the log, bind the Script Hook exports and
// register the script. Everything that needs version.dll (game and Script Hook versions) happens on the
// script thread. If anything goes wrong we log the reason and return; the game is never taken down.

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

// Used when binding failed, so the log still says which game version the player runs.
DWORD WINAPI failureReporter(LPVOID) {
    HR_INFO("RDR2.exe file version: %s", gameVersion().c_str());
    HR_ERROR("Hitchrail is inactive. Fix the Script Hook RDR2 install and restart the game.");
    return 0;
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
    hr::log::init(hr::log::Level::Info);
    hr::Config cfg = hr::loadConfig();
    hr::log::init(cfg.logLevel);  // no-op for the file, applies the configured level

    HR_INFO("Hitchrail %s starting", HITCHRAIL_VERSION);
    HR_INFO("Config: MenuKey=0x%02X LogLevel=%d", cfg.menuKey, static_cast<int>(cfg.logLevel));

    sh::BindResult bound = sh::bind();
    if (!bound.ok) {
        HR_ERROR("Script Hook binding FAILED: %s", bound.detail.c_str());
        HANDLE t = CreateThread(nullptr, 0, failureReporter, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
        return;
    }
    HR_INFO("Script Hook binding OK: %s", bound.detail.c_str());

    sh::scriptRegister(self, scriptMain);
    g_registered = true;
    HR_INFO("script registered");
}

void onDetach(HINSTANCE self) {
    if (g_registered && sh::scriptUnregister) sh::scriptUnregister(self);
    HR_INFO("Hitchrail unloading");
    hr::log::shutdown();
}

}  // namespace

BOOL APIENTRY DllMain(HINSTANCE self, DWORD reason, LPVOID) {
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
                onDetach(self);
            } catch (...) {
            }
            break;
    }
    return TRUE;
}
