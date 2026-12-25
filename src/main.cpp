// Hitchrail.asi entry point.
//
// Hitchrail.asi imports ScriptHookRDR2.dll, so Windows loads Script Hook first. DllMain follows the
// standard ASI pattern: register the script on attach, unregister on detach. It does only loader-lock-safe
// work (INI, log file, scriptRegister). Version lookups run on the script thread. No threads are created.
//
// If a Script Hook export cannot be resolved, Windows refuses to load this DLL and DllMain never runs; the
// game then logs nothing from us. A missing Hitchrail.log therefore means "the import failed to resolve".

#include "Config.h"
#include "Context.h"
#include "Log.h"
#include "GlobalsDump.h"
#include "HorseKeeper.h"
#include "Menu.h"
#include "NameProbe.h"
#include "StableOps.h"
#include "StoryGate.h"
#include "UiPrompt.h"
#include "Storage.h"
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

void scriptMain() {
    try {
        std::string hookPath = sh::hookModulePath();
        HR_INFO("ScriptHookRDR2.dll module: %s", hookPath.empty() ? "NOT FOUND" : hookPath.c_str());
        std::string hookVer = sh::hookFileVersion();
        HR_INFO("ScriptHookRDR2.dll file version: %s", hookVer.empty() ? "unknown" : hookVer.c_str());
        HR_INFO("RDR2.exe file version: %s", gameVersion().c_str());
        HR_INFO("alive: script thread is running");
        // Red Dead Online guard: while an online session is started Hitchrail does nothing at all (no prompts, no menu, no auto-store, no
        // stable-file reads or writes). The Story Mode start-up below runs the first time the script sees no session; it may be the very
        // first frame. One INFO line per idle stretch.
        bool started = false, idleLogged = false;
        hr::Context::logOnlineProbe();
        for (;;) {
            if (hr::Context::online()) {
                if (!idleLogged) {
                    idleLogged = true;
                    HR_INFO("online session, Hitchrail idle");
                    if (started) {
                        hr::Menu::goIdle();
                        hr::UiPrompt::shutdown();  // remove the prompts; onScriptStart below creates them again when Story Mode is back
                    }
                    started = false;
                }
                sh::scriptWait(500);
                continue;
            }
            if (!started) {
                if (idleLogged) HR_INFO("Story Mode again, Hitchrail active");
                idleLogged = false;
                started = true;
                hr::Storage::setProfile(hr::config().profile);
                hr::Storage::migrateLegacy();
                hr::Storage::load();
                hr::StableOps::onScriptStart();
                hr::UiPrompt::onScriptStart();
                hr::GlobalsDump::abort();
                hr::StoryGate::onScriptStart();
                hr::NameProbe::onScriptStart();
                hr::HorseKeeper::onScriptStart();
            }
            hr::Menu::tick();  // never throws
            sh::scriptWait(0);
        }
    } catch (...) {
        HR_ERROR("script thread stopped by an unexpected exception");
    }
    // The thread must keep yielding, or Script Hook would spin on a dead script.
    for (;;) sh::scriptWait(1000);
}

void onAttach(HINSTANCE self) {
    hr::log::init(hr::log::Level::Info);
    HR_INFO("Hitchrail %s starting", HITCHRAIL_VERSION);
    sh::referenceAllImports();

    hr::Config cfg = hr::loadConfig();
    hr::setConfig(cfg);
    hr::log::setLevel(cfg.logLevel);
    HR_INFO("Config: MenuKey=%s StableRadius=%.0f MaxStoredHorses=%d ShowPrompt=%d Profile='%s' LogLevel=%d%s", hr::keyName(cfg.menuKey).c_str(),
            cfg.stableRadius, cfg.maxHorses, cfg.showPrompt ? 1 : 0, cfg.profile.c_str(), static_cast<int>(cfg.logLevel),
            cfg.writeTestRecord ? " WriteTestRecord=1" : "");
    for (const std::string& w : cfg.warnings) HR_WARN("Hitchrail.ini: %s", w.c_str());

    sh::scriptRegister(self, scriptMain);
    g_registered = true;
    HR_INFO("script registered (Script Hook linked at load time)");
}

// processExit: the process is terminating (lpReserved != null). Other DLLs, Script Hook included, may
// already be gone, so touch nothing of theirs.
void onDetach(HINSTANCE self, bool processExit) {
    if (!processExit) {
        if (g_registered) sh::scriptUnregister(self);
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
