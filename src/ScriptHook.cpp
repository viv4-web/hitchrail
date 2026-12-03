#include "ScriptHook.h"

#include "Log.h"

namespace sh {

namespace {

bool modulePath(std::wstring& out) {
    HMODULE mod = GetModuleHandleW(L"ScriptHookRDR2.dll");
    if (!mod) return false;
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(mod, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    out.assign(path, n);
    return true;
}

}  // namespace

namespace {
volatile bool g_never = false;
}

void referenceAllImports() {
    // Never true at runtime. The calls only make the linker import every Script Hook export now, so the
    // import table is complete and a wrong name is caught at load time rather than at the first native.
    // (Taking function addresses instead would need symbols the assembler cannot parse.)
    if (g_never) {
        scriptRegister(nullptr, nullptr);
        scriptUnregister(nullptr);
        scriptWait(0);
        nativeInit(0);
        nativePush64(0);
        nativeCall();
        getGlobalPtr(0);
    }
}

std::string hookModulePath() {
    std::wstring p;
    return modulePath(p) ? hr::log::narrow(p) : std::string();
}

std::string hookFileVersion() {
    std::wstring p;
    return modulePath(p) ? hr::log::fileVersion(p) : std::string();
}

}  // namespace sh
